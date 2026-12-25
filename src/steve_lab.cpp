// Steve Lab: a practice menu for Steve in Training mode (OpenSmash-Ultimate native mod, Windows).
//
// The game side (game_frame) runs once a frame for each fighter, from the fighters' frame line. It reads the
// player's buttons, grades them against the drill, watches the block grid and puts the scene back. The screen
// side (hud_thread) draws a click-through window over the game's from a copy of the state.
// Drills are read from steve_lab.ini beside the DLL.
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hook.h"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

typedef uint64_t u64;
typedef uint32_t u32;

static const HookApi *api;
static HookOrig line_orig;
static char ini_path[MAX_PATH], dump_dir[MAX_PATH];
static char cfg_path[MAX_PATH + 8];   // steve_lab.cfg beside the DLL: the choices made in the menu
static bool any_mode;      // STEVELAB_ANYMODE=1: outside Training too (tests only)
static int auto_drill = -1; // STEVELAB_DRILL=<n>: start drill n by itself (tests only)
static int verbose;
static bool test_tilt;      // STEVELAB_TILT=1: shield does an up tilt (tests only)
static bool quick;          // STEVELAB_QUICK=1: no pause on a result (tests only)

static void say(const char *f, ...) {
    char t[400];
    va_list a;
    va_start(a, f);
    vsnprintf(t, sizeof t, f, a);
    va_end(a);
    char line[430];
    snprintf(line, sizeof line, "steve_lab: %s", t);
    api->log(line);
}

// ---- calling the game ------------------------------------------------------------------------------

#define LB(s) "_ZN3app8lua_bind" s "EPNS_26BattleObjectModuleAccessorE"
struct Fn { const char *name; u64 at; bool missing; };
static bool find(Fn &f) {
    if (!f.at && !f.missing) {
        f.at = api->address(f.name);
        if (!f.at) { f.missing = true; say("the game has no %s", f.name); }
    }
    return f.at != 0;
}
struct Keep {   // the registers of the frame line, put back when it goes out of scope
    Ctx *c;
    u64 x[32], v[32][2];
    explicit Keep(Ctx *k) : c(k) { memcpy(x, c->x, sizeof x); memcpy(v, c->v, sizeof v); }
    ~Keep() { memcpy(c->x, x, sizeof x); memcpy(c->v, v, sizeof v); }
};
static u64 callx(Ctx *c, Fn &f, u64 a0 = 0, u64 a1 = 0, u64 a2 = 0, u64 a3 = 0) {
    if (!find(f)) return 0;
    Keep k(c);
    c->x[0] = a0; c->x[1] = a1; c->x[2] = a2; c->x[3] = a3;
    api->call(c, f.at);
    return c->x[0];
}
static float low_float(Ctx *c, int r) { float f; memcpy(&f, &c->v[r], 4); return f; }
static float callf(Ctx *c, Fn &f, u64 a0 = 0, u64 a1 = 0) {
    if (!find(f)) return 0;
    Keep k(c);
    c->x[0] = a0; c->x[1] = a1;
    api->call(c, f.at);
    return low_float(c, 0);
}
static void call_with_float(Ctx *c, Fn &f, u64 a0, float s0, u64 a1 = 0) {
    if (!find(f)) return;
    Keep k(c);
    c->x[0] = a0; c->x[1] = a1;
    memset(&c->v[0], 0, 16);
    memcpy(&c->v[0], &s0, 4);
    api->call(c, f.at);
}

static Fn f_kind = {"_ZN3app7utility8get_kindEPKNS_26BattleObjectModuleAccessorE"};
static Fn f_training = {"_ZN3app9smashball16is_training_modeEv"};
static Fn f_button = {LB("30ControlModule__get_button_impl")};
static Fn f_stick_y = {LB("31ControlModule__get_stick_y_impl")};
static Fn f_stick_x = {LB("31ControlModule__get_stick_x_impl")};
static Fn f_is_flag = {LB("24WorkModule__is_flag_impl") "i"};
static Fn f_reset_button = {LB("32ControlModule__reset_button_impl")};
static Fn f_reset_trigger = {LB("33ControlModule__reset_trigger_impl")};
static Fn f_reset_stick = {LB("36ControlModule__reset_main_stick_impl")};
static Fn f_clear_command = {LB("33ControlModule__clear_command_impl") "b"};
static Fn f_status = {LB("30StatusModule__status_kind_impl")};
static Fn f_situation = {LB("33StatusModule__situation_kind_impl")};
static Fn f_change_status = {LB("52StatusModule__change_status_request_from_script_impl") "ib"};
static Fn f_force_status = {LB("38StatusModule__change_status_force_impl") "ib"};
static Fn f_pos_x = {LB("25PostureModule__pos_x_impl")};
static Fn f_pos_y = {LB("25PostureModule__pos_y_impl")};
static Fn f_lr = {LB("22PostureModule__lr_impl")};
static Fn f_set_lr = {LB("26PostureModule__set_lr_impl") "f"};
static Fn f_set_pos = {LB("27PostureModule__set_pos_impl") "RKN3phx8Vector3fE"};
static Fn f_update_lr = {LB("35PostureModule__update_rot_y_lr_impl")};
static Fn f_clear_speed = {LB("35KineticModule__clear_speed_all_impl")};
static Fn f_get_int = {LB("24WorkModule__get_int_impl") "i"};
static Fn f_damage = {LB("25DamageModule__damage_impl") "i"};
static Fn f_heal = {LB("23DamageModule__heal_impl") "fi"};
static Fn f_add_damage = {LB("29DamageModule__add_damage_impl") "fi"};
static Fn f_grid_size = {"_ZN3app12pickelobject9grid_sizeEv"};
static Fn f_grid_id = {"_ZN3app12pickelobject34get_battle_object_id_from_grid_posERKN3phx8Vector2fE"};
static Fn f_grid_pos = {"_ZN3app12pickelobject13grid_positionERKN3phx8Vector2fE"};
static Fn f_remove_item = {"_ZN3app12item_manager19remove_item_from_idEj"};
static Fn f_get_material = {"_ZN3app25FighterSpecializer_Pickel16get_material_numERKNS_26BattleObjectModuleAccessorEi"};
static Fn f_add_material = {"_ZN3app25FighterSpecializer_Pickel16add_material_numERNS_26BattleObjectModuleAccessorEii"};
static Fn f_is_stop = {LB("24StopModule__is_stop_impl")}, f_is_hit = {LB("23StopModule__is_hit_impl")};
static Fn f_const = {"_ZN3lib18lua_bind_get_valueIiEEbmRT_"};

// The game looks its named constants up by XXH64(name), seed ~0.
static u64 rotl(u64 v, int n) { return v << n | v >> (64 - n); }
static u64 xxh64(const char *s) {
    const u64 P1 = 0x9E3779B185EBCA87ull, P2 = 0xC2B2AE3D27D4EB4Full, P3 = 0x165667B19E3779F9ull, P4 = 0x85EBCA77C2B2AE63ull,
              P5 = 0x27D4EB2F165667C5ull, seed = ~0ull;
    const uint8_t *p = (const uint8_t *)s;
    size_t len = strlen(s), n = len;
    u64 h;
    if (n >= 32) {
        u64 v[4] = {seed + P1 + P2, seed + P2, seed, seed - P1};
        for (; n >= 32; n -= 32, p += 32)
            for (int i = 0; i < 4; i++) { u64 w; memcpy(&w, p + 8 * i, 8); v[i] = rotl(v[i] + w * P2, 31) * P1; }
        h = rotl(v[0], 1) + rotl(v[1], 7) + rotl(v[2], 12) + rotl(v[3], 18);
        for (int i = 0; i < 4; i++) h = (h ^ rotl(v[i] * P2, 31) * P1) * P1 + P4;
    } else h = seed + P5;
    h += len;
    for (; n >= 8; n -= 8, p += 8) { u64 w; memcpy(&w, p, 8); h = rotl(h ^ rotl(w * P2, 31) * P1, 27) * P1 + P4; }
    if (n >= 4) { u32 w; memcpy(&w, p, 4); h = rotl(h ^ w * P1, 23) * P2 + P3; n -= 4; p += 4; }
    for (; n; n--, p++) h = rotl(h ^ *p * P5, 11) * P1;
    h = (h ^ h >> 33) * P2; h = (h ^ h >> 29) * P3;
    return h ^ h >> 32;
}
alignas(16) static float vec[4];   // (arguments passed by reference: the game reads the PC's own addresses)
alignas(16) static int32_t out_int[4];
static int constant(Ctx *c, const char *name, int missing) {
    if (!find(f_const)) return missing;
    out_int[0] = 0;
    if (callx(c, f_const, xxh64(name), (u64)(uintptr_t)out_int) & 1) return out_int[0];
    say("the game has no constant %s", name);
    return missing;
}

static struct { int pickel, entry_id, wait, jump_count, ground, attack, special, jump, guard, catch_, appeal_hi, appeal_lw, dead;
               int squat, jumping, hop_mini, jump_mini, appeal_l, appeal_r; } K;

// ---- drills ----------------------------------------------------------------------------------------

enum { IN_ATTACK, IN_SPECIAL, IN_JUMP, IN_GUARD, IN_CATCH, IN_COUNT, IN_STATUS = 100 };
enum { AFTER_START, AFTER_PREV, AFTER_LAND, AFTER_AIR };
enum { MAX_DRILLS = 96, MAX_STEPS = 8, MAX_CELLS = 40 };
enum { HOP_ANY, HOP_SHORT, HOP_FULL };
struct Step { int input, after, lo, hi; char label[40], status[64]; int status_kind; int hop; };
struct Drill {
    char name[64], hint[200];
    char group[32];                    // the heading it stands under in the menu
    bool blocks;                       // a block layout; else a timing drill
    Step step[MAX_STEPS]; int steps;
    int height;                        // blocks above the start to land at (0: not checked)
    float foe_x, foe_percent; bool foe;
    float percent_by[5];               // the opponent's percent + 1 for each tool material (0: foe_percent)
    struct { int x, y; } cell[MAX_CELLS]; int cells;
    bool setup;                        // a block setup with a clock (setups.inc)
    bool elytra;                       // the up special trainer (elytra.inc)
    int weight_lo, weight_hi;          // the opponent's weights it is true on (0: any)
};
static Drill drills[MAX_DRILLS];
static int ndrills;

// The menu's lines: the reset choice, free play, then the drills under their groups, in the order the file first names them.
enum { ROW_RESET, ROW_FREE, ROW_GROUP, ROW_DRILL, ROW_TOOL };
struct Row { int kind, drill; };
static Row rows[2 * MAX_DRILLS + 3];
static int nrows;
static void build_menu() {
    nrows = 0;
    rows[nrows++] = {ROW_RESET, -1};
    rows[nrows++] = {ROW_TOOL, -1};
    rows[nrows++] = {ROW_FREE, -1};
    for (int i = 0; i < ndrills; i++) {
        bool seen = false;
        for (int j = 0; j < i; j++) seen |= !_stricmp(drills[i].group, drills[j].group);
        if (seen) continue;
        rows[nrows++] = {ROW_GROUP, i};
        for (int j = i; j < ndrills; j++) if (!_stricmp(drills[i].group, drills[j].group)) rows[nrows++] = {ROW_DRILL, j};
    }
}
static int row_of(int drill) {
    for (int i = 0; i < nrows; i++) if (drill < 0 ? rows[i].kind == ROW_FREE : rows[i].kind == ROW_DRILL && rows[i].drill == drill) return i;
    return 2;
}

static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    size_t n = strlen(s);
    while (n && strchr(" \t\r\n", s[n - 1])) s[--n] = 0;
    return s;
}
static int input_of(const char *s) {
    static const char *const names[] = {"attack", "special", "jump", "shield", "grab"};
    for (int i = 0; i < IN_COUNT; i++) if (!_stricmp(s, names[i])) return i;
    if (!_stricmp(s, "shorthop") || !_stricmp(s, "fullhop")) return IN_JUMP;   // (Step::hop says which)
    return !_strnicmp(s, "status:", 7) ? IN_STATUS : -1;
}
static bool setup_key(int n, const char *key, char *val, int line);   // setups.inc
static void kit_percents(Drill &d, char *val, int line);              // kit.inc
static void setup_clear(int n);
static const char *setup_label(int n);
static void load_drills() {
    ndrills = 0;
    build_menu();
    FILE *f = fopen(ini_path, "r");
    if (!f) { say("no drills: %s can't be opened", ini_path); return; }
    char buf[400];
    int line = 0;
    Drill *d = nullptr;
    while (fgets(buf, sizeof buf, f)) {
        line++;
        char *s = trim(buf);
        if (!*s || *s == '#' || *s == ';') continue;
        if (!_stricmp(s, "[timing]") || !_stricmp(s, "[blocks]") || !_stricmp(s, "[setup]") || !_stricmp(s, "[elytra]")) {
            if (ndrills == MAX_DRILLS) { say("line %d: more than %d drills", line, MAX_DRILLS); break; }
            d = &drills[ndrills++];
            memset(d, 0, sizeof *d);
            d->blocks = s[1] == 'b' || s[1] == 'B';
            d->setup = s[1] == 's' || s[1] == 'S';
            d->elytra = s[1] == 'e' || s[1] == 'E';
            setup_clear(ndrills - 1);
            strcpy(d->name, "Unnamed drill");
            strcpy(d->group, d->blocks ? "Block layouts" : d->setup ? "Setups" : "Timing");
            continue;
        }
        char *eq = strchr(s, '=');
        if (!eq || !d) { say("line %d is not understood: %s", line, s); continue; }
        *eq = 0;
        char *key = trim(s), *val = trim(eq + 1);
        if (!strcmp(key, "name")) snprintf(d->name, sizeof d->name, "%s", val);
        else if (!strcmp(key, "hint")) snprintf(d->hint, sizeof d->hint, "%s", val);
        else if (!strcmp(key, "group")) { if (*val) snprintf(d->group, sizeof d->group, "%s", val); }
        else if (!strcmp(key, "percent")) kit_percents(*d, val, line);
        else if (d->setup && setup_key(ndrills - 1, key, val, line)) continue;
        else if (!strcmp(key, "height")) d->height = atoi(val);
        else if (!strcmp(key, "weight")) { if (sscanf(val, "%d , %d", &d->weight_lo, &d->weight_hi) != 2) say("line %d: weight = lowest, highest", line); }
        else if (!strcmp(key, "opponent")) d->foe = sscanf(val, "%f , %f", &d->foe_x, &d->foe_percent) >= 1;
        else if (!strcmp(key, "cell") && d->cells < MAX_CELLS) {
            if (sscanf(val, "%d , %d", &d->cell[d->cells].x, &d->cell[d->cells].y) == 2) d->cells++;
            else say("line %d: a cell is x,y", line);
        } else if (!strcmp(key, "step") && d->steps < MAX_STEPS) {   // input, after, first frame, last frame, label
            char in[80] = "", after[16] = "", label[40] = "";
            Step p = {};
            int n = sscanf(val, "%79[^,], %15[^,], %d , %d , %39[^\n]", in, after, &p.lo, &p.hi, label);
            char *i = trim(in), *a = trim(after);
            p.input = input_of(i);
            p.hop = !_stricmp(i, "shorthop") ? HOP_SHORT : !_stricmp(i, "fullhop") ? HOP_FULL : HOP_ANY;
            p.after = !strcmp(a, "prev") ? AFTER_PREV : !strcmp(a, "land") ? AFTER_LAND : !strcmp(a, "air") ? AFTER_AIR : AFTER_START;
            if (n < 4 || p.input < 0 || p.hi < p.lo) { say("line %d: this step is not understood", line); continue; }
            snprintf(p.label, sizeof p.label, "%s", n == 5 ? trim(label) : i);
            if (p.input == IN_STATUS) snprintf(p.status, sizeof p.status, "%s", i + 7);
            p.status_kind = -1;
            d->step[d->steps++] = p;
        } else say("line %d: %s is not used here", line, key);
    }
    fclose(f);
    build_menu();
    say("%d drills read", ndrills);
}

// ---- state (the game's thread writes it, the screen's copies it) -----------------------------------

enum { READY, RUNNING, RESULT };
enum { RESET_FREE, RESET_INSTANT, RESET_MODES };
static const char *const reset_name[RESET_MODES] = {"Free play", "Instant"}, *const reset_word[RESET_MODES] = {"free", "instant"};   // (in the menu; in steve_lab.cfg)
static const char *const reset_hint[RESET_MODES] = {
    "Free play: nothing is put back. Keep playing: the first move of the drill starts the timer again.",
    "Instant: a miss resets at once. Walk where you like; the try starts with your first action."};
struct Press { int input, frame; };
struct State {
    bool alive;                        // Steve is player 1 and the mod may run
    bool menu; int cursor;
    int drill;                         // -1: none
    int phase, frame, hold;
    Press press[64]; int presses;
    int hit[MAX_STEPS];                // the frame each step was done at (-1: not yet)
    int target[MAX_STEPS];             // the frame its window is counted from (-1: not known yet)
    int hop[MAX_STEPS];                // a hop step: 0 not known yet, 1 the right hop, -1 the wrong one
    int reset_mode;
    int tool;                          // the tools' material (kit.inc)
    bool kept;                         // ready, with the last try still on the bar
    int locked;                        // frames until a try can start: what is left of the last try is not a new one
    int air;                           // the frame Steve first left the ground
    int land; float land_blocks;
    bool good; char verdict[120];
    int tries, wins, streak, best_streak;
    // blocks
    float grid, ax, ay, dir;           // the size of a cell, the middle of cell 0,0, the way +x goes
    bool filled[MAX_CELLS]; int nfilled; int best_time;
    // the camera: a row-vector view and projection
    bool cam; float view[16], proj[16];
    char note[120]; int note_left;
    float steve_x, steve_y;            // his feet
    float stick_x, stick_y;            // the player's stick now
    int foe_weight;                    // 0: nobody there
    bool state_on;                     // this drill resets to the save state (state.inc)
    // the up special trainer (elytra.inc)
    signed char trace[160]; int traced; float gain, best_gain; bool from_floor; char tip[120];
};
static State S;
static SRWLOCK lock = SRWLOCK_INIT;
static u64 ticks;                      // Steve's frames
static u64 steve, foe;                 // module accessors
static u64 foe_seen;
static float home_x, home_y, home_lr;
static int last_status, last_situation, last_jumps;
static u32 last_buttons;
static int last_seen_status;
static int hop_now;                    // the hop Steve took off with in this frame (HOP_*)
static bool two_buttons;               // both jump buttons were down in the jump squat
static bool squatted;                  // this try's first jump has begun
static float block_x;                  // where Steve was when the block button came
static int stood, replaced;
static int settle;                     // frames to wait after the scene was put back
static volatile LONG key_menu, key_save, key_reload;

static void note(const char *f, ...) {
    va_list a;
    va_start(a, f);
    vsnprintf(S.note, sizeof S.note, f, a);
    va_end(a);
    S.note_left = 150;
    say("%s", S.note);
}

static u64 v2(float x, float y) { vec[0] = x; vec[1] = y; vec[2] = vec[3] = 0; return (u64)(uintptr_t)vec; }
static Fn f_active = {"_ZN3app16sv_battle_object9is_activeEj"}, f_category = {"_ZN3app16sv_battle_object8categoryEj"};
static u32 block_id(Ctx *c, float x, float y) {   // the block in this cell, or 0 (the stage's own cells hold no object)
    u32 id = (u32)callx(c, f_grid_id, v2(x, y));
    return id != ~0u && id >> 28 == 4 && callx(c, f_active, id) & 1 && (int)callx(c, f_category, id) == 4 ? id : 0;
}
static bool block_at(Ctx *c, float x, float y) { return block_id(c, x, y) != 0; }
static bool grid_middle(Ctx *c, float x, float y, float *gx, float *gy) {
    if (!find(f_grid_pos)) return false;
    Keep k(c);
    c->x[0] = v2(x, y);
    api->call(c, f_grid_pos.at);
    memcpy(gx, &c->v[0], 4); memcpy(gy, (char *)&c->v[0] + 4, 4);   // (both in the one register)
    return true;
}
static int clear_blocks(Ctx *c, float x0, float y0) {
    int n = 0;
    for (int i = -16; i <= 16; i++)
        for (int j = -6; j <= 14; j++) {
            float x = x0 + i * S.grid, y = y0 + j * S.grid;
            u32 id = block_id(c, x, y);
            if (id) { callx(c, f_remove_item, id); n++; }
        }
    return n;
}
static void stop_knockback(Ctx *c, u64 boma);
static void place(Ctx *c, u64 boma, float x, float y, float lr) {
    callx(c, f_clear_speed, boma); stop_knockback(c, boma);
    vec[0] = x; vec[1] = y; vec[2] = vec[3] = 0;
    callx(c, f_set_pos, boma, (u64)(uintptr_t)vec);
    call_with_float(c, f_set_lr, boma, lr);
    callx(c, f_update_lr, boma);
    callx(c, f_change_status, boma, (u32)K.wait, 1);
}
#include "kit.inc"
static void begin_try() {
    S.kept = false; squatted = false; two_buttons = false; memset(S.hop, 0, sizeof S.hop);
    S.phase = READY; S.frame = 0; S.presses = 0; S.air = S.land = -1; S.land_blocks = 0; S.nfilled = 0; S.good = false; S.verdict[0] = 0;
    for (int i = 0; i < MAX_STEPS; i++) S.hit[i] = S.target[i] = -1;
    memset(S.filled, 0, sizeof S.filled);
}
#include "state.inc"
static bool setup_start(Ctx *c, int n);   // setups.inc
static void setup_frame(Ctx *c, u32 now, u32 down, int status, int situation);
static void setup_init();
static void setup_reset(Ctx *c);
static void setup_menu(Ctx *c, u32 now, int status, int situation);
static bool floor_spot(Ctx *c, float *x, float *y);
static void timing_alive(Ctx *c, int status);
static void setup_foe_log(Ctx *c);
static void setup_foe_quiet(Ctx *c);
static void ghost_frame(Ctx *c);
static float SNAP_OFF = 0, WALK = 0;   // STEVELAB_OFF=<units>, STEVELAB_WALK=<units>: start that far from the middle, and move on by so much each try (tests)
static void start_drill(Ctx *c, int n) {
    if (n < 0 || n >= ndrills) return;
    S.drill = n; S.state_on = false; S.kept = false; S.gain = S.best_gain = 0; S.traced = 0; S.tip[0] = 0;
    stage_known(c);
    if (setup_start(c, n)) return;
    S.tries = S.wins = S.streak = S.best_streak = S.best_time = 0;
    home_x = callf(c, f_pos_x, steve); home_y = callf(c, f_pos_y, steve); home_lr = callf(c, f_lr, steve) < 0 ? -1.f : 1.f;
    S.dir = home_lr;
    if ((int)callx(c, f_situation, steve) != K.ground && floor_spot(c, &home_x, &home_y)) say("not on the floor: it starts at %.2f, %.2f", home_x, home_y);
    float gx = home_x, gy = home_y;
    grid_middle(c, home_x, home_y + S.grid * 0.5f, &gx, &gy);
    S.ax = gx; S.ay = gy;
    Drill &d = drills[n];
    // A timing drill starts in the middle of a block cell: from the line between two, the same presses can miss the block.
    if (!d.blocks) home_x = gx + SNAP_OFF;
    fit_home(c, d);
    for (int i = 0; i < d.steps; i++) if (d.step[i].input == IN_STATUS) {
        const char *k = d.step[i].status;   // (a name, or the number itself)
        d.step[i].status_kind = *k >= '0' && *k <= '9' ? (int)strtol(k, nullptr, 0) : constant(c, k, -1);
    }
    say("drill %d: %s, from %.2f, %.2f facing %+.0f; cell 0,0 at %.2f, %.2f (cells of %.2f)", n, d.name, home_x, home_y, home_lr, gx, gy, S.grid);
    reset_scene(c);
}

static void finish(bool good, const char *f, ...) {
    va_list a;
    va_start(a, f);
    vsnprintf(S.verdict, sizeof S.verdict, f, a);
    va_end(a);
    S.good = good; S.phase = RESULT; S.tries++;
    S.hold = quick ? 1 : good || drills[S.drill].elytra ? 45 : 0;
    if (good) { S.wins++; if (++S.streak > S.best_streak) S.best_streak = S.streak; }
    else S.streak = 0;
    char steps[160] = "";
    for (int i = 0; i < drills[S.drill].steps; i++) { char t[24]; snprintf(t, sizeof t, " %d", S.hit[i]); strcat(steps, t); }
    say("%s: %s | steps at%s | took off at %d, landed at %d, %.2f blocks up", good ? "GOOD" : "MISS", S.verdict, steps, S.air, S.land, S.land_blocks);
}

static void save_choices() {   // (written beside the old file and swapped in, so that a crash leaves one of the two whole)
    char tmp[MAX_PATH + 16];
    snprintf(tmp, sizeof tmp, "%s.new", cfg_path);
    FILE *f = fopen(tmp, "w");
    bool ok = f && fprintf(f, "# Steve Lab: choices made in the menu\nreset = %s\ntools = %s\n", reset_word[S.reset_mode], tool_name[S.tool]) > 0;
    if (f && fclose(f)) ok = false;
    if (!ok || !MoveFileExA(tmp, cfg_path, MOVEFILE_REPLACE_EXISTING)) { DeleteFileA(tmp); say("steve_lab.cfg can't be written: the choice lasts until the game closes"); }
}
static void load_choices() {
    FILE *f = fopen(cfg_path, "r");
    if (!f) return;
    char buf[200], val[40];
    while (fgets(buf, sizeof buf, f))
        if (sscanf(buf, " reset = %39s", val) == 1) {
            for (int i = 0; i < RESET_MODES; i++) if (!_stricmp(val, reset_word[i])) S.reset_mode = i;   // (the Pause of older versions is Free play)
        } else if (sscanf(buf, " tools = %39s", val) == 1)
            for (int i = 0; i < TOOL_KINDS; i++) if (!_stricmp(val, tool_name[i])) S.tool = i;
    fclose(f);
}

// A try starts where Steve stands now, not where the last one did: he may have walked.
static bool jump_first(const Drill &d) { return d.steps && d.step[0].input == IN_JUMP; }
static bool is_squat(int status) { return status == K.squat || status == 0x1e4; }   // (0x1e4: out of a move)
static bool walked(const Drill &d, float x, float y, float lr) {   // (an opponent close by pushes him a few units: that is not walking)
    return fabsf(x - home_x) > (d.foe ? 9.f : 0.5f) || fabsf(y - home_y) > 0.5f || lr != home_lr;
}
static void start_try(Ctx *c, const Drill &d, float x, float y) {
    combo_begin(c);
    if (free_play()) {   // (nobody and nothing is moved: only the count starts again)
        home_x = x; home_y = y; home_lr = S.dir = callf(c, f_lr, steve) < 0 ? -1.f : 1.f;
        float gx = x, gy = y;
        grid_middle(c, x, y + S.grid * 0.5f, &gx, &gy);
        S.ax = gx; S.ay = gy;
        begin_try();
        S.phase = RUNNING;
        return;
    }
    // The opponent breathes: where he is in it moved the up tilt's hit by a frame, and with it the jump. Every try finds him in the same pose.
    if (d.foe && foe && ticks - foe_seen < 30 && (int)callx(c, f_status, foe) == K.wait) callx(c, f_change_status, foe, (u32)K.wait, 1);
    float lr = callf(c, f_lr, steve) < 0 ? -1.f : 1.f, gx = x, gy = y;
    if (grid_middle(c, x, y + S.grid * 0.5f, &gx, &gy)) {
        // On the line between two cells the game may take either one and the block misses him: he is moved just inside.
        float in = S.grid * 0.5f - 1, to = std::max(gx - in, std::min(gx + in, x));
        if (to != x) {
            say("start: %.2f is on the line between two cells, moved to %.2f", x, to);
            vec[0] = to; vec[1] = y; vec[2] = vec[3] = 0;
            callx(c, f_set_pos, steve, (u64)(uintptr_t)vec);
            x = to;
        }
    }
    bool moved = walked(d, x, y, lr);
    if (moved) { say("start: from %.2f, %.2f facing %+.0f", x, y, lr); home_x = x; home_lr = S.dir = lr; }
    home_y = y;
    u32 under = block_id(c, x, y - S.grid * 0.5f);   // (blocks he put down while walking are in the way, but not the one he stands on)
    for (int i = -16; i <= 16; i++)
        for (int j = -6; j <= 14; j++) {
            u32 id = block_id(c, x + i * S.grid, gy + j * S.grid);
            if (id && id != under && !state_keeps(id)) callx(c, f_remove_item, id);
        }
    if (moved && d.foe && foe && !S.state_on && ticks - foe_seen < 30) {
        float want = home_x + d.foe_x * lr, hx, hy;   // (moved only where there is floor for him)
        if (fabsf(callf(c, f_pos_x, foe) - want) > 1 && ray(c, want, y + 2, 0, -4, &hx, &hy)) { vec[0] = want; vec[1] = y; vec[2] = vec[3] = 0; callx(c, f_set_pos, foe, (u64)(uintptr_t)vec); }
    }
    begin_try();
    S.phase = RUNNING;
}
// While he walks about before a try, the opponent comes along: put back once Steve stands still somewhere else.
static void follow(Ctx *c, const Drill &d, float x, float y, int status) {
    stood = status == K.wait ? stood + 1 : 0;
    if (stood != 8) return;
    float lr = callf(c, f_lr, steve) < 0 ? -1.f : 1.f;
    if (!walked(d, x, y, lr)) return;
    if (verbose) say("he stands at %.2f, %.2f facing %+.0f now", x, y, lr);
    if (free_play() || S.state_on) return;
    home_x = x; home_y = y; home_lr = S.dir = lr;
    fit_home(c, d);
    if (!d.foe) return;
    if (home_x != x) { reset_scene(c, S.kept); return; }   // (too close to the end of a platform for both)
    place_foe(c); foe_steps = 60;
}
// A wrong hop, known from the takeoff on (3 frames after the press). The game's own flag tells: it was right for every
// hop measured, by one button, both, the stick, with an attack, and out of an up tilt.
static bool judge_hop(const Drill &d) {
    for (int i = 0; i < d.steps; i++) {
        if (!d.step[i].hop || S.hit[i] < 0 || S.hop[i]) continue;
        S.hop[i] = d.step[i].hop == hop_now ? 1 : -1;
        if (S.hop[i] > 0 || d.foe) return false;   // (a combo is judged by its hits)
        if (hop_now == HOP_FULL) finish(false, "That was a full hop: tap jump for a short hop");
        else if (two_buttons) finish(false, "That was a short hop: two jump buttons together always are. Hold just one");
        else finish(false, "That was a short hop: hold jump for a full hop");
        return true;
    }
    return false;
}

// Which step a press or a new status belongs to: steps are done in order, those of one frame in any order.
static void take(const Drill &d, int input, int status) {
    for (int i = 0; i < d.steps; i++) {
        const Step &p = d.step[i];
        // A combo's last button again: the first press was too early to do anything.
        const bool once_more = d.foe && i && i == d.steps - 1 && S.hit[i] >= 0 && p.input == input && input != IN_STATUS && S.target[i] >= 0 && S.hit[i] < S.target[i] + p.lo;
        if ((S.hit[i] >= 0 && !once_more) || p.input != input || (input == IN_STATUS && p.status_kind != status)) continue;
        if (i && S.hit[0] < 0) return;
        S.hit[i] = S.frame;
        return;
    }
}
static int window_from(const Drill &d, int i) {   // the frame step i's window is counted from, or -1
    if (d.step[i].after == AFTER_START || !i) return 0;
    if (d.step[i].after == AFTER_LAND) return S.land;
    if (d.step[i].after == AFTER_AIR) return S.air;
    return S.hit[i - 1];
}
static const char *drift() {   // why right inputs can still miss
    float in_cell = fmodf(fmodf(block_x - S.ax + S.grid * 0.5f, S.grid) + S.grid, S.grid);
    return in_cell < 1 || in_cell > S.grid - 1 ? " (Steve drifted onto the line between two blocks)" : "";
}
static void timing_frame(const Drill &d, float y, int situation) {
    if (S.air < 0 && situation != K.ground && last_situation == K.ground) S.air = S.frame;
    if (S.land < 0 && S.air >= 0 && S.frame > 3 && situation == K.ground && last_situation != K.ground) {
        S.land = S.frame; S.land_blocks = (y - home_y) / S.grid;
        if (verbose) say("landing at %d, %.2f up, status %#x", S.land, S.land_blocks, last_seen_status);
    }
    if (hop_now && judge_hop(d)) return;
    if (d.foe) { combo_frame(d); return; }
    int late = -1, done = 0;
    for (int i = 0; i < d.steps; i++) {
        S.target[i] = window_from(d, i);
        if (S.hit[i] >= 0) done++;
        else if (S.target[i] >= 0 && S.frame > S.target[i] + d.step[i].hi + 12 && late < 0) late = i;
    }
    for (int i = 0; i < d.steps; i++) {
        if (S.hit[i] < 0 || (S.target[i] < 0 && done < d.steps)) continue;
        int at = S.hit[i] - S.target[i], off = S.target[i] < 0 ? -99 : at < d.step[i].lo ? at - d.step[i].lo : at > d.step[i].hi ? at - d.step[i].hi : 0;
        if (!off) continue;
        if (off == -99) finish(false, "%s came too soon", d.step[i].label);
        else finish(false, "%s was %d frame%s %s", d.step[i].label, abs(off), abs(off) == 1 ? "" : "s", off < 0 ? "early" : "late");
        return;
    }
    if (late >= 0) { finish(false, "%s never came", d.step[late].label); return; }
    if (done < d.steps) { if (S.frame > 240) finish(false, "Out of time"); return; }
    for (int i = 0; i < d.steps; i++)
        if (d.step[i].hop && !S.hop[i]) { if (S.frame > S.hit[i] + 30) finish(false, "%s: no jump came out", d.step[i].label); return; }
    if (!d.height) { finish(true, "Perfect timing"); return; }
    if (S.land >= 0) {
        int up = (int)lroundf(S.land_blocks);
        int wait = S.land - S.hit[d.steps - 1];
        for (int i = 0; i < d.steps; i++) if (d.step[i].input == IN_SPECIAL) wait = S.land - S.hit[i];
        if (wait > 14) finish(false, "Fell onto the block instead of landing on it at once");
        else if (up == d.height) finish(true, "Perfect: landed %d block%s up", up, up == 1 ? "" : "s");
        else finish(false, "Inputs on time, but landed %d up instead of %d%s", up, d.height, drift());
    } else if (S.frame > S.hit[d.steps - 1] + 40) finish(false, "Inputs on time, but no landing%s", drift());
}
#include "elytra.inc"
static void blocks_frame(Ctx *c, const Drill &d) {
    int n = 0;
    for (int i = 0; i < d.cells; i++) {
        bool on = block_at(c, S.ax + d.cell[i].x * S.dir * S.grid, S.ay + d.cell[i].y * S.grid);
        S.filled[i] = on;   // (a block that broke has to be placed again)
        n += on;
    }
    S.nfilled = n;
    if (S.phase == READY && n) { S.phase = RUNNING; S.frame = 0; }
    if (S.phase == RUNNING && d.cells && n == d.cells) {
        bool best = !S.best_time || S.frame < S.best_time;
        if (best) S.best_time = S.frame;
        finish(true, "Done in %.2f s (%d frames)%s", S.frame / 60.f, S.frame, best ? " - best" : "");
        S.hold = 120;
    } else if (S.phase == RUNNING && !n && S.frame > 30) begin_try();
}

// The blocks standing now, written to steve_lab.ini as a new drill: cells from where Steve stands, + the way he faces.
static void save_layout(Ctx *c) {
    float x = callf(c, f_pos_x, steve), y = callf(c, f_pos_y, steve), lr = callf(c, f_lr, steve) < 0 ? -1.f : 1.f, gx = x, gy = y;
    if (S.drill >= 0) { gx = S.ax; gy = S.ay; lr = S.dir; }
    else grid_middle(c, x, y + S.grid * 0.5f, &gx, &gy);
    char text[2400];
    int n = 0, len = snprintf(text, sizeof text, "\n[blocks]\nname = My layout %d\nhint = Recorded in the game. Rename me in steve_lab.ini.\n", ndrills + 1);
    for (int j = -6; j <= 14; j++)
        for (int i = -16; i <= 16; i++)
            if (n < MAX_CELLS && block_at(c, gx + i * lr * S.grid, gy + j * S.grid)) { len += snprintf(text + len, sizeof text - len, "cell = %d,%d\n", i, j); n++; }
    if (!n) { note("No blocks to save: build the layout first"); return; }
    FILE *f = fopen(ini_path, "a");
    if (!f) { note("steve_lab.ini can't be written"); return; }
    fputs(text, f);
    fclose(f);
    int d = S.drill;
    load_drills();
    S.drill = d < ndrills ? d : -1;
    note("Saved %d blocks as \"My layout\": it is the last drill in the menu", n);
}

static void read_camera() {   // main's render camera (13.0.5): the view at +0x1d0, the projection at +0x290
    S.cam = false;
    u64 a = *(u64 *)(uintptr_t)0x7105337ce8ull;
    if (!a || !(a = *(u64 *)(uintptr_t)(a + 0x490))) return;
    u64 cam = *(u64 *)(uintptr_t)(a + 0xd8) ? *(u64 *)(uintptr_t)(a + 0xe0) : 0x7105334060ull;
    if (!cam) return;
    memcpy(S.view, (void *)(uintptr_t)(cam + 0x1d0), 64);
    memcpy(S.proj, (void *)(uintptr_t)(cam + 0x290), 64);
    S.cam = true;
}

static bool drives_menu(Ctx *c, u32 now, u32 down) {   // true while the menu has the controls
    static int repeat;
    bool combo = (now >> K.guard & 1) && (down >> K.appeal_lw & 1);
    if (InterlockedExchange(&key_menu, 0) || combo) { S.menu = !S.menu; repeat = 0;
        if (S.menu) S.cursor = row_of(S.drill);
        if (S.menu && S.phase == RUNNING && S.drill >= 0 && S.drill < ndrills) {   // (the try is off)
            if (drills[S.drill].setup) setup_reset(c); else if (!drills[S.drill].blocks) reset_scene(c);
        }
        return true;
    }
    if (!S.menu) return false;
    float y = callf(c, f_stick_y, steve), x = callf(c, f_stick_x, steve);
    int move = down >> K.appeal_hi & 1 ? -1 : down >> K.appeal_lw & 1 ? 1 : 0, side = down >> K.appeal_l & 1 ? -1 : down >> K.appeal_r & 1 ? 1 : 0;
    if (fabsf(y) > 0.5f || fabsf(x) > 0.5f) {
        if (!repeat) { if (fabsf(y) >= fabsf(x)) move = y > 0 ? -1 : 1; else side = x > 0 ? 1 : -1; repeat = 9; }
        else repeat--;
    } else repeat = 0;
    S.cursor = std::max(0, std::min(S.cursor, nrows - 1));
    if (move) do S.cursor = (S.cursor + move + nrows) % nrows; while (rows[S.cursor].kind == ROW_GROUP);
    bool pick = (down >> K.attack & 1) || (down >> K.jump & 1);
    if (rows[S.cursor].kind == ROW_RESET && (side || pick)) {
        S.reset_mode = (S.reset_mode + (side ? side : 1) + RESET_MODES) % RESET_MODES;
        say("reset mode: %s", reset_name[S.reset_mode]);
        save_choices();
        return true;
    }
    if (rows[S.cursor].kind == ROW_TOOL && (side || pick)) { kit_choose(c, side ? side : 1); return true; }
    if (side) {   // the first drill of the next group, or of this one and then the one before
        int i = S.cursor + side;
        if (side > 0) while (i < nrows && rows[i].kind != ROW_GROUP) i++;
        else { if (i > 0 && rows[i].kind == ROW_GROUP) i--; while (i > 0 && rows[i].kind != ROW_GROUP) i--; }
        if (i > 0 && i + 1 < nrows) S.cursor = i + 1;
    }
    if (down >> K.special & 1) S.menu = false;
    else if (pick) {
        S.menu = false;
        if (rows[S.cursor].kind == ROW_DRILL) start_drill(c, rows[S.cursor].drill);
        else S.drill = -1;
    }
    return true;
}

static void steve_frame(Ctx *c) {
    ticks++;
    if (!S.grid) {
        S.grid = callf(c, f_grid_size);
        if (!(S.grid > 1 && S.grid < 50)) { say("the block size reads %.3f: 10 taken", S.grid); S.grid = 10; }
        else say("a block is %.3f units", S.grid);
    }
    u32 now = (u32)callx(c, f_button, steve), down = now & ~last_buttons;
    last_buttons = now;
    int status = (int)callx(c, f_status, steve), situation = (int)callx(c, f_situation, steve);
    int jumps = K.jump_count == -1 ? 0 : (int)callx(c, f_get_int, steve, (u32)K.jump_count);
    float y = callf(c, f_pos_y, steve);
    last_seen_status = status;
    S.stick_x = callf(c, f_stick_x, steve); S.stick_y = callf(c, f_stick_y, steve);
    if (ticks % 30 == 1) S.foe_weight = foe_weight(c);
    const bool frozen = watch_hits(c, status);
    if (verbose > 2) {
        static Fn f_mf = {LB("24MotionModule__frame_impl")}, f_vx = {LB("35KineticModule__get_sum_speed_x_impl") "i"}, f_vy = {LB("35KineticModule__get_sum_speed_y_impl") "i"};
        say("t %llu st %#x sit %d x %.2f y %.2f vx %.3f vy %.3f mf %.1f stick %.2f %.2f btn %#x stop %d hit %d dmg %d | foe %#x %.1f %.1f %.1f%%", (unsigned long long)ticks, status, situation, callf(c, f_pos_x, steve), y,
            callf(c, f_vx, steve, (u64)-1), callf(c, f_vy, steve, (u64)-1), callf(c, f_mf, steve), callf(c, f_stick_x, steve), callf(c, f_stick_y, steve), now,
            (int)callx(c, f_is_stop, steve) & 1, (int)callx(c, f_is_hit, steve) & 1, foe ? (int)callx(c, f_is_stop, foe) & 1 : 0,
            foe ? (int)callx(c, f_status, foe) : 0, foe ? callf(c, f_pos_x, foe) : 0, foe ? callf(c, f_pos_y, foe) : 0, foe ? callf(c, f_damage, foe, 0) : 0);
    }
    if (InterlockedExchange(&key_reload, 0)) { load_drills(); S.drill = -1; note("%d drills loaded", ndrills); }
    static const bool shield_saves = getenv("STEVELAB_SAVE") != nullptr;   // (tests: Shield is F10)
    if (shield_saves && down >> K.guard & 1) key_save = 1;
    if (InterlockedExchange(&key_save, 0)) save_layout(c);
    if (auto_drill >= 0 && situation == K.ground && status == K.wait && ticks > 60) { start_drill(c, auto_drill); auto_drill = -1; }
    if (S.note_left) S.note_left--;
    if (test_tilt && down >> K.guard & 1) {
        callx(c, f_reset_button, steve); callx(c, f_reset_trigger, steve); callx(c, f_clear_command, steve, 1);
        callx(c, f_change_status, steve, (u32)constant(c, "FIGHTER_STATUS_KIND_ATTACK_HI3", 0), 1);
    }
    static u32 menu_held;                            // the press that picked or closed the menu is not a move: it counts again once let go
    static int menu_tail;                            // (the game keeps a tap for some frames, and would swing when Steve has landed)
    const u32 buttons = 1u << K.attack | 1u << K.special | 1u << K.jump | 1u << K.jump_mini | 1u << K.guard | 1u << K.catch_;
    const bool in_menu = drives_menu(c, now, down);
    if (!in_menu && state_frame(c, now, down, status, situation)) now = down = 0;
    menu_held &= now;
    if (!in_menu && menu_tail) { menu_tail--; menu_held |= now & buttons; }
    if (!in_menu && (menu_held || menu_tail)) {
        callx(c, f_reset_button, steve); callx(c, f_reset_trigger, steve); callx(c, f_clear_command, steve, 1);
        now &= ~menu_held; down &= ~menu_held;
    }
    if (in_menu) {   // (Steve stands still meanwhile)
        menu_held = now & buttons; menu_tail = 12;
        if (S.drill >= 0 && S.drill < ndrills && drills[S.drill].setup) setup_menu(c, now, status, situation);
        callx(c, f_reset_button, steve); callx(c, f_reset_trigger, steve); callx(c, f_reset_stick, steve); callx(c, f_clear_command, steve, 1);
    } else if (S.drill >= 0 && S.drill < ndrills && drills[S.drill].setup) setup_frame(c, now, down, status, situation);
    else if (S.drill >= 0 && S.drill < ndrills) {
        const Drill &d = drills[S.drill];
        if (S.locked) {   // (the rest of the last try's presses: neither Steve nor the drill gets them)
            if (down & (1u << K.attack | 1u << K.special | 1u << K.jump | 1u << K.jump_mini)) S.locked = std::max(S.locked, 16);
            callx(c, f_reset_button, steve); callx(c, f_reset_trigger, steve); callx(c, f_clear_command, steve, 1);
            if (callf(c, f_stick_y, steve) > 0.5f) callx(c, f_reset_stick, steve);
            if (!--S.locked && verbose) say("ready again");
        }
        foe_walk(c);
        if (settle) scene_settle(c, d, status, situation);
        else if (S.phase == RESULT && free_play()) {
            if (d.blocks) { blocks_frame(c, d); if (!S.nfilled) begin_try(); }   // (once all his blocks are gone)
            else { S.phase = READY; S.kept = true; }
        } else if (S.phase == RESULT) {
            if (--S.hold <= 0) {
                bool instant = S.reset_mode == RESET_INSTANT && !d.blocks, missed = !S.good;
                home_x += WALK; reset_scene(c, instant); if (WALK) say("start x %.2f", home_x);
                if (instant && missed) S.locked = 24;
            }
        } else if (d.elytra) elytra_frame(c, d, status, situation, y);
        else {
            const int bit[IN_COUNT] = {K.attack, K.special, K.jump, K.guard, K.catch_};
            bool changed = status != last_status;
            if (S.phase == RUNNING && !frozen) S.frame++;   // (a hit freezes Steve too: those frames are not his)
            else if (S.phase != RUNNING && !d.blocks && d.steps && !S.locked) {   // the first step starts the count
                const Step &p = d.step[0];
                float x = callf(c, f_pos_x, steve);
                bool ground = situation == K.ground, stick = ground && jump_first(d) && changed && is_squat(status) && !(down >> K.jump & 1);
                if (stick || (p.input == IN_STATUS ? changed && status == p.status_kind : (down >> bit[p.input] & 1) && ground)) start_try(c, d, x, y);
                else if (ground) follow(c, d, x, y, status);
                if (stick) { S.frame = 1; S.press[S.presses++] = {IN_JUMP, 0}; S.hit[0] = 0; squatted = true; }   // (a jump by the stick: no button tells, the jump squat does)
            }
            if (S.phase == RUNNING && jump_first(d) && !d.blocks && !squatted) {
                // The jump may wait for a landing or a move to end: the count starts with the jump squat, a frame after a press.
                if (is_squat(status)) {
                    int waited = S.frame - 1;
                    squatted = true;
                    if (waited > 0) {
                        S.frame -= waited;
                        for (int i = 0; i < S.presses; i++) S.press[i].frame = std::max(0, S.press[i].frame - waited);
                        for (int i = 0; i < d.steps; i++) if (S.hit[i] >= 0) S.hit[i] = std::max(0, S.hit[i] - waited);
                    }
                } else if (S.frame > 20) begin_try();   // (no jump came of it)
            }
            if (is_squat(status)) two_buttons |= (now >> K.jump & 1) && (now >> K.jump_mini & 1);
            hop_now = changed && is_squat(last_status) && (status == K.jumping || status == 0x1e5) ? (callx(c, f_is_flag, steve, (u32)K.hop_mini) & 1 ? HOP_SHORT : HOP_FULL) : HOP_ANY;
            if (hop_now && verbose) say("  %s hop at frame %d", hop_now == HOP_SHORT ? "short" : "full", S.phase == RUNNING ? S.frame : -1);
            if (verbose > 1 && changed) say("  frame %d: status %#x, %.2f up", S.phase == RUNNING ? S.frame : -1, status, (y - home_y) / S.grid);
            if (S.phase == RUNNING) {
                for (int i = 0; i < IN_COUNT; i++)
                    if (down >> bit[i] & 1) {
                        if (S.presses < 64) S.press[S.presses++] = {i, S.frame};
                        if (i == IN_SPECIAL) block_x = callf(c, f_pos_x, steve);
                        if (!d.blocks) take(d, i, 0);
                    }
                // A second jump button pressed while the first is down is no new bit above: the jump count tells, a frame later.
                int pressed = 0;
                for (int i = 0; i < S.presses; i++) pressed += S.press[i].input == IN_JUMP;
                if (changed && is_squat(status) && !pressed && S.frame && S.presses < 64) {   // (a jump by the stick)
                    S.press[S.presses++] = {IN_JUMP, S.frame - 1}; pressed++;
                    S.frame--; if (!d.blocks) take(d, IN_JUMP, 0); S.frame++;
                }
                if (jumps > last_jumps && jumps > pressed && S.frame && S.presses < 64) {
                    S.press[S.presses++] = {IN_JUMP, S.frame - 1};
                    S.frame--; if (!d.blocks) take(d, IN_JUMP, 0); S.frame++;
                }
                if (changed && !d.blocks) take(d, IN_STATUS, status);
                if (!d.blocks && (squatted || !jump_first(d))) timing_frame(d, y, situation);
            }
            if (d.blocks) blocks_frame(c, d);
        }
    }
    if (S.drill >= 0 && S.drill < ndrills && !drills[S.drill].setup && !drills[S.drill].blocks) timing_alive(c, status);
    kit_frame(c);
    last_jumps = jumps; last_status = status; last_situation = situation;
    read_camera();
}

// STEVELAB_DUMP_ALL=1 (tests): the overlay of every frame of Steve's, drawn while the game waits
static bool dump_all, dumping;
static float dump_x, dump_y;
static HANDLE dump_go, dump_done;
static void frame_line(Ctx *c, void *) {
    u64 agent = c->x[0], boma = agent ? *(u64 *)(uintptr_t)(agent + 0x40) : 0;
    if (boma && *(u32 *)(uintptr_t)(boma + 8) >> 28 == 0) {
        static bool ready;
        if (!ready) {
            ready = true;
            K.pickel = constant(c, "FIGHTER_KIND_PICKEL", -1);
            K.entry_id = constant(c, "FIGHTER_INSTANCE_WORK_ID_INT_ENTRY_ID", 0);
            K.wait = constant(c, "FIGHTER_STATUS_KIND_WAIT", 0);
            K.jump_count = constant(c, "FIGHTER_INSTANCE_WORK_ID_INT_JUMP_COUNT", -1);
            K.ground = constant(c, "SITUATION_KIND_GROUND", 0);
            K.attack = constant(c, "CONTROL_PAD_BUTTON_ATTACK", 0);
            K.special = constant(c, "CONTROL_PAD_BUTTON_SPECIAL", 1);
            K.jump = constant(c, "CONTROL_PAD_BUTTON_JUMP", 2);
            K.guard = constant(c, "CONTROL_PAD_BUTTON_GUARD", 3);
            K.catch_ = constant(c, "CONTROL_PAD_BUTTON_CATCH", 4);
            K.jump_mini = 6;   // (the bit both jump buttons together really set, as with the taunts below)
            K.squat = constant(c, "FIGHTER_STATUS_KIND_JUMP_SQUAT", 0xa);
            K.jumping = constant(c, "FIGHTER_STATUS_KIND_JUMP", 0xb);
            K.hop_mini = constant(c, "FIGHTER_STATUS_WORK_ID_FLAG_RESERVE_JUMP_MINI", 0x21000003);
            K.appeal_l = 13; K.appeal_r = 14;   // (likewise: left sets 11 and 13, right 11 and 14)
            say("jump squat %#x, jump %#x, short hop flag %#x, both jump buttons bit %d", K.squat, K.jumping, K.hop_mini, K.jump_mini);
            K.appeal_hi = 10;   // (the bits the up and down taunt really set, seen in a match: the constants of those names say 5 and 6)
            K.appeal_lw = 12;
            say("Steve is kind %d; buttons %d %d %d %d %d, taunts %d %d", K.pickel, K.attack, K.special, K.jump, K.guard, K.catch_, K.appeal_hi, K.appeal_lw);
        }
        if (any_mode || callx(c, f_training) & 1) {
            int entry = (int)callx(c, f_get_int, boma, (u32)K.entry_id);
            AcquireSRWLockExclusive(&lock);
            if (entry == 0 && (int)callx(c, f_kind, boma) == K.pickel) {
                if (boma != steve) {   // (a new match)
                    steve = boma; ticks = 0; foe = 0; last_buttons = ~0u; settle = 0; S.locked = 0; S.phase = READY;
                    S.menu = false; S.drill = -1; S.alive = true; S.state_on = false; S.kept = false; state_forget();
                    say("Steve found");
                }
                steve_frame(c);
                ghost_frame(c);
                S.steve_x = callf(c, f_pos_x, steve); S.steve_y = callf(c, f_pos_y, steve);
                if (dump_all) { dump_x = callf(c, f_pos_x, steve); dump_y = callf(c, f_pos_y, steve); dumping = true; }
            } else if (entry != 0) { foe = boma; foe_seen = ticks; setup_foe_quiet(c); if (verbose > 1) setup_foe_log(c); }
            ReleaseSRWLockExclusive(&lock);
            if (dumping) { dumping = false; SignalObjectAndWait(dump_go, dump_done, 10000, FALSE); }
        }
    }
    line_orig(c);
}

// ---- the screen ------------------------------------------------------------------------------------

static int W, H;                       // the picture's place in the window
static u32 *pix, *textpix;             // premultiplied ARGB; the letters' coverage
static HDC dc, textdc;
static HBITMAP bmp, textbmp;
#define RGBA(r, g, b, a) ((u32)(a) << 24 | (u32)(r) << 16 | (u32)(g) << 8 | (u32)(b))
static const u32 INK = RGBA(244, 244, 242, 255), DIM = RGBA(176, 180, 172, 255), PANEL = RGBA(14, 16, 14, 215), GOOD = RGBA(120, 214, 96, 255),
                 BAD = RGBA(238, 88, 78, 255), GOLD = RGBA(250, 196, 72, 255), CELL = RGBA(52, 57, 50, 255);

static void blend(int x, int y, u32 col, int cover) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    u32 a = (col >> 24) * cover / 255, d = pix[y * W + x], out = 0;
    for (int s = 0; s < 24; s += 8) out |= (((col >> s & 255) * a + (d >> s & 255) * (255 - a)) / 255) << s;
    pix[y * W + x] = out | (a + (d >> 24) * (255 - a) / 255) << 24;
}
static void rect(float x, float y, float w, float h, u32 col) {
    for (int j = std::max(0, (int)y), y1 = std::min(H, (int)(y + h)); j < y1; j++)
        for (int i = std::max(0, (int)x), x1 = std::min(W, (int)(x + w)); i < x1; i++) blend(i, j, col, 255);
}
static void frame_rect(float x, float y, float w, float h, float t, u32 col) {
    rect(x, y, w, t, col); rect(x, y + h - t, w, t, col); rect(x, y + t, t, h - 2 * t, col); rect(x + w - t, y + t, t, h - 2 * t, col);
}
static float text(float x, float y, float size, u32 col, const char *s, int align = 0) {   // align: 0 left, 1 middle, 2 right
    static HFONT fonts[80];
    int px = std::max(8, std::min(79, (int)size));
    if (!fonts[px]) fonts[px] = CreateFontA(-px, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Segoe UI");
    SelectObject(textdc, fonts[px]);
    SIZE z;
    int n = (int)strlen(s);
    GetTextExtentPoint32A(textdc, s, n, &z);
    int w = std::min((int)z.cx, W), h = std::min((int)z.cy, H), ix = (int)(x - (align == 1 ? w / 2 : align == 2 ? w : 0)), iy = (int)y;
    RECT r = {0, 0, w, h};
    FillRect(textdc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
    TextOutA(textdc, 0, 0, s, n);
    GdiFlush();
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) { int a = textpix[j * W + i] & 255; if (a) blend(ix + i, iy + j, col, a); }
    return (float)w;
}
static float text_width(float size, const char *s, int n) {
    text(0, 0, size, 0, "");   // (picks the font)
    SIZE z = {};
    GetTextExtentPoint32A(textdc, s, n, &z);
    return (float)z.cx;
}
static void text_fit(float x, float y, float size, u32 col, const char *s, float room, int align = 0) {   // cut with dots when it is too long
    char t[260];
    snprintf(t, sizeof t, "%s", s);
    int n = (int)strlen(t);
    while (n > 1 && text_width(size, t, (int)strlen(t)) > room) { n--; while (n > 1 && t[n - 1] == ' ') n--; strcpy(t + std::min(n, 250), "..."); }
    text(x, y, size, col, t, align);
}
static void text_lines(float x, float y, float size, u32 col, const char *s, float room, int lines, float step) {   // broken at spaces
    for (; *s && lines; lines--, y += step) {
        int n = (int)strlen(s), cut = n;
        while (cut > 0 && text_width(size, s, cut) > room) { cut--; while (cut > 0 && s[cut] != ' ') cut--; }
        if (cut <= 0 || lines == 1) { text_fit(x, y, size, col, s, room); return; }
        char t[260];
        snprintf(t, sizeof t, "%.*s", cut, s);
        text(x, y, size, col, t);
        s += cut;
        while (*s == ' ') s++;
    }
}
static bool canvas(int w, int h) {
    if (w == W && h == H && pix) return true;
    if (bmp) { DeleteObject(bmp); DeleteObject(textbmp); }
    if (!dc) { dc = CreateCompatibleDC(nullptr); textdc = CreateCompatibleDC(nullptr); SetTextColor(textdc, RGB(255, 255, 255)); SetBkMode(textdc, TRANSPARENT); }
    BITMAPINFO bi = {};
    bi.bmiHeader = {sizeof bi.bmiHeader, w, -h, 1, 32, BI_RGB};
    bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&pix, nullptr, 0);
    textbmp = CreateDIBSection(textdc, &bi, DIB_RGB_COLORS, (void **)&textpix, nullptr, 0);
    if (!bmp || !textbmp) { pix = nullptr; return false; }
    SelectObject(dc, bmp); SelectObject(textdc, textbmp);
    W = w; H = h;
    return true;
}

static bool project(const State &s, float x, float y, float *sx, float *sy) {
    const float in[4] = {x, y, 0, 1};
    float e[4], p[4];
    for (int j = 0; j < 4; j++) { e[j] = 0; for (int i = 0; i < 4; i++) e[j] += in[i] * s.view[4 * i + j]; }
    bool column = fabsf(s.proj[14] + 1) < 1e-3f && fabsf(s.proj[11] + 1) > 1e-3f;
    for (int j = 0; j < 4; j++) { p[j] = 0; for (int i = 0; i < 4; i++) p[j] += e[i] * (column ? s.proj[4 * j + i] : s.proj[4 * i + j]); }
    if (p[3] < 1e-4f) return false;
    *sx = (p[0] / p[3] * 0.5f + 0.5f) * W; *sy = (0.5f - p[1] / p[3] * 0.5f) * H;
    return true;
}

static void draw_menu(const State &s, float u) {
    const int shown = 13, first = 2, list = nrows - first, cur = std::max(0, std::min(s.cursor, nrows - 1));   // (rows 0 and 1, the choices, stay above the list)
    const int top = std::max(0, std::min(cur - first - shown / 2, list - shown)), lines = std::min(list, shown);
    const float w = 660 * u, h = (300 + 32 * lines) * u, x = 48 * u, y = 60 * u, in = x + 26 * u, room = w - 52 * u;
    const Row &at = rows[cur];
    rect(x, y, w, h, PANEL); rect(x, y, 5 * u, h, GOOD);
    text(in, y + 12 * u, 30 * u, INK, "Steve Lab");
    text(x + w - 26 * u, y + 22 * u, 16 * u, DIM, "Attack: start    Special: close", 2);
    float ry = y + 62 * u;
    auto choice = [&](const char *title, const char *const *name, int n, int now, bool here) {
        rect(x + 14 * u, ry, w - 28 * u, 34 * u, here ? RGBA(250, 196, 72, 80) : RGBA(52, 57, 50, 160));
        text(in, ry + 4 * u, 20 * u, INK, title);
        float cx = x + w - 26 * u;
        for (int i = n - 1; i >= 0; i--) {   // (all the choices side by side, the one in use lit)
            float tw = text_width(18 * u, name[i], (int)strlen(name[i])) + 24 * u;
            if (i == now) rect(cx - tw, ry + 4 * u, tw, 26 * u, GOLD);
            text(cx - tw / 2, ry + 4 * u, 18 * u, i == now ? RGBA(20, 22, 18, 255) : DIM, name[i], 1);
            cx -= tw + 6 * u;
        }
    };
    choice("Reset after a try", reset_name, RESET_MODES, s.reset_mode, at.kind == ROW_RESET);
    ry += 38 * u;
    choice("Tools", tool_name, TOOL_KINDS, s.tool, at.kind == ROW_TOOL);
    const float ly = ry + 44 * u;
    for (int i = top; i < top + lines; i++) {
        const Row &r = rows[first + i];
        ry = ly + 32 * (i - top) * u;
        if (r.kind == ROW_GROUP) { text_fit(in, ry + 8 * u, 15 * u, GOOD, drills[r.drill].group, room); rect(in, ry + 29 * u, room, std::max(1.f, u), RGBA(120, 214, 96, 60)); continue; }
        if (first + i == cur) rect(x + 14 * u, ry, w - 28 * u, 30 * u, RGBA(120, 214, 96, 70));
        text_fit(in + (r.drill >= 0 ? 12 * u : 0), ry + 2 * u, 20 * u, first + i == cur ? INK : DIM, r.drill >= 0 ? drills[r.drill].name : "No drill", room - 60 * u);
        if (r.drill >= 0 && r.drill == s.drill) text(x + w - 26 * u, ry + 6 * u, 15 * u, GOLD, "now", 2);
    }
    if (list > lines) {   // where in the list this is
        float bh = 32 * lines * u;
        rect(x + w - 10 * u, ly, 4 * u, bh, CELL);
        rect(x + w - 10 * u, ly + bh * top / list, 4 * u, bh * lines / list, GOOD);
    }
    const float fy = y + h - 142 * u;
    text_lines(in, fy, 16 * u, GOLD, at.kind == ROW_RESET ? reset_hint[s.reset_mode] : at.kind == ROW_TOOL ? "What Steve's tools are made of. Every try starts with all four whole and the same resources." : at.kind == ROW_DRILL ? drills[at.drill].hint : "Pick a drill. It starts from where Steve stands, the way he faces.", room, 2, 22 * u);
    text(in, fy + 56 * u, 15 * u, DIM, at.kind == ROW_RESET || at.kind == ROW_TOOL ? "Left / Right or Attack: change" : "Left / Right: next group    Top rows: reset and tools");
    text(in, fy + 80 * u, 15 * u, DIM, "F9 or Shield + Down taunt: this menu");
    text(in, fy + 104 * u, 15 * u, DIM, "Shield + Side taunt: save state    Shield + Up taunt: load it (setups: start over)");
}
static void draw_header(const State &s, const Drill &d, float x, float y, float w, float u) {
    text(x + 16 * u, y + 8 * u, 21 * u, INK, d.name);
    char t[100];
    snprintf(t, sizeof t, "%d / %d    streak %d    best %d", s.wins, s.tries, s.streak, s.best_streak);
    text(x + w - 16 * u, y + 11 * u, 17 * u, DIM, t, 2);
}
// The panel steps aside for Steve and the ghosts (gx0 to gx1): middle, left or right, the first where they are not behind it.
// It stays there for the drill.
static int bar_first;                  // STEVELAB_BAR=0|1|2: where it starts (tests)
static void bar_place(const State &s, float u, float h, float mid, float side, float gx0, float gx1, float *x, float *w) {
    static int spot, drill = -1;
    const float wide[3] = {mid, side, side}, at[3] = {(W - wide[0]) / 2, 24 * u, W - 24 * u - wide[2]};
    if (drill != s.drill) { drill = s.drill; spot = bar_first; }
    float hx, hy, fx, fy;
    if (s.cam && (!dump_all || drills[s.drill].setup) && project(s, s.steve_x, s.steve_y + 20, &hx, &hy) && project(s, s.steve_x, s.steve_y, &fx, &fy)) {
        const float half = (fy - hy) * 0.5f;         // (about his width with the arms out)
        const bool high = hy < 24 * u + h + 12 * u;
        auto behind = [&](int i) { return (high && hx + half > at[i] && hx - half < at[i] + wide[i]) || (gx0 < gx1 && gx1 > at[i] && gx0 < at[i] + wide[i]); };
        if (behind(spot)) for (int i = 0; i < 3; i++) if (!behind(i)) { spot = i; break; }
    }
    *x = at[spot]; *w = wide[spot];
}
static void draw_timing(const State &s, const Drill &d, float u) {
    const int FR = 60;
    float w, x, lane = 24 * u, h = (104 + 26 * d.steps) * u, y = 24 * u;
    bar_place(s, u, h, 1100 * u, 880 * u, 0, 0, &x, &w);
    float cw = floorf((w - 180 * u) / FR), bx = x + 164 * u, by = y + 44 * u;
    rect(x, y, w, h, PANEL);
    draw_header(s, d, x, y, w, u);
    int from = std::max(0, s.frame - (FR - 6));   // (a combo longer than a second scrolls)
    for (int i = 0; i < d.steps; i++) {
        const Step &p = d.step[i];
        float ly = by + i * 26 * u;
        int base = s.target[i] >= 0 ? s.target[i] : !i || p.after == AFTER_START ? 0 : -1, off = s.hit[i] >= 0 && base >= 0 ? s.hit[i] - base : 0;
        bool ok = off >= p.lo && off <= p.hi && s.hop[i] >= 0;
        text_fit(bx - 10 * u, ly + 2 * u, 16 * u, INK, p.label, 144 * u, 2);
        for (int f = 0; f < FR; f++) {
            int at = f + from;
            bool want = base >= 0 && at >= base + p.lo && at <= base + p.hi, hit = s.hit[i] == at;
            u32 col = hit ? (ok ? GOOD : BAD) : want ? RGBA(250, 196, 72, 235) : CELL;
            rect(bx + f * cw, ly, cw - 1, lane - 3 * u, col);
            if (hit && want) frame_rect(bx + f * cw, ly, cw - 1, lane - 3 * u, 2, INK);
        }
    }
    float end = by + d.steps * 26 * u;
    for (int f = 0; f <= FR; f += 10) {
        char t[8];
        snprintf(t, sizeof t, "%d", f + from);
        text(bx + f * cw + (f == FR ? 0 : cw / 2), end, 13 * u, DIM, t, 1);
    }
    if ((s.phase != READY || s.kept) && s.frame - from < FR) rect(bx + (s.frame - from) * cw + cw / 2 - 1, by - 3 * u, 2, end - by + 2 * u, INK);
    if (s.land >= from && s.land >= 0 && s.land - from < FR) text(bx + (s.land - from) * cw + cw / 2, by - 17 * u, 12 * u, GOLD, "land", 1);
    if (s.phase == READY && s.kept) {   // the last try, and whether the next one can start
        char t[80];
        snprintf(t, sizeof t, s.locked ? "..." : "Walk freely. %s starts the next try", d.steps ? d.step[0].label : "");
        float rw = text_width(16 * u, t, (int)strlen(t));
        text(x + w - 16 * u, y + h - 31 * u, 16 * u, s.locked ? DIM : GOLD, t, 2);
        text_fit(x + 16 * u, y + h - 34 * u, 21 * u, s.good ? GOOD : BAD, s.verdict, w - rw - 56 * u);
    } else if (s.phase == RESULT) text_fit(x + 16 * u, y + h - 34 * u, 21 * u, s.good ? GOOD : BAD, s.verdict, w - 32 * u);
    else {
        char t[60] = "";
        float room = w - 32 * u;
        if (d.foe && s.foe_weight) {                 // (the same combo can be true on a heavy fighter and not on a light one)
            const bool fits = !d.weight_lo || (s.foe_weight >= d.weight_lo && s.foe_weight <= d.weight_hi);
            snprintf(t, sizeof t, d.weight_lo ? fits ? "Weight %d: true here" : "Weight %d: true on %d to %d" : "Weight %d", s.foe_weight, d.weight_lo, d.weight_hi);
            room -= text_width(16 * u, t, (int)strlen(t)) + 24 * u;
            text(x + w - 16 * u, y + h - 31 * u, 16 * u, !d.weight_lo ? DIM : fits ? GOOD : GOLD, t, 2);
        }
        text_fit(x + 16 * u, y + h - 31 * u, 16 * u, DIM, s.phase == READY ? d.hint : "", room);
    }
}
#include "ghost.inc"
static void draw_blocks(const State &s, const Drill &d, float u) {
    const Eye eye = eye_of(s);
    for (int n = 0; n < 2 * d.cells && eye.on; n++) {   // (those that are done last, on top)
        const int i = n % d.cells;
        if (s.filled[i] != (n >= d.cells)) continue;
        const float mx = s.ax + d.cell[i].x * s.dir * s.grid, foot = s.ay + (d.cell[i].y - 0.5f) * s.grid;
        const Box b = ghost_box(eye, G_DIRT, mx, foot);
        GhostMark m = {};
        if (b.w <= 0 || !see(eye, mx, foot + s.grid / 2, s.grid / 2, &m.x, &m.y)) continue;
        m.number = i + 1;
        m.steve = holds_steve(s, mx, foot);
        m.state = s.filled[i] ? MARK_DONE : MARK_WAITING;
        for (int k = 0; k < d.cells; k++) {          // (a side that lies against another block is not seen)
            const int dx = (d.cell[k].x - d.cell[i].x) * (s.dir < 0 ? -1 : 1), dy = d.cell[k].y - d.cell[i].y;
            m.hide |= !dx && dy == 1 ? HIDE_TOP : !dy && dx == -1 ? HIDE_LEFT : !dy && dx == 1 ? HIDE_RIGHT : 0;
        }
        draw_marked(eye, G_DIRT, mx, foot, b, m, u);
    }
    float w = 620 * u, h = 100 * u, x = (W - w) / 2, y = 24 * u;
    rect(x, y, w, h, PANEL);
    draw_header(s, d, x, y, w, u);
    char t[80];
    if (s.phase == RESULT) { text(x + 16 * u, y + 52 * u, 24 * u, GOOD, s.verdict); return; }
    snprintf(t, sizeof t, "%.2f s", s.phase == RUNNING ? s.frame / 60.f : 0.f);
    text(x + 16 * u, y + 44 * u, 34 * u, INK, t);
    snprintf(t, sizeof t, "%d / %d blocks", s.nfilled, d.cells);
    text(x + 170 * u, y + 56 * u, 20 * u, GOLD, t);
    if (s.best_time) { snprintf(t, sizeof t, "best %.2f s", s.best_time / 60.f); text(x + w - 16 * u, y + 56 * u, 20 * u, DIM, t, 2); }
}
#include "setups.inc"
#include "elytra_draw.inc"
static void draw(const State &s) {
    float u = H / 1080.f;
    memset(pix, 0, (size_t)W * H * 4);
    if (!s.menu && s.drill >= 0 && s.drill < ndrills) { const Drill &d = drills[s.drill]; if (d.setup) draw_setup(s, d, u); else if (d.blocks) draw_blocks(s, d, u); else if (d.elytra) draw_elytra(s, d, u); else draw_timing(s, d, u); }
    if (s.menu) draw_menu(s, u);
    if (s.note_left) { rect(W / 2 - 420 * u, H - 250 * u, 840 * u, 44 * u, PANEL); text(W / 2.f, H - 243 * u, 21 * u, INK, s.note, 1); }
    else if (s.drill < 0 && !s.menu && ticks < 480) {
        rect(W / 2 - 300 * u, 24 * u, 600 * u, 40 * u, PANEL);
        text(W / 2.f, 30 * u, 19 * u, INK, "Steve Lab ready: F9 or Shield + Down taunt", 1);
    }
}
static void dump(int n) {   // (tests: the overlay as a picture)
    char path[MAX_PATH + 40];
    snprintf(path, sizeof path, "%s\\hud_%05d.bmp", dump_dir, n);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    BITMAPFILEHEADER fh = {0x4d42, (DWORD)(54 + W * H * 4), 0, 0, 54};
    BITMAPINFOHEADER ih = {40, W, -H, 1, 32, BI_RGB};
    fwrite(&fh, 14, 1, f); fwrite(&ih, 40, 1, f); fwrite(pix, 4, (size_t)W * H, f);
    fclose(f);
}

// The same for STEVELAB_DUMP_ALL: hud_N.rle ("SLR1", width, height, then pairs of a count and a pixel) and a line in ticks.txt:
// frame of Steve's, phase, frame of the try, buttons, his feet on the picture (x, y), the drill, his status
static void dump_packed() {
    static FILE *log;
    static u32 out[1 << 17];
    char path[MAX_PATH + 40];
    if (!log) { snprintf(path, sizeof path, "%s\\ticks.txt", dump_dir); log = fopen(path, "w"); }
    snprintf(path, sizeof path, "%s\\hud_%05d.rle", dump_dir, (int)ticks);
    FILE *f = fopen(path, "wb");
    if (!log || !f) return;
    const u32 head[3] = {0x31524c53, (u32)W, (u32)H};
    fwrite(head, 4, 3, f);
    int n = 0;
    for (int i = 0, all = W * H; i < all;) {
        int j = i + 1;
        while (j < all && pix[j] == pix[i]) j++;
        out[n++] = j - i; out[n++] = pix[i]; i = j;
        if (n == 1 << 17) { fwrite(out, 4, n, f); n = 0; }
    }
    fwrite(out, 4, n, f);
    fclose(f);
    float x = -1, y = -1;
    if (S.cam) project(S, dump_x, dump_y, &x, &y);
    fprintf(log, "%d %d %d %u %.1f %.1f %d %d\n", (int)ticks, S.phase, S.frame, last_buttons, x, y, S.drill, last_status);
    fflush(log);
}

static BOOL CALLBACK find_game(HWND h, LPARAM out) {
    DWORD pid;
    char cls[32];
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || !GetClassNameA(h, cls, sizeof cls) || strcmp(cls, "ssbu") || !IsWindowVisible(h)) return TRUE;
    *(HWND *)out = h;
    return FALSE;
}
static DWORD WINAPI hud_thread(void *) {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "SteveLabHud";
    RegisterClassA(&wc);
    HWND hud = CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, wc.lpszClassName, "", WS_POPUP, 0, 0, 1, 1,
                               nullptr, nullptr, wc.hInstance, nullptr);
    HWND game = nullptr;
    bool shown = false, was[3] = {};
    u64 last = ~0ull;
    int still = 0;
    static State s;
    for (;; Sleep(8)) {
        MSG m;
        while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        if (dump_all) {
            if (WaitForSingleObject(dump_go, 200)) continue;
            if (canvas(1920, 1080)) { draw(S); dump_packed(); }
            SetEvent(dump_done);
            continue;
        }
        if (dump_dir[0]) {
            AcquireSRWLockShared(&lock);
            u64 now = ticks;
            if (now / 20 != last / 20 && S.alive && canvas(1920, 1080)) { draw(S); last = now; dump((int)now); }
            ReleaseSRWLockShared(&lock);
            continue;
        }
        if (!game || !IsWindow(game)) { game = nullptr; EnumWindows(find_game, (LPARAM)&game); if (!game) { Sleep(200); continue; } }
        bool front = GetForegroundWindow() == game;
        static const int keys[3] = {VK_F9, VK_F10, VK_F12};
        volatile LONG *const flags[3] = {&key_menu, &key_save, &key_reload};
        for (int i = 0; i < 3; i++) {
            bool on = front && GetAsyncKeyState(keys[i]) < 0;
            if (on && !was[i] && s.alive) InterlockedExchange(flags[i], 1);
            was[i] = on;
        }
        AcquireSRWLockShared(&lock);
        s = S;
        u64 t = ticks;
        ReleaseSRWLockShared(&lock);
        bool moved = t != last;
        still = moved ? 0 : still + 1;   // (the match is over, or paused: the overlay goes)
        last = t;
        bool show = s.alive && still < 30 && front;
        if (!show) { if (shown) { ShowWindow(hud, SW_HIDE); shown = false; } continue; }
        if (!moved) continue;
        RECT r;
        POINT o = {0, 0};
        GetClientRect(game, &r); ClientToScreen(game, &o);
        int cw = r.right, ch = r.bottom;
        if (cw < 160 || ch < 90) continue;
        int w = std::min(cw, ch * 16 / 9), h = std::min(ch, cw * 9 / 16);   // (the picture, without its bars)
        if (!canvas(w, h)) continue;
        AcquireSRWLockShared(&lock);   // (the drills' list is read while drawing)
        draw(s);
        ReleaseSRWLockShared(&lock);
        POINT at = {o.x + (cw - w) / 2, o.y + (ch - h) / 2}, zero = {0, 0};
        SIZE z = {w, h};
        BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(hud, nullptr, &at, &z, dc, &zero, 0, &bf, ULW_ALPHA);
        if (!shown) { ShowWindow(hud, SW_SHOWNOACTIVATE); shown = true; }
        
    }
}

extern "C" MOD_EXPORT void mod_init(const HookApi *a) {
    api = a;
    HMODULE me;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const char *)&mod_init, &me);
    GetModuleFileNameA(me, ini_path, sizeof ini_path - 4);
    strcpy(strrchr(ini_path, '\\') + 1, "steve_lab.ini");
    snprintf(cfg_path, sizeof cfg_path, "%.*s.cfg", (int)strlen(ini_path) - 4, ini_path);
    const char *e;
    if ((e = getenv("STEVELAB_OFF"))) SNAP_OFF = (float)atof(e);
    if ((e = getenv("STEVELAB_WALK"))) WALK = (float)atof(e);
    any_mode = (e = getenv("STEVELAB_ANYMODE")) && *e == '1';
    if ((e = getenv("STEVELAB_BAR"))) bar_first = std::max(0, std::min(2, atoi(e)));
    if ((e = getenv("STEVELAB_DRILL"))) auto_drill = atoi(e);
    if ((e = getenv("STEVELAB_VERBOSE"))) verbose = atoi(e);
    test_tilt = getenv("STEVELAB_TILT") != nullptr;
    quick = getenv("STEVELAB_QUICK") != nullptr;
    if ((e = getenv("STEVELAB_DUMP"))) snprintf(dump_dir, sizeof dump_dir, "%s", e);
    if ((dump_all = dump_dir[0] && getenv("STEVELAB_DUMP_ALL"))) { dump_go = CreateEventA(nullptr, FALSE, FALSE, nullptr); dump_done = CreateEventA(nullptr, FALSE, FALSE, nullptr); }
    S.drill = -1;
    load_choices();
    if ((e = getenv("STEVELAB_RESET"))) S.reset_mode = !_stricmp(e, "instant");   // (tests; not saved)
    if ((e = getenv("STEVELAB_TOOLS"))) for (int i = 0; i < TOOL_KINDS; i++) if (!_stricmp(e, tool_name[i])) S.tool = i;   // (likewise)
    load_drills();
    setup_init();
    if (!api->install_name("_ZN7lua2cpp16L2CFighterCommon31sys_line_system_control_fighterEv", frame_line, nullptr, &line_orig)) { say("no hook: %s", api->error()); return; }
    CloseHandle(CreateThread(nullptr, 0, hud_thread, nullptr, 0, nullptr));
}
