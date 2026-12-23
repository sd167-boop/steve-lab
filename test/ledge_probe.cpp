#define _CRT_SECURE_NO_WARNINGS
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
// Test probe of the LEDGE lane (not part of Steve Lab): puts Steve and the opponent where each try starts, clears the
// blocks, and logs statuses, positions, presses and every block that comes or goes. ledge_run.py builds and drives it.
// The first part (calling the game) is copied from src/steve_lab.cpp.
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

typedef uint64_t u64;
typedef uint32_t u32;

static const HookApi *api;
static HookOrig line_orig;
static char ini_path[MAX_PATH], dump_dir[MAX_PATH];
static int verbose;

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

static struct { int pickel, entry_id, wait, jump_count, ground, attack, special, jump, guard, catch_, appeal_hi, appeal_lw, dead; } K;

struct Try { int at; float sx, sy, slr, fx, fy, flr, pct; int mode; char name[48]; };
static Try tries[64];
static int ntries, cur = -1, every = 0;
static u64 steve, foe;
static int tick, base;
static float G = 10;
static u64 v2(float x, float y) { vec[0] = x; vec[1] = y; vec[2] = vec[3] = 0; return (u64)(uintptr_t)vec; }
static Fn f_active = {"_ZN3app16sv_battle_object9is_activeEj"}, f_category = {"_ZN3app16sv_battle_object8categoryEj"};
static u32 raw_id(Ctx *c, float x, float y) { return (u32)callx(c, f_grid_id, v2(x, y)); }
static u32 block_id(Ctx *c, float x, float y) {
    u32 id = raw_id(c, x, y);
    return id != ~0u && id >> 28 == 4 && callx(c, f_active, id) & 1 && (int)callx(c, f_category, id) == 4 ? id : 0;
}
// the grid: columns by the middle of the cell (…, 75, 85, 95 …), rows by floor(y / 10)
enum { C0 = -16, C1 = 22, R0 = -8, R1 = 10 };
static Fn f_accessor = {"_ZN3app16sv_battle_object15module_accessorEj"};
static Fn f_get_float = {LB("26WorkModule__get_float_impl") "i"};
static int state[C1 - C0 + 1][R1 - R0 + 1], hp_id = -9;
static float hp_was[C1 - C0 + 1][R1 - R0 + 1], rate[C1 - C0 + 1][R1 - R0 + 1];
static int block_state(Ctx *c, u32 id, float *hp) {
    u64 b = callx(c, f_accessor, id);
    if (hp_id == -9) hp_id = constant(c, "ITEM_INSTANCE_WORK_FLOAT_HP", -1);
    *hp = b && hp_id >= 0 ? callf(c, f_get_float, b, (u32)hp_id) : -1;
    return b ? (int)callx(c, f_status, b) : -1;
}
static u32 seen[C1 - C0 + 1][R1 - R0 + 1];
static void scan(Ctx *c, int f, bool wipe) {
    for (int i = C0; i <= C1; i++)
        for (int j = R0; j <= R1; j++) {
            u32 id = block_id(c, i * G + G / 2, j * G + G / 2), &was = seen[i - C0][j - R0];
            if (wipe) { if (id) callx(c, f_remove_item, id); was = 0; continue; }
            if (id != was) say("  f%d block %s x %d..%d y %d..%d", f, !id ? "GONE" : was ? "NEW (replaced)" : "NEW", i * 10, i * 10 + 10, j * 10, j * 10 + 10);
            if (id && id != was) state[i - C0][j - R0] = -2;
            was = id;
            if (!id) continue;
            float hp;
            int st = block_state(c, id, &hp), &old = state[i - C0][j - R0];
            float &h = hp_was[i - C0][j - R0], &r = rate[i - C0][j - R0], now = h - hp;
            if (st != old && st == 0x42) say("  f%d BREAK %d,%d", f, i * 10, j * 10);
            else if (old != -2 && st == 0x41 && fabsf(now - r) > 0.015f) { say("  f%d wear %d,%d hp %.2f now %.2f a frame", f, i * 10, j * 10, hp, now); r = now; }
            if (old == -2) r = 0.02f;
            h = hp;
            old = st;
        }
}
static void place(Ctx *c, u64 b, float x, float y, float lr, int status) {
    callx(c, f_clear_speed, b);
    vec[0] = x; vec[1] = y; vec[2] = vec[3] = 0;
    callx(c, f_set_pos, b, (u64)(uintptr_t)vec);
    call_with_float(c, f_set_lr, b, lr);
    callx(c, f_update_lr, b);
    callx(c, f_change_status, b, (u32)status, 1);
}
static int F_FALL;
static void lift(Ctx *c, const Try &t, int step) {   // round the stage, never through it: a jump that crosses the floor ends under it
    for (int w = 0; w < 2; w++) {
        u64 b = w ? foe : steve;
        if (!b) continue;
        float x = callf(c, f_pos_x, b), y = callf(c, f_pos_y, b), side = x < 0 ? -130.f : 130.f;
        if (step == 0) callx(c, f_force_status, b, (u32)F_FALL, 1);
        if (step == 0) { if (y < -1) x = side; else y += 6; }
        else if (step == 1) y = 70;
        else x = w ? t.fx : t.sx, y = 60;
        place(c, b, x, y, 1, F_FALL);
    }
}
static void put(Ctx *c, const Try &t) {
    static const int full[] = {36, 18, 12, 12, 0, 2, 0};
    callx(c, f_force_status, steve, (u32)(t.sy > 0.5f || t.sy < -0.5f || t.sx > 80 ? F_FALL : K.wait), 1);
    place(c, steve, t.sx, t.sy, t.slr, t.sy > 0.5f || t.sy < -0.5f || t.sx > 80 ? F_FALL : K.wait);
    for (int i = 0; i < 7; i++) {
        int have = (int)callx(c, f_get_material, steve, i);
        if (have != full[i]) callx(c, f_add_material, steve, i, (u32)(full[i] - have));
    }
    if (!foe) return;
    bool air = t.fy > 0.5f || t.fy < -0.5f || t.mode;
    callx(c, f_force_status, foe, (u32)(air ? F_FALL : K.wait), 1);
    place(c, foe, t.fx, t.fy, t.flr, air ? F_FALL : K.wait);
    float now = callf(c, f_damage, foe, 0);
    if (now > 0) call_with_float(c, f_heal, foe, -now);
    if (t.pct > 0) call_with_float(c, f_add_damage, foe, t.pct);
}
static void mats(Ctx *c, char *o) { *o = 0; for (int i = 0; i < 7; i++) sprintf(o + strlen(o), " %d", (int)callx(c, f_get_material, steve, i)); }
static void frame(Ctx *c) {
    tick++;
    int f = tick - base;
    if (cur + 1 < ntries && tick >= tries[cur + 1].at) {
        cur++; base = tick; f = 0;
        scan(c, 0, true);
        lift(c, tries[cur], 0);
        say("TRY %d %s", cur, tries[cur].name);
    } else if (cur >= 0 && f == 6) { scan(c, f, true); put(c, tries[cur]); }
    else if (cur >= 0 && (f == 1 || f == 3)) lift(c, tries[cur], f == 1 ? 1 : 2);
    if (cur < 0) return;
    if (f > 6) scan(c, f, false);
    for (int w = 0; w < 2; w++) {   // (about to be lost: back to the middle, so that the next try can start)
        u64 b = w ? foe : steve;
        if (!b || f < 7) continue;
        float x = callf(c, f_pos_x, b), y = callf(c, f_pos_y, b);
        if (y > -118 && x > -190 && x < 190 && y < 160) continue;
        say("  f%d %s OUT at %.1f, %.1f", f, w ? "FOE" : "steve", x, y);
        callx(c, f_force_status, b, (u32)F_FALL, 1);
        place(c, b, x < 0 ? -110.f : 110.f, 110, 1, F_FALL);
    }
    static u32 last_b; static int last_s[2] = {-1, -1}; static float last_d[2]; static char last_m[64];
    u32 now = (u32)callx(c, f_button, steve);
    for (int w = 0; w < 2; w++) {
        u64 b = w ? foe : steve;
        if (!b) continue;
        int s = (int)callx(c, f_status, b);
        float d = callf(c, f_damage, b, 0), x = callf(c, f_pos_x, b), y = callf(c, f_pos_y, b);
        if (s != last_s[w] || (every && f % every == 0) || d != last_d[w])
            say("  f%d %s status %#x at %.2f, %.2f lr %+.0f sit %d %.1f%%", f, w ? "FOE" : "steve", s, x, y, callf(c, f_lr, b), (int)callx(c, f_situation, b), d);
        last_s[w] = s; last_d[w] = d;
    }
    if (now & ~last_b) say("  f%d press %#x", f, now & ~last_b);
    last_b = now;
    char m[64]; mats(c, m);
    if (strcmp(m, last_m)) { say("  f%d material%s", f, m); strcpy(last_m, m); }
}
static void frame_line(Ctx *c, void *) {
    u64 agent = c->x[0], boma = agent ? *(u64 *)(uintptr_t)(agent + 0x40) : 0;
    if (boma && *(u32 *)(uintptr_t)(boma + 8) >> 28 == 0) {
        static bool ready;
        if (!ready) {
            ready = true;
            K.pickel = constant(c, "FIGHTER_KIND_PICKEL", -1);
            K.entry_id = constant(c, "FIGHTER_INSTANCE_WORK_ID_INT_ENTRY_ID", 0);
            K.wait = constant(c, "FIGHTER_STATUS_KIND_WAIT", 0);
            F_FALL = constant(c, "FIGHTER_STATUS_KIND_FALL", 0xe);
        }
        if ((int)callx(c, f_get_int, boma, (u32)K.entry_id) == 0) { steve = boma; frame(c); }
        else foe = boma;
    }
    line_orig(c);
}
extern "C" MOD_EXPORT void mod_init(const HookApi *a) {
    api = a;
    const char *e = getenv("LEDGE_EVERY");
    if (e) every = atoi(e);
    if ((e = getenv("LEDGE_TRIES"))) {
        FILE *f = fopen(e, "r");
        for (Try *t = tries; f && ntries < 64 && fscanf(f, "%d %f %f %f %f %f %f %f %d %47s", &t->at, &t->sx, &t->sy, &t->slr, &t->fx, &t->fy, &t->flr, &t->pct, &t->mode, t->name) == 10; t++) ntries++;
        if (f) fclose(f);
    }
    say("%d tries", ntries);
    if (!api->install_name("_ZN7lua2cpp16L2CFighterCommon31sys_line_system_control_fighterEv", frame_line, nullptr, &line_orig)) say("no hook: %s", api->error());
}
