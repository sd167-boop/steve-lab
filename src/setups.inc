// Block setups with a clock: the [setup] drills. Included by steve_lab.cpp after its drills, state and drawing helpers.
//
// setup_key() reads the file's lines, setup_start() and setup_frame() run on the game's thread, draw_setup() on the
// screen's (under the lock). setup_reset() is the only way back to the start, setup_hold() says how long a result stays.

enum { MAX_ITEMS = 24 };
enum { AT_CENTER, AT_LEDGE };
enum { FOE_STAND, FOE_HANG, FOE_FALL, FOE_LAUNCH, FOE_SHIELD, FOE_RECOVER, FOE_ACTS };   // (recover: held off the stage for a while after the clock starts, then he has to come back)
static const char *const foe_acts[FOE_ACTS] = {"stand", "hang", "fall", "launch", "shield", "recover"};
struct SetupItem { bool cell, ghost, blast; int x, y; char text[48]; int kind; float gx, gy; bool from_start; };   // a real block to place, a thing only shown, or a move. kind: G_*; gx, gy: in cells, a cell's too; blast: no block, but Steve's TNT set off (counts as a cell); from_start: gx counts from where Steve starts
static bool drawn(const SetupItem &i) { return i.cell || i.ghost; }
struct Setup {
    int anchor; float x, y; bool in;                 // where Steve starts
    bool foe; int foe_anchor, act; float fx, fy, percent, vx, vy;
    SetupItem item[MAX_ITEMS]; int items, cells;
    int target, release;                             // release: the frame a recovering opponent is let go at (0: 40 before the target)
    int move;                                        // the D-pad moves it (move.inc): 0 by its anchor, 1 yes, 2 no
    char group[16];
};
static Setup setups[MAX_DRILLS];                     // (by the drill's number)
static void setup_clear(int n) { setups[n] = Setup(); }
static float setup_percent(int n) { return setups[n].foe ? setups[n].percent : 0; }   // (for kit.inc)

static bool setup_key(int n, const char *key, char *val, int line) {   // false: not a key of a setup
    Setup &s = setups[n];
    char a[32] = "", b[48] = "";
    if (!strcmp(key, "start")) {
        if (sscanf(val, "%31[^,], %f , %f , %47s", a, &s.x, &s.y, b) < 3) { say("line %d: start = anchor, dx, dy, facing", line); return true; }
        s.anchor = !_stricmp(trim(a), "ledge") ? AT_LEDGE : AT_CENTER;
        s.in = !_stricmp(trim(b), "in");
    } else if (!strcmp(key, "opponent")) {
        if (sscanf(val, "%31[^,], %f , %f , %f , %47s", a, &s.fx, &s.fy, &s.percent, b) < 4) { say("line %d: opponent = anchor, dx, dy, percent, state", line); return true; }
        s.foe = true;
        s.foe_anchor = !_stricmp(trim(a), "ledge") ? AT_LEDGE : AT_CENTER;
        s.act = -1;
        for (int i = 0; i < FOE_ACTS; i++) if (!_strnicmp(trim(b), foe_acts[i], strlen(foe_acts[i]))) s.act = i;
        if (s.act < 0) { if (*b) say("line %d: %s is no state for an opponent: stand taken", line, b); s.act = FOE_STAND; }
        if (s.act == FOE_LAUNCH && sscanf(b, "%*[^:]:%f:%f", &s.vx, &s.vy) != 2) say("line %d: launch:vx:vy", line);
    } else if (!strcmp(key, "do") || !strcmp(key, "cell") || !strcmp(key, "ghost") || !strcmp(key, "blast")) {
        if (s.items == MAX_ITEMS) { say("line %d: more than %d steps", line, MAX_ITEMS); return true; }
        SetupItem it = {};
        it.cell = *key == 'c';
        it.ghost = *key == 'g';
        if (*key == 'b') {                           // blast = x, y, label: from where Steve starts, as "start x" of a ghost
            it.cell = it.blast = it.from_start = true; it.kind = G_TNT; it.x = 999 + s.items;
            if (sscanf(val, "%f , %f , %47[^\n]", &it.gx, &it.gy, it.text) < 3) { say("line %d: blast = x, y, label", line); return true; }
        } else if (it.cell) {                        // (a last word that names a thing is its picture: dirt when there is none)
            if (sscanf(val, "%d , %d , %47[^\n]", &it.x, &it.y, it.text) < 2) { say("line %d: a cell is x, y, label, picture", line); return true; }
            it.gx = (float)it.x; it.gy = (float)it.y;
            char *last = strrchr(it.text, ',');
            int kind = last ? ghost_kind(trim(last + 1)) : -1;
            if (kind >= 0) { it.kind = kind; *last = 0; trim(it.text); }
        } else if (it.ghost) {
            const int n = sscanf(val, "%31[^,], %47[^,], %f , %47[^\n]", a, b, &it.gy, it.text);
            it.from_start = !_strnicmp(b, "start", 5);
            if (n < 3 || (it.kind = ghost_kind(trim(a))) < 0 || (sscanf(b + (it.from_start ? 5 : 0), "%f", &it.gx) < 1 && !it.from_start)) { say("line %d: a ghost is dirt | anvil | tnt | table | minecart, x, y, label", line); return true; }
            if (!it.text[0]) snprintf(it.text, sizeof it.text, "%s", trim(a));
        }
        else snprintf(it.text, sizeof it.text, "%s", val);
        s.item[s.items++] = it;
        s.cells += it.cell;
    } else if (!strcmp(key, "target")) s.target = atoi(val);
    else if (!strcmp(key, "release")) s.release = atoi(val);
    else if (!strcmp(key, "move")) { s.move = !_stricmp(val, "yes") ? 1 : 2; if (_stricmp(val, "yes") && _stricmp(val, "no")) say("line %d: move = yes or no", line); }
    else if (!strcmp(key, "group")) snprintf(s.group, sizeof s.group, "%s", val);
    else return !strcmp(key, "source");
    return true;
}

static const char *setup_label(int n) { return setups[n].group[0] ? setups[n].group : "Setup"; }   // (for the menu)

// ---- the game's side -------------------------------------------------------------------------------

static Fn f_ray = {LB("36GroundModule__ray_check_hit_pos_impl") "RKN3phx8Vector2fES6_RS4_b"};
static Fn f_energy = {LB("30KineticModule__get_energy_impl") "i"};
static Fn f_energy_speed = {"_ZN3app8lua_bind35KineticEnergyNormal__set_speed_implEPNS_19KineticEnergyNormalERKN3phx8Vector2fE"};
static Fn f_set_int = {LB("24WorkModule__set_int_impl") "ii"};
static Fn f_set_float = {LB("26WorkModule__set_float_impl") "fi"};
static Fn f_dead_range = {"_ZN3app10shiokarazu14get_dead_rangeEv"};

static struct SetupRun {                             // (guarded by the lock, as S)
    float left, right, floor, left_floor, right_floor;           // the stage: both ends of its floor and its height, in the middle and at the ledge
    float dead[4];                                   // blast lines: left, right, top, bottom
    float sx, sy, fx, fy;                            // where Steve and the opponent start
    float gx, gy;                                    // the middle of cell 0,0
    int prep;                                        // frames until the try can start
    u32 stale;                                       // buttons held since before the start: they count once let go
    bool air, hang, held, ko, foe_away, foe_late, again, was[MAX_ITEMS];
    int done[MAX_ITEMS], best[MAX_ITEMS], against[MAX_ITEMS];   // the frame each block was placed at (-1: not yet); the best try's; the best before this try
    int placed, wrong;                               // blocks placed; the one placed out of order (-1: none)
    bool tnt, blast;                                 // his TNT stands; it was set off
    int again_floor;                                 // how often Steve had to be put on the floor again
    int idle, run, regrab, last;                          // last: the time of the last try (0: none)
    u64 owner; bool laid;                            // the match the stage was measured in; the anchors are known
    u64 began;                                       // the tick the setup was picked at
    u64 since;                                       // the tick the start was ready at (for the picture)
} T;
static struct { bool known; int dash, run, turn_dash, fall, fly, damage_fall, guard_on, guard, cliff0, cliff1, dead, rebirth, standby, reaction, shield, cliff_count, e_damage, e_gravity, guard_hold; } KS;
static volatile bool foe_shields;                    // the opponent's shield button reads as held

static bool ray(Ctx *c, float x, float y, float dx, float dy, float *hx, float *hy) {
    alignas(16) static float from[4], by[4], hit[4];
    if (!find(f_ray)) return false;
    Keep k(c);
    from[0] = x; from[1] = y; by[0] = dx; by[1] = dy; hit[0] = hit[1] = 0;
    c->x[0] = steve; c->x[1] = (u64)(uintptr_t)from; c->x[2] = (u64)(uintptr_t)by; c->x[3] = (u64)(uintptr_t)hit; c->x[4] = 1;   // (1: not the platforms one can drop through)
    api->call(c, f_ray.at);
    *hx = hit[0]; *hy = hit[1];
    return c->x[0] & 1;
}
static float floor_end(Ctx *c, float x, float y, int way, float *end_y) {   // walks the floor from (x, y) to where it stops
    float step = 2, hx, hy;
    if (ray(c, x, y + 2, 0, -4, &hx, &hy)) y = hy;   // (a long ray's hit is a little off)
    for (int i = 0; i < 400 && step > 0.005f; i++) {
        if (ray(c, x + way * step, y + 2, 0, -5, &hx, &hy)) { x += way * step; y = hy; }
        else step *= 0.5f;
    }
    *end_y = y;
    return x;
}
static bool find_stage(Ctx *c) {
    // The widest floor above or below the middle of the stage, or (nothing there) above or below Steve: platforms are narrower.
    float hx, hy, ly, ry, wide = 0;
    const float mids[2] = {0, callf(c, f_pos_x, steve)};
    for (int m = 0; m < 2 && !wide; m++) {
        float from = 120;
        for (int i = 0; i < 8 && from > -60 && ray(c, mids[m], from, 0, -60 - from, &hx, &hy); i++) {
            float x = mids[m], y = hy, z;
            if (ray(c, x, y + 2, 0, -4, &hx, &z)) y = z;
            float l = floor_end(c, x, y, -1, &ly), r = floor_end(c, x, y, 1, &ry);
            if (verbose) say("a floor at %.2f from %.2f to %.2f", y, l, r);
            if (r - l > wide) { wide = r - l; T.left = l; T.right = r; T.floor = y; T.left_floor = ly; T.right_floor = ry; }
            from = y - 1.5f;
        }
    }
    if (!wide) return false;
    const float y = T.floor;
    T.dead[0] = T.left - 130; T.dead[1] = T.right + 130; T.dead[2] = y + 180; T.dead[3] = y - 110;   // (when the game does not tell)
    if (find(f_dead_range)) {
        Keep k(c);
        api->call(c, f_dead_range.at);
        float r[4];
        memcpy(r, &c->v[0], sizeof r);
        say("dead range %.1f %.1f %.1f %.1f", r[0], r[1], r[2], r[3]);
        if (r[0] < -60 && r[1] > 60 && r[2] > y + 40 && r[3] < y - 40) memcpy(T.dead, r, sizeof r);
    }
    say("the floor runs from %.2f to %.2f at %.2f (%.2f and %.2f at its ends)", T.left, T.right, T.floor, T.left_floor, T.right_floor);
    return true;
}
static void setup_constants(Ctx *c) {
    if (KS.known) return;
    KS.known = true;
    KS.fall = constant(c, "FIGHTER_STATUS_KIND_FALL", 0xe);
    KS.dash = constant(c, "FIGHTER_STATUS_KIND_DASH", -1);
    KS.run = constant(c, "FIGHTER_STATUS_KIND_RUN", -1);
    KS.turn_dash = constant(c, "FIGHTER_STATUS_KIND_TURN_DASH", -1);
    KS.fly = constant(c, "FIGHTER_STATUS_KIND_DAMAGE_FLY", -1);
    KS.damage_fall = constant(c, "FIGHTER_STATUS_KIND_DAMAGE_FALL", -1);
    KS.guard_on = constant(c, "FIGHTER_STATUS_KIND_GUARD_ON", -1);
    KS.guard = constant(c, "FIGHTER_STATUS_KIND_GUARD", -1);
    KS.cliff0 = constant(c, "FIGHTER_STATUS_KIND_CLIFF_CATCH_MOVE", -1);
    KS.cliff1 = constant(c, "FIGHTER_STATUS_KIND_CLIFF_WAIT", -1);
    KS.dead = constant(c, "FIGHTER_STATUS_KIND_DEAD", -1);
    KS.rebirth = constant(c, "FIGHTER_STATUS_KIND_REBIRTH", -1);
    KS.standby = constant(c, "FIGHTER_STATUS_KIND_STANDBY", -1);
    KS.reaction = constant(c, "FIGHTER_INSTANCE_WORK_ID_FLOAT_DAMAGE_REACTION_FRAME", -1);
    KS.shield = constant(c, "FIGHTER_INSTANCE_WORK_ID_FLOAT_GUARD_SHIELD", -1);
    KS.cliff_count = constant(c, "FIGHTER_INSTANCE_WORK_ID_INT_CLIFF_COUNT", -1);
    KS.e_damage = constant(c, "FIGHTER_KINETIC_ENERGY_ID_DAMAGE", -1);
    KS.e_gravity = constant(c, "FIGHTER_KINETIC_ENERGY_ID_GRAVITY", -1);
    KS.guard_hold = constant(c, "CONTROL_PAD_BUTTON_GUARD_HOLD", -1);
    say("statuses: fall %#x fly %#x tumble %#x guard %#x %#x ledge %#x-%#x dead %#x rebirth %#x standby %#x", KS.fall, KS.fly, KS.damage_fall, KS.guard_on, KS.guard,
        KS.cliff0, KS.cliff1, KS.dead, KS.rebirth, KS.standby);
}

// Clearing the speed leaves a launch going: put back, he slid on into Steve and pushed him away; held at the blast line, he flew over it.
static void stop_knockback(Ctx *c, u64 boma) {
    if (!KS.known || KS.e_damage < 0) return;
    u64 e = callx(c, f_energy, boma, (u32)KS.e_damage);
    if (e) callx(c, f_energy_speed, e, v2(0, 0));
}
static void hold_at(Ctx *c, u64 boma, float x, float y) {
    callx(c, f_clear_speed, boma); stop_knockback(c, boma);
    vec[0] = x; vec[1] = y; vec[2] = vec[3] = 0;
    callx(c, f_set_pos, boma, (u64)(uintptr_t)vec);
}
static void put(Ctx *c, u64 boma, float x, float y, float lr, int status) {
    bool stood = (int)callx(c, f_situation, boma) == K.ground;
    callx(c, f_force_status, boma, (u32)K.wait, 1);  // (out of hitstun, a ledge, a fall or a knockdown)
    if (status == K.wait && stood && fabsf(callf(c, f_pos_y, boma) - y) > 1) { status = KS.fall; y += 1; }   // (from one floor to another it has to land: setup_frame stands it up. From the air it must not: a fall would catch on the stage's side)
    if (status == K.wait) { place(c, boma, x, y, lr); return; }
    hold_at(c, boma, x, y);
    call_with_float(c, f_set_lr, boma, lr);
    callx(c, f_update_lr, boma);
    callx(c, f_force_status, boma, (u32)status, 1);
    hold_at(c, boma, x, y);
}
static int fall_status() { return KS.fall; }
static float stun_left(Ctx *c, u64 boma) { return KS.reaction < 0 ? 0 : callf(c, f_kit_float, boma, (u32)KS.reaction); }   // his hitstun, in frames
static bool foe_there() { return foe && ticks - foe_seen < 30; }
static bool foe_gone(int st) { return st == KS.dead || st == KS.rebirth || st == KS.standby; }
static bool foe_hangs(int st) { return st >= KS.cliff0 && st <= KS.cliff1; }

// A fighter set straight from below the stage to its top catches on the side: it goes out, up and over, a frame each.
// And one set down through a platform lands on it: out past the side, down, and then in to (tx, ty) underneath.
static bool go_round(Ctx *c, u64 boma, int st, float tx, float ty) {
    float x = callf(c, f_pos_x, boma), y = callf(c, f_pos_y, boma), hx, hy;
    if (y > ty + 8 && !foe_hangs(st) && !foe_gone(st) && ray(c, tx, y + 2, 0, ty - y, &hx, &hy) && hy > ty + 3) {
        bool left = x - T.left < T.right - x, out = x < T.left - 8 || x > T.right + 8;
        callx(c, f_force_status, boma, (u32)KS.fall, 1);
        hold_at(c, boma, out ? x : left ? T.left - 12 : T.right + 12, out ? ty + 6 : y);
        return true;
    }
    if (y > T.floor - 1 || foe_hangs(st) || foe_gone(st)) return false;
    if (x > T.left - 8 && x < T.right + 8) hold_at(c, boma, x - T.left < T.right - x ? T.left - 12 : T.right + 12, y);
    else hold_at(c, boma, x, T.floor + 30);
    return true;
}
static void setup_foe_put(Ctx *c, const Setup &s) {
    if (!s.foe || !foe_there()) return;
    int st = (int)callx(c, f_status, foe);
    T.foe_away = foe_gone(st);
    T.again = go_round(c, foe, st, T.fx, T.fy);
    if (T.again) return;
    if (T.foe_away) return;                          // (it comes back by itself; tried again every frame)
    bool air = s.act == FOE_HANG || s.act == FOE_FALL || s.act == FOE_LAUNCH || s.act == FOE_RECOVER;
    put(c, foe, T.fx, T.fy, s.act == FOE_HANG ? (T.fx > 0 ? -1.f : 1.f) : T.fx > T.sx ? -1.f : 1.f, air ? KS.fall : K.wait);
    if (KS.cliff_count >= 0) callx(c, f_set_int, foe, 0, (u32)KS.cliff_count);   // (the ledge can only be taken so often without landing)
    if (KS.shield >= 0) call_with_float(c, f_set_float, foe, 50, (u32)KS.shield);
    if (air && K.jump_count >= 0) callx(c, f_set_int, foe, 1, (u32)K.jump_count);   // (his double jump is still there)
    kit_foe_percent(c);
    T.regrab = 40;
}
static int foe_release(const Setup &s) { return s.act != FOE_RECOVER ? 0 : s.release ? s.release : std::max(20, s.target - 40); }
static bool foe_held(const Setup &s) { return s.foe && S.phase == RUNNING && S.frame < foe_release(s); }
static void setup_foe_wait(Ctx *c, const Setup &s) { // keeps the opponent as the setup wants it until the clock starts
    if (!s.foe || !foe_there()) return;
    int st = (int)callx(c, f_status, foe);
    if (T.foe_away || T.again || foe_gone(st)) { setup_foe_put(c, s); return; }
    float x = callf(c, f_pos_x, foe), y = callf(c, f_pos_y, foe);
    if (T.regrab) T.regrab--;
    if (s.act == FOE_FALL || s.act == FOE_LAUNCH || s.act == FOE_RECOVER) {
        if (st != KS.fall && !T.regrab) setup_foe_put(c, s); else hold_at(c, foe, T.fx, T.fy);
    }
    else if (s.act == FOE_HANG) { if (!foe_hangs(st) && !T.regrab) setup_foe_put(c, s); }
    else if (!T.regrab && (fabsf(x - T.fx) > 4 || fabsf(y - T.fy) > 4)) setup_foe_put(c, s);
    else if (s.act == FOE_SHIELD) {
        if (KS.shield >= 0) call_with_float(c, f_set_float, foe, 50, (u32)KS.shield);
        if (st == K.wait && !T.regrab) { callx(c, f_change_status, foe, (u32)KS.guard_on, 1); T.regrab = 20; }
    }
}
static bool foe_set(Ctx *c, const Setup &s) {        // is it standing, shielding or hanging as it should?
    if (!s.foe || !foe_there() || s.act == FOE_FALL || s.act == FOE_LAUNCH || s.act == FOE_RECOVER) return true;
    int st = (int)callx(c, f_status, foe);
    return s.act == FOE_HANG ? foe_hangs(st) : s.act == FOE_SHIELD ? st == KS.guard || st == KS.guard_on : st == K.wait;
}
static void setup_foe_go(Ctx *c, const Setup &s) {   // the clock starts
    if (!s.foe || !foe_there() || T.foe_away || s.act != FOE_LAUNCH) return;
    float v = sqrtf(s.vx * s.vx + s.vy * s.vy);
    callx(c, f_force_status, foe, (u32)KS.fly, 0);
    // The game's launch speed is 0.03 of the knockback, its hitstun 0.4. (After the status: its start clears it.)
    if (KS.reaction >= 0) call_with_float(c, f_set_float, foe, v / 0.03f * 0.4f, (u32)KS.reaction);
    u64 e = callx(c, f_energy, foe, (u32)KS.e_damage);
    if (e) callx(c, f_energy_speed, e, v2(s.vx * S.dir, s.vy));
}
static Fn f_speed_x = {LB("35KineticModule__get_sum_speed_x_impl") "i"}, f_speed_y = {LB("35KineticModule__get_sum_speed_y_impl") "i"};
static void keep_alive(Ctx *c, u64 boma, bool *out) {   // stops a fighter short of the blast lines: a KO would hold up the next try
    float x = callf(c, f_pos_x, boma), y = callf(c, f_pos_y, boma);
    float vx = callf(c, f_speed_x, boma, (u64)-1), vy = callf(c, f_speed_y, boma, (u64)-1), nx = x + 2 * vx, ny = y + 2 * vy;
    const float in = 14;
    if (nx < T.dead[0] + in || nx > T.dead[1] - in || ny < T.dead[3] + in || ny > T.dead[2] - in) {
        *out = true;
        hold_at(c, boma, std::max(T.dead[0] + in, std::min(T.dead[1] - in, x)), std::max(T.dead[3] + in, std::min(T.dead[2] - in, y)));
    }
}

// How long a result stays before the reset, in frames (0: at once). A move after the last block gets the time to be made.
static int setup_hold(const Setup &s, bool good) {
    if (quick) return 1;
    if (s.items && s.item[s.items - 1].blast && good) return 70;   // (long enough to see it go up)
    return good ? 45 : 6;                            // (just long enough to read what happened; Free play waits for Shield + Up taunt)
}
static void setup_reset(Ctx *c) {                    // back to the start: the blocks, Steve, the opponent, the clock
    int gone = clear_blocks(c, S.ax, S.ay);
    begin_try();
    kit_reset(c);
    T.prep = 28; T.held = false; T.placed = 0; T.wrong = -1; T.ko = T.foe_late = false; T.idle = T.run = 0;
    foe_shields = false; T.tnt = T.blast = false;
    memcpy(T.against, T.best, sizeof T.against);
    for (int i = 0; i < MAX_ITEMS; i++) { T.done[i] = -1; T.was[i] = false; }
    if (verbose) say("setup reset, %d blocks removed", gone);
}
static void setup_place(Ctx *c, const Setup &s) {
    put(c, steve, T.sx, T.sy, s.anchor == AT_LEDGE && s.in ? -S.dir : S.dir, T.air || T.hang ? KS.fall : K.wait);
    if (T.hang && KS.cliff_count >= 0) callx(c, f_set_int, steve, 0, (u32)KS.cliff_count);
    setup_foe_put(c, s);
}
static void move_layout(Ctx *c, const Setup &s);     // move.inc
static bool setup_layout(Ctx *c, const Setup &s) {   // the anchors, in the game's units
    if (!find_stage(c)) { note("No floor found here for this setup"); return false; }
    float g = S.grid, mx;
    bool ledge = s.anchor == AT_LEDGE;
    // The right ledge, or the left one where the right end is out of play (the Training stage's floor runs on past the blast line there).
    float side = T.right < T.dead[1] - 40 ? 1.f : -1.f, edge = side > 0 ? T.right : T.left, edge_y = side > 0 ? T.right_floor : T.left_floor;
    if (ledge) S.dir = side;
    float middle = T.left < -40 && T.right > 40 ? 0 : (T.left + T.right) / 2;   // (stages are built around 0)
    mx = middle;
    float ax = ledge ? edge : mx, ay = ledge ? edge_y : T.floor;
    T.sx = ax + s.x * S.dir; T.sy = ay + s.y;
    T.air = s.y > 1 || T.sx > T.right || T.sx < T.left;
    // In the air just under the edge and facing it, Steve holds the ledge.
    T.hang = ledge && s.in && s.y < 0 && s.y > -15 && s.x > 0 && s.x < 15;
    if (T.hang) T.air = false;
    float px, py;                                    // (a start on a platform is no start in the air)
    if (T.air && s.y > 1 && ray(c, T.sx, T.sy + 2, 0, -5, &px, &py)) { T.air = false; T.sy = py; }
    // Right on the line between two block cells the same presses can miss the cell: one unit further on is inside.
    float line = roundf(T.sx / g) * g;
    if (!T.air && !ledge && fabsf(T.sx - line) < 1) T.sx = line + S.dir;
    T.fx = (s.foe_anchor == AT_LEDGE ? edge : mx) + s.fx * (s.foe_anchor == AT_LEDGE ? side : S.dir);
    T.fy = (s.foe_anchor == AT_LEDGE ? edge_y : T.floor) + s.fy;
    if (ledge) { grid_middle(c, edge - S.dir * 0.05f, ay + g / 2, &T.gx, &T.gy); T.gx += S.dir * g; }   // (column -1 holds the last of the floor)
    else grid_middle(c, T.sx, ay + g / 2, &T.gx, &T.gy);
    S.ax = T.gx; S.ay = T.gy;
    T.laid = true;
    say("Steve at %.2f, %.2f; opponent at %.2f, %.2f (%s); cell 0,0 at %.2f, %.2f; +x is %+.0f", T.sx, T.sy, T.fx, T.fy, s.foe ? foe_acts[s.act] : "none", T.gx, T.gy, S.dir);
    move_layout(c, s);
    return true;
}
static bool setup_start(Ctx *c, int n) {             // from start_drill: false for the other kinds
    if (!drills[n].setup) return false;
    setup_constants(c);
    S.tries = S.wins = S.streak = S.best_streak = S.best_time = 0;
    S.dir = callf(c, f_lr, steve) < 0 ? -1.f : 1.f;
    S.ax = callf(c, f_pos_x, steve); S.ay = callf(c, f_pos_y, steve);
    const SetupRun old = T;
    T = {};
    if (old.owner == steve) { T.left = old.left; T.right = old.right; T.floor = old.floor; memcpy(T.dead, old.dead, sizeof T.dead); }   // (the same stage)
    T.owner = steve;
    for (int i = 0; i < MAX_ITEMS; i++) T.best[i] = -1;
    T.began = ticks;
    say("setup %d at tick %llu: %s", n, (unsigned long long)ticks, drills[n].name);
    if (!setups[n].cells) { note("%s has no blocks to place", drills[n].name); S.drill = -1; return true; }
    setup_reset(c);
    T.prep = 40;                                     // (the first time also measures the stage, once the blocks are gone)
    return true;
}

static float item_x(const SetupItem &i) { return (i.from_start ? T.sx : S.ax) + i.gx * S.dir * S.grid; }   // the middle of its foot
static float item_y(const SetupItem &i) { return S.ay + (i.gy - 0.5f) * S.grid; }
static int next_cell(const Setup &s) {               // the next block to place, or -1
    for (int i = 0; i < s.items; i++) if (s.item[i].cell && T.done[i] < 0) return i;
    return -1;
}
static int cell_number(const Setup &s, int i) { int n = 0; for (int k = 0; k <= i; k++) n += drawn(s.item[k]); return n; }   // (the things only shown count too: the numbers are the order)
static bool cell_on(Ctx *c, const SetupItem &i) { return i.blast ? T.blast : block_at(c, S.ax + i.x * S.dir * S.grid, S.ay + i.y * S.grid); }

static void swallow_buttons(Ctx *c) {                // (the stick stays: walking about is fine)
    callx(c, f_reset_button, steve); callx(c, f_reset_trigger, steve); callx(c, f_clear_command, steve, 1);
}
static Fn f_article_num = {LB("27ArticleModule__get_num_impl") "i"}, f_ghost_article = {LB("39ArticleModule__get_article_from_no_impl") "ii"},
          f_ghost_article_id = {"_ZN3app8lua_bind34Article__get_battle_object_id_implEPNS_7ArticleE"}, f_ghost_accessor = {"_ZN3app16sv_battle_object15module_accessorEj"};
static void setup_tnt(Ctx *c) {                      // his TNT: article 3, whose status is 2 for the frames in which its pressure plate is struck
    bool here = false;
    for (int k = 0, n = std::min(4, (int)callx(c, f_article_num, steve, 3)); k < n; k++) {
        u64 a = callx(c, f_ghost_article, steve, 3, k);
        u32 id = a ? (u32)callx(c, f_ghost_article_id, a) : ~0u;
        u64 b = id >> 28 == 1 && callx(c, f_active, id) & 1 ? callx(c, f_ghost_accessor, id) : 0;
        if (!b) continue;
        here = true;
        if (T.tnt && (int)callx(c, f_status, b) == 2) T.blast = true;
    }
    T.tnt = here;
}
static void setup_blocks(Ctx *c, const Setup &s) {   // a cell that gets a block does the first open step for that cell
    if (s.items && s.item[s.items - 1].blast) {
        const bool stood = T.tnt;
        setup_tnt(c);
        if (stood && !T.tnt && !T.blast) { finish(false, "The TNT was gone before you set it off"); S.hold = setup_hold(s, false); T.last = 0; return; }
    }
    for (int i = 0; i < s.items; i++) {
        if (!s.item[i].cell) continue;
        bool on = cell_on(c, s.item[i]), fresh = on && !T.was[i];
        T.was[i] = on;
        if (!fresh || S.phase != RUNNING) continue;
        int first = -1, next = next_cell(s);
        for (int k = 0; k < s.items; k++) if (s.item[k].cell && s.item[k].x == s.item[i].x && s.item[k].y == s.item[i].y) {
            T.was[k] = true;
            if (first < 0 && T.done[k] < 0) first = k;
        }
        if (first < 0) continue;                     // (put back after it broke)
        T.done[first] = S.frame;
        say("  block %d at frame %d", cell_number(s, first), S.frame);
        if (first != next) {
            T.wrong = first; T.last = 0;
            finish(false, "Out of order: block %d went down before block %d", cell_number(s, first), cell_number(s, next));
            S.hold = setup_hold(s, false);
            return;
        }
        T.placed++;
        if (next_cell(s) >= 0) continue;
        bool best = !S.best_time || S.frame < S.best_time;
        if (best) { S.best_time = S.frame; memcpy(T.best, T.done, sizeof T.best); }
        T.last = S.frame;
        char t[48] = "";
        if (s.target) snprintf(t, sizeof t, S.frame <= s.target ? ", target beaten" : ", %d over the target", S.frame - s.target);
        finish(true, "Done in %.2f s (%d frames)%s%s", S.frame / 60.f, S.frame, t, best ? " - best" : "");
        S.hold = setup_hold(s, true);
        return;
    }
}
static void setup_log(Ctx *c, int status) {          // (tests: Steve's statuses, and the blocks after one is placed)
    static int last = -1;
    if (status == last) return;
    float x = callf(c, f_pos_x, steve), y = callf(c, f_pos_y, steve);
    say("  Steve status %#x at %.2f, %.2f (phase %d, frame %d, tick %llu)", status, x, y, S.phase, S.frame, (unsigned long long)ticks);
    if (last == 0x201 || last == 0x202 || last == 0x1fc)
        for (int j = -5; j <= 8; j++) for (int i = -8; i <= 8; i++) if (block_at(c, S.ax + i * S.dir * S.grid, S.ay + j * S.grid)) say("    block in cell %d, %d", i, j);
    last = status;
}
// The menu is open: the start goes on being made and held, or whoever waits in the air falls.
static void setup_menu(Ctx *c, u32 now, int status, int situation) {
    const Setup &s = setups[S.drill];
    if (S.phase != READY || T.prep || foe_gone(status) || !T.laid) { setup_frame(c, 0, 0, status, situation); return; }
    bool lost = false;
    if (T.dead[1] > T.dead[0]) {
        keep_alive(c, steve, &lost);
        if (s.foe && foe_there() && !foe_gone((int)callx(c, f_status, foe))) keep_alive(c, foe, &lost);
    }
    if (T.hang && !foe_hangs(status) && ticks - T.since > 60) { setup_reset(c); return; }   // (the ledge does not hold him for ever)
    if (T.air) hold_at(c, steve, T.sx, T.sy);
    setup_foe_wait(c, s);
    T.stale = now;
}
// Where a timing drill starts when Steve is in the air or on the ledge: on the floor, away from its ends.
static bool floor_spot(Ctx *c, float *x, float *y) {
    if (!find_stage(c)) return false;
    float in = std::min(40.f, (T.right - T.left) / 4);
    *x = std::max(T.left + in, std::min(T.right - in, *x)); *y = T.floor;
    int st = (int)callx(c, f_status, steve);
    setup_constants(c);
    if (foe_hangs(st)) callx(c, f_force_status, steve, (u32)KS.fall, 1);
    if (callf(c, f_pos_y, steve) < T.floor) hold_at(c, steve, *x < 0 ? T.left - 12 : T.right + 12, T.floor + 20);
    return true;
}
// Timing drills: nobody is KO'd there either (an up smash that kills left the next try without an opponent).
static bool stage_known(Ctx *c) {                    // measured once a match
    static u64 owner;
    static bool known;
    if (owner != steve) {
        owner = steve; setup_constants(c);
        known = (T.owner == steve && T.dead[1] > T.dead[0]) || find_stage(c);
        T.owner = steve;
    }
    return known;
}
static void timing_alive(Ctx *c, int status) {
    const bool known = stage_known(c);
    static const bool dies = getenv("STEVELAB_KO") != nullptr;
    if (!known || dies || free_play()) return;       // (Free play: nobody is held back, he falls and comes back as ever)
    bool held = false;
    if (drills[S.drill].foe && foe_there() && !foe_gone((int)callx(c, f_status, foe))) keep_alive(c, foe, &held);
    if (!foe_gone(status)) keep_alive(c, steve, &held);
}
#include "move.inc"
static void setup_frame(Ctx *c, u32 now, u32 down, int status, int situation) {
    const Setup &s = setups[S.drill];
    bool lost = false;
    static const int tour = getenv("STEVELAB_TOUR") ? atoi(getenv("STEVELAB_TOUR")) : 0;   // (tests: the next setup after so many frames)
    if (tour && ticks - T.began >= (u64)tour && S.drill + 1 < ndrills) { start_drill(c, S.drill + 1); return; }
    if (verbose > 1) setup_log(c, status);
    static const bool dies = getenv("STEVELAB_KO") != nullptr;   // (tests: the opponent may really be KO'd)
    if (T.dead[1] > T.dead[0]) {
        if (s.foe && !dies && foe_there() && !foe_gone((int)callx(c, f_status, foe))) {
            bool was = T.ko;
            keep_alive(c, foe, &T.ko);
            if (T.ko && !was && s.act == FOE_RECOVER) note("He did not come back. In the Training menu, set the CPU's behavior to CPU");
            if (T.ko && !was) say("  the opponent reached the blast line at frame %d", S.frame);
        }
        if (!dies && !foe_gone(status) && !(free_play() && S.phase == RESULT)) keep_alive(c, steve, &lost);
    }
    if (foe_gone(status)) {                          // (KO'd all the same: the start waits until Steve is back)
        if (S.phase == RUNNING) { finish(false, "KO'd"); S.hold = setup_hold(s, false); T.last = 0; }
        else { if (S.phase == RESULT) setup_reset(c); T.prep = T.laid ? 28 : 40; }
        return;
    }
    const u32 keys = 1u << K.attack | 1u << K.special | 1u << K.jump | 1u << K.guard | 1u << K.catch_;
    if (move_frame(c, s, now, down, status)) return;
    if (T.prep) {                                    // (a button now would be a start that the clock misses)
        swallow_buttons(c); T.stale = now & keys;
        T.prep--;
        if (T.prep == 30 && !setup_layout(c, s)) { S.drill = -1; return; }
        if (T.prep == 27 || T.prep == 26) go_round(c, steve, status, T.sx, T.sy);
        if (T.prep == 25) setup_place(c, s);
        if (T.prep == 1 && !T.air && !T.hang && situation != K.ground && T.again_floor < 3) { T.again_floor++; T.prep = 28; return; }   // (picked on the ledge: he fell from it instead)
        if (T.prep == 0) { T.since = ticks; T.again_floor = 0; }
        if (T.prep == 12) {                          // (again: the first may still carry the speed from before)
            if (!T.air && !T.hang) put(c, steve, T.sx, T.sy, s.anchor == AT_LEDGE && s.in ? -S.dir : S.dir, K.wait);
            if (s.foe && s.act != FOE_HANG) setup_foe_put(c, s);
        }
        if (T.prep < 25 && T.air) hold_at(c, steve, T.sx, T.sy);
        if (T.prep < 25) { foe_shields = s.foe && s.act == FOE_SHIELD; setup_foe_wait(c, s); }
        return;
    }
    if (down >> K.appeal_hi & 1 && now >> K.guard & 1) { setup_reset(c); swallow_buttons(c); taunt_mute = true; return; }   // (Shield + Up taunt: start over)
    const int run = T.run;
    T.run = status == KS.dash || status == KS.run || status == KS.turn_dash ? T.run + 1 : 0;
    if (S.phase == READY) {                          // walking about does not start the clock: a button or leaving the floor does
        static u64 asked;                            // (a quick tap is over before he lets go)
        if (T.hang && ((now & keys) || fabsf(callf(c, f_stick_x, steve)) > 0.5f || fabsf(callf(c, f_stick_y, steve)) > 0.5f)) asked = ticks;
        if (T.hang && !foe_hangs(status)) {          // (it let go by itself: back to the ledge)
            bool let_go = ticks - asked <= 12;
            if (!T.held || !let_go) { if (T.held || ticks - T.since > 60) setup_reset(c); swallow_buttons(c); return; }
        }
        T.held = T.hang;
        bool stick = T.air && (fabsf(callf(c, f_stick_x, steve)) > 0.5f || fabsf(callf(c, f_stick_y, steve)) > 0.5f);
        T.foe_late = !T.foe_away && ticks - T.since < 150 && !foe_set(c, s);   // (a CPU of its own mind does not hold things up for ever)
        if (T.foe_away || T.foe_late || (T.stale & now)) { swallow_buttons(c); T.stale = now & keys; setup_foe_wait(c, s); if (T.air) hold_at(c, steve, T.sx, T.sy); return; }   // (no try without it)
        if (down & keys || stick || (T.hang ? !foe_hangs(status) : !T.air && situation != K.ground)) {
            S.phase = RUNNING; S.frame = run ? run + 1 : 0; T.idle = 0;   // (a dash straight into it counts from its start)
            setup_foe_go(c, s);
        } else {
            if (T.air) hold_at(c, steve, T.sx, T.sy);
            setup_foe_wait(c, s);
        }
        return;
    }
    if (S.phase == RESULT) { if (S.hold > 0) S.hold--; if (!S.hold && (S.reset_mode != RESET_FREE || quick)) setup_reset(c); return; }   // (Free play: he plays on until he asks for the start)
    S.frame++;
    if (foe_held(s) && foe_there()) hold_at(c, foe, T.fx, T.fy);
    setup_blocks(c, s);
    if (S.phase != RUNNING) return;
    T.idle = status == K.wait && !(now & keys) ? T.idle + 1 : 0;
    const char *why = lost ? "Fell off the stage" : S.frame > 1800 ? "Out of time" : T.placed && T.idle > 300 ? "Stopped before the last block" : nullptr;
    if (why) { finish(false, "%s", why); S.hold = setup_hold(s, false); T.last = 0; }
    else if (!T.placed && T.idle > 120) setup_reset(c);   // (nothing was begun: no try)
}

static HookOrig on_orig, off_orig;                   // the shield: the opponent's button, as the scripts ask for it
static bool asks_shield(Ctx *c) { return foe_shields && c->x[0] == foe && S.drill >= 0 && drills[S.drill].setup && setups[S.drill].act == FOE_SHIELD && ((int)c->x[1] == K.guard || (int)c->x[1] == KS.guard_hold); }
static void button_on(Ctx *c, void *) { if (asks_shield(c)) c->x[0] = 1; else on_orig(c); }
static void button_off(Ctx *c, void *) { if (asks_shield(c)) c->x[0] = 0; else off_orig(c); }
static void setup_init() {
    if (!api->install_name(LB("35ControlModule__check_button_on_impl") "i", button_on, nullptr, &on_orig) ||
        !api->install_name(LB("36ControlModule__check_button_off_impl") "i", button_off, nullptr, &off_orig)) say("no shield for opponents: %s", api->error());
}
// Is the real thing there? An anvil, TNT, minecart or table of Steve's within a block of its ghost (shown, not graded).
static bool ghost_there[MAX_ITEMS], ghost_done[MAX_ITEMS];   // now; at some time in this try
static void article_log(Ctx *c);
static void ghost_frame(Ctx *c) {
    if (verbose > 1) article_log(c);
    static int kinds[G_KINDS] = {-2};
    if (kinds[0] == -2) {
        static const char *const names[G_KINDS] = {nullptr, "FIGHTER_PICKEL_GENERATE_ARTICLE_FORGE", nullptr, "FIGHTER_PICKEL_GENERATE_ARTICLE_TABLE", "FIGHTER_PICKEL_GENERATE_ARTICLE_TROLLEY"};
        for (int i = 0; i < G_KINDS; i++) kinds[i] = names[i] ? constant(c, names[i], -1) : i == G_TNT ? 3 : -1;   // (3: seen in a match, its name is not known)
    }
    memset(ghost_there, 0, sizeof ghost_there);
    if (S.drill < 0 || S.drill >= ndrills || !drills[S.drill].setup || T.prep || S.phase == READY) { memset(ghost_done, 0, sizeof ghost_done); return; }
    const Setup &s = setups[S.drill];
    for (int i = 0; i < s.items; i++) {
        const int kind = s.item[i].ghost ? kinds[s.item[i].kind] : -1;
        for (int k = 0, n = kind < 0 ? 0 : std::min(4, (int)callx(c, f_article_num, steve, (u32)kind)); k < n; k++) {
            u64 a = callx(c, f_ghost_article, steve, (u32)kind, k);
            u32 id = a ? (u32)callx(c, f_ghost_article_id, a) : ~0u;
            u64 b = id >> 28 == 1 && callx(c, f_active, id) & 1 ? callx(c, f_ghost_accessor, id) : 0;
            if (!b) continue;
            const float x = callf(c, f_pos_x, b) + (s.item[i].kind == G_TNT ? 7.8f * callf(c, f_lr, b) : 0);   // (a TNT's own point is at its side)
            if (fabsf(x - item_x(s.item[i])) < S.grid * 0.7f && fabsf(callf(c, f_pos_y, b) - item_y(s.item[i])) < S.grid * 0.5f) ghost_there[i] = ghost_done[i] = true;
        }
    }
}
static Fn f_get_float = {LB("26WorkModule__get_float_impl") "i"};
static void article_log(Ctx *c) {                    // (tests: Steve's articles as they come, move and go)
    static float was[24][4][2]; static bool on[24][4];
    for (int kind = 0; kind < 24; kind++) {
        const int n = std::min(4, (int)callx(c, f_article_num, steve, (u32)kind));
        for (int k = 0; k < 4; k++) {
            u64 a = k < n ? callx(c, f_ghost_article, steve, (u32)kind, k) : 0;
            u32 id = a ? (u32)callx(c, f_ghost_article_id, a) : ~0u;
            u64 b = id >> 28 == 1 && callx(c, f_active, id) & 1 ? callx(c, f_ghost_accessor, id) : 0;
            const float x = b ? callf(c, f_pos_x, b) : 0, y = b ? callf(c, f_pos_y, b) : 0;
            const int st = b ? (int)callx(c, f_status, b) : -1;
            static int ws[24][4];
            if (!!b != on[kind][k] || (b && (st != ws[kind][k] || fabsf(x - was[kind][k][0]) > 2 || fabsf(y - was[kind][k][1]) > 2))) {
                say("  article %d/%d %s status %d at %.1f, %.1f (tick %llu)", kind, k, b ? "is" : "gone", st, x, y, (unsigned long long)ticks);
                was[kind][k][0] = x; was[kind][k][1] = y; ws[kind][k] = st;
            }
            on[kind][k] = b != 0;
        }
    }
}
static void setup_foe_quiet(Ctx *c) {                // a CPU does nothing of its own until the clock starts (Training's climbs back up)
    if (S.drill < 0 || S.drill >= ndrills || !drills[S.drill].setup || !(S.phase == READY || foe_held(setups[S.drill])) || !setups[S.drill].foe) return;
    callx(c, f_reset_button, foe); callx(c, f_reset_trigger, foe); callx(c, f_reset_stick, foe); callx(c, f_clear_command, foe, 1);
}
static void setup_foe_log(Ctx *c) {                  // (tests: what the opponent does)
    if (S.drill >= 0 && drills[S.drill].setup && setups[S.drill].act == FOE_LAUNCH && S.phase == RUNNING && (S.frame < 4 || S.frame % 10 == 0) && S.frame < 80)
        say("  launch %d: hitstun left %.1f, speed %.2f %.2f, at %.2f %.2f", S.frame, callf(c, f_get_float, foe, (u32)KS.reaction), callf(c, f_speed_x, foe, (u64)-1), callf(c, f_speed_y, foe, (u64)-1),
            callf(c, f_pos_x, foe), callf(c, f_pos_y, foe));
    static int last = -1;
    int st = (int)callx(c, f_status, foe);
    if (st != last) say("  opponent status %#x at %.2f, %.2f, %.1f%% (phase %d, frame %d)", st, callf(c, f_pos_x, foe), callf(c, f_pos_y, foe), callf(c, f_damage, foe, 0), S.phase, S.frame);
    last = st;
}

// ---- the screen's side -----------------------------------------------------------------------------

static u32 fade(u32 col, float a) { return (col & 0xffffff) | (u32)((col >> 24) * std::max(0.f, std::min(1.f, a))) << 24; }
static void line(float x0, float y0, float x1, float y1, float t, u32 col) {
    float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, r = t / 2 + 1;
    for (int j = std::max(0, (int)(std::min(y0, y1) - r)), jn = std::min(H, (int)(std::max(y0, y1) + r + 1)); j < jn; j++)
        for (int i = std::max(0, (int)(std::min(x0, x1) - r)), in = std::min(W, (int)(std::max(x0, x1) + r + 1)); i < in; i++) {
            float k = l2 > 0 ? std::max(0.f, std::min(1.f, ((i - x0) * dx + (j - y0) * dy) / l2)) : 0, ex = i - x0 - k * dx, ey = j - y0 - k * dy;
            float cover = t / 2 + 0.5f - sqrtf(ex * ex + ey * ey);
            if (cover > 0) blend(i, j, col, (int)(255 * std::min(1.f, cover)));
        }
}
static bool meet(const Box &a, const Box &b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

static void draw_setup(const State &s, const Drill &d, float u) {
    static LARGE_INTEGER t0, t1, hz;
    static double most, sum; static int runs;
    if (verbose > 1) { QueryPerformanceFrequency(&hz); QueryPerformanceCounter(&t0); }
    struct Timed { ~Timed() { if (verbose < 2) return; QueryPerformanceCounter(&t1); double ms = 1000.0 * (t1.QuadPart - t0.QuadPart) / hz.QuadPart; sum += ms; most = std::max(most, ms); if (++runs % 25 == 0) say("setup drawn in %.1f ms on average, %.1f at most", sum / runs, most); } } timed;
    const Setup &p = setups[s.drill];
    const int EACH = 28, REST = 50;                  // the show while waiting: frames per step, and before it starts again
    int next = s.phase == RESULT ? -1 : next_cell(p), prev = -1;
    for (int i = 0; i < p.items; i++) if (p.item[i].cell && T.done[i] >= 0 && i != T.wrong) prev = i;
    bool waiting = s.phase == READY;
    int show = waiting && !T.prep ? (int)((ticks - T.since) % (p.items * EACH + REST)) : -1;
    int lit = show >= 0 ? show / EACH : -1;          // the step the show is at
    float in = show >= 0 ? (show % EACH) / (float)EACH : 0;
    float beat = 0.5f + 0.5f * sinf((float)(ticks % 40) * 6.2832f / 40);
    Box box[MAX_ITEMS] = {}, tag[MAX_ITEMS] = {};
    float px[MAX_ITEMS + 1] = {}, py[MAX_ITEMS + 1] = {};   // where the travelling dot stops for each step (0: Steve)
    const Eye eye = eye_of(s);
    bool seen = eye.on && project(s, T.sx, T.sy + s.grid * 0.6f, &px[0], &py[0]);
    auto foot_x = [&](int i) { return item_x(p.item[i]); };
    auto foot_y = [&](int i) { return item_y(p.item[i]); };
    for (int i = 0; i < p.items && seen; i++) {
        if (!drawn(p.item[i])) continue;
        box[i] = ghost_box(eye, p.item[i].kind, foot_x(i), foot_y(i));
        seen = box[i].w > 0 && see(eye, foot_x(i), foot_y(i) + shapes[p.item[i].kind].number, s.grid / 2, &px[i + 1], &py[i + 1]);
    }
    // The panel: the clock, the best and the target, then the order with each block's time.
    float w = 900 * u, x = (W - w) / 2, y = 20 * u;
    float cx = x + 16 * u, cy = y + 88 * u, room = x + w - 16 * u;
    float wide[MAX_ITEMS];
    int rows = 1;
    for (int i = 0; i < p.items; i++) {
        char t[64];
        if (drawn(p.item[i])) snprintf(t, sizeof t, "%d %s", cell_number(p, i), p.item[i].text); else snprintf(t, sizeof t, "%s", p.item[i].text);
        wide[i] = std::max(p.item[i].cell ? 74 * u : 0.f, text(-9999, 0, 16 * u, INK, t) + 18 * u);
        if (cx + wide[i] > room && cx > x + 20 * u) { rows++; cx = x + 16 * u; }
        cx += wide[i] + 8 * u;
    }
    const float high = (88 + 50 * rows + 30) * u;
    const float under = y + high + 8 * u;            // (captions stay below it)
    float gx0 = 1e9f, gx1 = -1e9f;                   // the ghosts which reach up to the panel
    for (int i = 0; i < p.items && seen; i++) if (drawn(p.item[i]) && box[i].y < under) { gx0 = std::min(gx0, box[i].x); gx1 = std::max(gx1, box[i].x + box[i].w); }
    bar_place(s, u, high, w, w, gx0, gx1, &x, &w);
    room = x + w - 16 * u;
    if (seen && T.prep < 20) {
        // A move's caption goes beside the blocks it comes between, where it covers none.
        for (int i = 0; i < p.items; i++) {
            if (drawn(p.item[i])) continue;
            int a = i, b = i;
            while (a >= 0 && !drawn(p.item[a])) a--;
            while (b < p.items && !drawn(p.item[b])) b++;
            float ax = a >= 0 ? px[a + 1] : px[0], ay = a >= 0 ? py[a + 1] : py[0], bx = b < p.items ? px[b + 1] : ax, by = b < p.items ? py[b + 1] : ay;
            px[i + 1] = (ax + bx) / 2; py[i + 1] = (ay + by) / 2;
            float w = text(-9999, 0, 19 * u, INK, p.item[i].text) + 20 * u, h = 30 * u, cell = b < p.items ? box[b].w : a >= 0 ? box[a].w : 60 * u, gap = cell * 0.6f + 12 * u;
            if (a < 0) {                             // (before the first block: over Steve)
                px[i + 1] = px[0]; py[i + 1] = py[0] - cell * 2.4f + (i + 1) * (h + 6 * u) - (b < p.items ? b : p.items) * (h + 6 * u);
                tag[i] = {std::max(8 * u, std::min(W - w - 8 * u, px[0] - w / 2)), std::max(under + i * (h + 6 * u), py[i + 1]), w, h};
                py[i + 1] = tag[i].y + h;
                continue;
            }
            if (i && tag[i - 1].w > 0) {             // (the next move of the same gap: right under the one before)
                tag[i] = {tag[i - 1].x > px[i] ? tag[i - 1].x : tag[i - 1].x + tag[i - 1].w - w, tag[i - 1].y + h + 6 * u, w, h};
                bool free = tag[i].y + h < H - 180 * u && tag[i].x > 8 * u && tag[i].x + w < W - 8 * u;
                for (int j = 0; j < p.items && free; j++) free = !(drawn(p.item[j]) && meet(tag[i], box[j]));
                if (free) continue;
            }
            float side = px[i + 1] < W / 2 ? -1.f : 1.f;
            for (int n = 0; n < 53; n++) {
                const int k = n % 26;                // (the second time round a caption may cover a block, but no other caption)
                float way = k & 1 ? -side : side, up = (float)((k / 2 + 1) / 2) * (k / 2 & 1 ? 1 : -1) * (h + 6 * u);
                float mid = std::max(fabsf(ax - bx) / 2, 0.f) + gap;
                Box t = {way > 0 ? px[i + 1] + mid : px[i + 1] - mid - w, py[i + 1] - h / 2 + up, w, h};
                bool free = t.x > 8 * u && t.x + t.w < W - 8 * u && t.y > under && t.y + t.h < H - 180 * u;
                for (int j = 0; j < p.items && free; j++) free = !(n < 26 && drawn(p.item[j]) && meet(t, box[j])) && !(j < i && tag[j].w > 0 && meet(t, tag[j]));
                if (n == 52) t.y = std::max(t.y, under);
                if (free || n == 52) { tag[i] = t; break; }
            }
        }
        // the way from thing to thing
        auto is_now = [&](int i) { return p.item[i].cell ? i == next : next >= 0 ? i < next && i > prev : i > prev && s.phase == RESULT && s.good; };
        int from = -1;
        for (int i = 0; i < p.items; i++) {
            if (!drawn(p.item[i])) continue;
            bool now = is_now(i);
            if (waiting || (now && s.phase == RUNNING)) line(px[from + 1], py[from + 1], px[i + 1], py[i + 1], 2 * u, RGBA(250, 196, 72, now ? 170 : 80));
            from = i;
        }
        for (int i = p.items - 1; i >= 0; i--) {     // the things (the first ones on top)
            const SetupItem &it = p.item[i];
            if (!drawn(it)) continue;
            bool again = false;                      // (the same cell once more, later: one number at a time)
            for (int k = 0; k < i; k++) again |= it.cell && p.item[k].cell && p.item[k].x == it.x && p.item[k].y == it.y && T.done[k] < 0;
            for (int k = i + 1; k < p.items; k++) again |= it.cell && p.item[k].cell && p.item[k].x == it.x && p.item[k].y == it.y && T.done[k] >= 0;
            if (again) continue;
            GhostMark m = {};
            m.number = cell_number(p, i);
            m.x = px[i + 1]; m.y = py[i + 1];
            m.state = it.cell ? T.done[i] < 0 ? i == next ? MARK_NEXT : MARK_WAITING : i == T.wrong ? MARK_WRONG : T.was[i] ? MARK_DONE : MARK_GONE
                              : ghost_there[i] ? MARK_DONE : ghost_done[i] ? MARK_GONE : is_now(i) ? MARK_NEXT : MARK_WAITING;
            m.beat = beat;
            m.steve = holds_steve(s, foot_x(i), foot_y(i));
            if (m.state <= MARK_NEXT) m.fill = lit > i ? 1 : lit == i ? std::max(0.f, std::min(1.f, (in - 0.45f) / 0.4f)) : 0;
            for (int k = 0; k < p.items; k++) {      // (a side that lies against another block is not seen)
                if (!it.cell || !p.item[k].cell) continue;
                int dx = (p.item[k].x - it.x) * (s.dir < 0 ? -1 : 1), dy = p.item[k].y - it.y;
                m.hide |= !dx && dy == 1 ? HIDE_TOP : !dy && dx == -1 ? HIDE_LEFT : !dy && dx == 1 ? HIDE_RIGHT : 0;
            }
            draw_marked(eye, it.kind, foot_x(i), foot_y(i), box[i], m, u);
        }
        for (int i = 0; i < p.items; i++) {          // the moves: all while waiting, then those before the next block (or after the last)
            if (drawn(p.item[i])) continue;
            bool now = next >= 0 ? i < next && i > prev : i > prev && s.phase == RESULT && s.good, on = waiting ? lit == i : now;
            if (!waiting && !now) continue;
            const Box &t = tag[i];
            float ex = t.x > px[i + 1] ? t.x : t.x + t.w;
            if (py[i + 1] < t.y || py[i + 1] > t.y + t.h - 1 || ex != px[i + 1]) {   // a short lead towards its place in the order
                float lead = (ex < px[i + 1] ? 1 : -1) * 14 * u;
                if (t.x > px[i + 1] || t.x + t.w < px[i + 1]) line(ex + lead, t.y + t.h / 2, ex, t.y + t.h / 2, 2 * u, fade(GOLD, on ? 0.9f : 0.35f));
            }
            rect(t.x, t.y, t.w, t.h, on ? RGBA(92, 66, 12, 235) : RGBA(14, 16, 14, 170));
            frame_rect(t.x, t.y, t.w, t.h, std::max(1.f, 1.5f * u), fade(GOLD, on ? 1 : 0.4f));
            text(t.x + t.w / 2, t.y + 2 * u, 19 * u, on ? INK : DIM, p.item[i].text, 1);
        }
        if (lit >= 0 && lit < p.items) {             // the dot: on its way for the first half of a step
            float k = std::min(1.f, in / 0.45f);
            k = k * k * (3 - 2 * k);
            float x = px[lit] + (px[lit + 1] - px[lit]) * k, y = py[lit] + (py[lit + 1] - py[lit]) * k;
            if (k == 1 && drawn(p.item[lit])) {      // (there: the number itself lights up)
                GhostMark m = {};
                m.number = cell_number(p, lit); m.x = x; m.y = y;
                ghost_number(box[lit], m, u, GOLD, RGBA(20, 22, 18, 255));
            } else { line(x, y, x, y, 18 * u, RGBA(0, 0, 0, 150)); line(x, y, x, y, 13 * u, GOLD); }
        }
    }
    rect(x, y, w, high, PANEL);
    draw_header(s, d, x, y, w, u);
    char t[120];
    int time = s.phase == READY ? 0 : s.frame;
    snprintf(t, sizeof t, "%.2f s", time / 60.f);
    text(x + 16 * u, y + 38 * u, 36 * u, s.phase == RESULT ? s.good ? GOOD : BAD : INK, t);
    snprintf(t, sizeof t, "%d frames", time);
    text(x + 150 * u, y + 53 * u, 18 * u, DIM, t);
    float rx = x + w - 16 * u;
    if (p.target) { snprintf(t, sizeof t, "target %.2f s (%d)", p.target / 60.f, p.target); rx -= text(rx, y + 53 * u, 18 * u, time > p.target ? BAD : GOLD, t, 2) + 24 * u; }
    if (s.best_time) { snprintf(t, sizeof t, "best %.2f s (%d)", s.best_time / 60.f, s.best_time); rx -= text(rx, y + 53 * u, 18 * u, INK, t, 2) + 24 * u; }
    if (waiting && T.last) { snprintf(t, sizeof t, "last %.2f s (%d)", T.last / 60.f, T.last); text(rx, y + 53 * u, 18 * u, DIM, t, 2); }
    cx = x + 16 * u; cy = y + 88 * u;
    int before = 0, best_before = 0;
    for (int i = 0; i < p.items; i++) {
        if (cx + wide[i] > room && cx > x + 20 * u) { cx = x + 16 * u; cy += 50 * u; }
        const SetupItem &it = p.item[i];
        bool now = it.cell ? i == next : next >= 0 ? i < next && i > prev : i > prev && s.phase == RESULT && s.good, done = it.cell ? T.done[i] >= 0 : it.ghost ? ghost_done[i] : i < prev;
        u32 base = drawn(it) ? (done ? (i == T.wrong ? RGBA(238, 88, 78, 150) : RGBA(120, 214, 96, 110)) : now ? RGBA(190, 225, 255, 110) : CELL) : RGBA(92, 66, 12, now ? 235 : 120);
        rect(cx, cy, wide[i], 24 * u, base);
        if (now || lit == i) frame_rect(cx, cy, wide[i], 24 * u, std::max(1.f, 2 * u), lit == i ? GOLD : INK);
        if (drawn(it)) snprintf(t, sizeof t, "%d %s", cell_number(p, i), it.text); else snprintf(t, sizeof t, "%s", it.text);
        text(cx + 9 * u, cy + 1 * u, 16 * u, done || now || lit == i ? INK : DIM, t);
        if (it.cell && i != T.wrong) {               // this block's own time since the one before, against the best try's
            int split = T.done[i] >= 0 ? T.done[i] - before : -1, best = T.against[i] >= 0 ? T.against[i] - best_before : -1;
            if (split >= 0) {
                snprintf(t, sizeof t, "%.2f", split / 60.f);
                float tw = text(cx + 2 * u, cy + 25 * u, 15 * u, INK, t);
                if (best >= 0) { snprintf(t, sizeof t, "%+d", split - best); if (split != best) text(cx + tw + 8 * u, cy + 25 * u, 15 * u, split < best ? GOOD : BAD, t); }
                before = T.done[i];
            } else if (best >= 0) { snprintf(t, sizeof t, "%.2f", best / 60.f); text(cx + 2 * u, cy + 25 * u, 15 * u, DIM, t); }
            if (best >= 0) best_before = T.against[i];
        }
        cx += wide[i] + 8 * u;
    }
    float ly = y + high - 29 * u;
    if (s.phase == RUNNING && p.act == FOE_RECOVER && s.frame < foe_release(p)) {
        snprintf(t, sizeof t, "The opponent starts his way back in %.1f s", (foe_release(p) - s.frame) / 60.f);
        text(x + 16 * u, ly, 16 * u, GOLD, t);
    }
    else if (s.phase == RESULT) text(x + 16 * u, ly - 3 * u, 20 * u, s.good ? GOOD : BAD, s.verdict);
    else text(x + 16 * u, ly, 16 * u, T.foe_away || T.foe_late ? GOLD : DIM, T.foe_away || T.foe_late ? "Wait: the opponent is getting into place" : waiting && T.air && (ticks - T.since) / 150 % 2 ? "Held in the air: the stick or any button lets go and starts the clock." : waiting ? d.hint[0] ? d.hint : "Follow the numbers. The clock starts with your first button." : "Shield + Up taunt: start over");
    text(x + w - 16 * u, ly, 16 * u, s.phase == RESULT && !s.hold ? GOLD : DIM, s.phase == RESULT && !s.hold ? "Shield + Up taunt: start over" : move_hint(s), 2);
}
