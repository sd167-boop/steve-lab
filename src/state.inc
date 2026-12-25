// Putting the scene back, save states, and what a hit does. Included by steve_lab.cpp after begin_try().
//
// reset_scene(c, keep)    back to the start of a drill: its home, or the save state once one was made or loaded in it.
// state_frame(c, ...)     Shield + Side taunt saves both fighters' places and percents, Shield + Up taunt goes back to them.
// watch_hits(c, status)   once a frame: the opponent's percent and hitstun, and whether a hit has Steve frozen.
// combo_frame(d)          the result of a drill with an opponent: his hitstun decides, the timing only when nothing hit.

static bool ray(Ctx *c, float x, float y, float dx, float dy, float *hx, float *hy);   // setups.inc
static float floor_end(Ctx *c, float x, float y, int way, float *end_y);
static bool go_round(Ctx *c, u64 boma, int st, float tx, float ty);
static void hold_at(Ctx *c, u64 boma, float x, float y);
static void put(Ctx *c, u64 boma, float x, float y, float lr, int status);
static bool foe_there();
static bool foe_gone(int st);
static bool stage_known(Ctx *c);
static int fall_status();
static float stun_left(Ctx *c, u64 boma);

static bool free_play() { return S.reset_mode == RESET_FREE && !quick; }

// ---- where everybody goes --------------------------------------------------------------------------

struct Spot { float x, y, lr; bool air; };
static struct { bool valid, has_foe; Spot me, foe; float my_percent, foe_percent; u32 block[24]; int blocks; } SV;   // the save state
static int state_wait;                               // frames until a loaded state is let go (outside the drills that reset)
static bool scene_again;                             // somebody is still on the way round a platform
static int scene_tries;

static void state_forget() { SV.valid = false; state_wait = 0; }
static bool state_keeps(u32 id) {                    // a block that stood when the state was saved
    if (!S.state_on && !state_wait) return false;
    for (int i = 0; i < SV.blocks; i++) if (SV.block[i] == id) return true;
    return false;
}
static float state_percent(bool foe_s) { return foe_s ? SV.foe_percent : SV.my_percent; }

// Set straight down from above a platform a fighter lands on it, and the reset that should have mended it did the same again:
// he goes out past the side of the stage, down, and in underneath (go_round, a step each frame).
static void spot_put(Ctx *c, u64 boma, const Spot &s) {
    const int st = (int)callx(c, f_status, boma);
    if (foe_gone(st)) return;
    if (!s.air && stage_known(c) && go_round(c, boma, st, s.x, s.y)) { scene_again = true; return; }
    if (s.air) { put(c, boma, s.x, s.y, s.lr, fall_status()); return; }
    put(c, boma, s.x, s.y, s.lr, K.wait);            // (from one floor to another he falls the last unit: scene_settle and foe_walk look whether he arrived)
}
static bool scene_foe(Spot *s) {                     // the opponent's place, if he has one
    if (S.state_on || S.drill < 0 || drills[S.drill].blocks) { *s = SV.foe; return SV.valid && SV.has_foe && foe_there(); }
    const Drill &d = drills[S.drill];
    *s = {home_x + d.foe_x * home_lr, home_y, -home_lr, false};
    return d.foe && foe_there();
}
static Spot scene_me() { return S.state_on || S.drill < 0 || drills[S.drill].blocks ? SV.me : Spot{home_x, home_y, home_lr, false}; }
static void place_foe(Ctx *c) {
    Spot s;
    if (!scene_foe(&s)) return;
    spot_put(c, foe, s);
    if (S.drill >= 0) kit_foe_percent(c); else kit_set_percent(c, foe, SV.foe_percent);
}
static void reset_scene(Ctx *c, bool keep = false) {   // keep: the last try stays on the bar until the next one starts
    if (verbose && foe) say("the opponent is at %.1f%%", callf(c, f_damage, foe, 0));
    if (S.state_on) { home_x = SV.me.x; home_y = SV.me.y; home_lr = S.dir = SV.me.lr; }
    int gone = clear_blocks(c, home_x, home_y);
    scene_again = false; scene_tries = 0;
    spot_put(c, steve, scene_me());
    place_foe(c);
    kit_reset(c);
    if (verbose) say("scene reset, %d blocks removed", gone);
    if (keep) { S.phase = READY; S.kept = true; } else begin_try();
    settle = 12; stood = replaced = 0;
}
static bool off_spot(Ctx *c, u64 boma, const Spot &s) {
    if (s.air) return fabsf(callf(c, f_pos_x, boma) - s.x) > 4 || fabsf(callf(c, f_pos_y, boma) - s.y) > 4;
    return ((int)callx(c, f_situation, boma) != K.ground || fabsf(callf(c, f_pos_y, boma) - s.y) > 2);
}
static bool scene_waits(Ctx *c) {                   // somebody was KO'd: his place is kept until he is back
    static u64 since, last;
    Spot f;
    if (!foe_gone((int)callx(c, f_status, steve)) && !(scene_foe(&f) && foe_gone((int)callx(c, f_status, foe)))) return false;
    if (ticks > last + 1) since = ticks;
    last = ticks;
    if (ticks - since > 600) return false;
    scene_again = true; scene_tries = 0;
    return true;
}
static int foe_steps;                                // the opponent alone on his way to another place, while Steve walks about
static void foe_walk(Ctx *c) {
    Spot f;
    if (!foe_steps || settle || S.phase != READY || !scene_foe(&f)) { foe_steps = 0; return; }
    if (--foe_steps % 6 && !scene_again) return;     // (a fall of a unit takes some frames)
    scene_again = false;
    if (off_spot(c, foe, f)) place_foe(c); else foe_steps = 0;
}
static void scene_hold(Ctx *c) {                     // those who wait in the air
    Spot f;
    const Spot me = scene_me();
    if (me.air) hold_at(c, steve, me.x, me.y);
    if (scene_foe(&f) && f.air) hold_at(c, foe, f.x, f.y);
}
static void scene_settle(Ctx *c, const Drill &d, int status, int situation) {
    Spot f;
    const Spot me = scene_me();
    if (scene_waits(c)) { settle = 12; return; }
    if (scene_again && scene_tries++ < 40) {         // (the next step of the way round; then the wait starts afresh)
        scene_again = false;
        if (off_spot(c, steve, me)) spot_put(c, steve, me);
        place_foe(c);
        settle = 12;
        return;
    }
    scene_hold(c);
    if (--settle == 6) {                             // (again once the first has taken hold: Steve too, or the opponent has pushed him off his spot)
        if ((d.foe || S.state_on) && !me.air && status == K.wait && situation == K.ground) place(c, steve, me.x, me.y, me.lr);
        place_foe(c);
    }
    if (settle || d.blocks) return;
    // A reset in the middle of a move can leave a last block, or somebody in the air or on another floor: once more.
    clear_blocks(c, home_x, home_y);
    const bool mine = off_spot(c, steve, me), his = scene_foe(&f) && off_spot(c, foe, f);
    if ((!mine && !his) || replaced++ >= 3) return;
    if (verbose) say("once more: Steve %s, the opponent %s", mine ? "is not there" : "is", his ? "is not" : "is");
    scene_tries = 0;
    if (mine) spot_put(c, steve, me);
    if (his) place_foe(c);
    settle = 10;
}
// On a platform the opponent's place can be past its end: he fell to the floor below, and so did every reset after. Both move in.
static void fit_home(Ctx *c, const Drill &d) {
    float hx, hy, ey;
    if (!d.foe || !ray(c, home_x, home_y + 2, 0, -4, &hx, &hy)) return;
    const float l = floor_end(c, home_x, home_y, -1, &ey) + 2, r = floor_end(c, home_x, home_y, 1, &ey) - 2, x = home_x + d.foe_x * home_lr;
    const float over = x > r ? x - r : x < l ? x - l : 0;
    if (!over) return;
    say("no floor for the opponent at %.2f: Steve starts at %.2f, not %.2f", x, std::max(l, std::min(r, home_x - over)), home_x);
    home_x = std::max(l, std::min(r, home_x - over));
}

// ---- save states -----------------------------------------------------------------------------------

static Spot spot_of(Ctx *c, u64 boma) {
    return {callf(c, f_pos_x, boma), callf(c, f_pos_y, boma), callf(c, f_lr, boma) < 0 ? -1.f : 1.f, (int)callx(c, f_situation, boma) != K.ground};
}
static void state_save(Ctx *c) {
    stage_known(c);
    SV.me = spot_of(c, steve); SV.my_percent = callf(c, f_damage, steve, 0);
    SV.has_foe = foe_there() && !foe_gone((int)callx(c, f_status, foe));
    if (SV.has_foe) { SV.foe = spot_of(c, foe); SV.foe_percent = callf(c, f_damage, foe, 0); }
    SV.blocks = 0;
    for (int i = -16; i <= 16; i++) for (int j = -6; j <= 14; j++)
        if (u32 id = block_id(c, SV.me.x + i * S.grid, SV.me.y + (j + 0.5f) * S.grid)) if (SV.blocks < 24) SV.block[SV.blocks++] = id;
    SV.valid = true;
    S.state_on = S.drill >= 0 && !drills[S.drill].blocks;
    note("State saved. Shield + Up taunt: back to it");
    if (verbose) say("saved: Steve %.2f, %.2f%s %.1f%%, opponent %.2f, %.2f%s %.1f%%", SV.me.x, SV.me.y, SV.me.air ? " in the air" : "", SV.my_percent, SV.foe.x, SV.foe.y, SV.foe.air ? " in the air" : "", SV.foe_percent);
}
static void state_load(Ctx *c) {
    if (!SV.valid) {
        if (S.drill >= 0 && !drills[S.drill].blocks) { reset_scene(c); note("No save state yet: back to the drill's start"); }
        else note("No save state yet: Shield + Side taunt makes one");
        return;
    }
    if (S.drill >= 0 && !drills[S.drill].blocks) { S.state_on = true; reset_scene(c); S.locked = 0; return; }
    state_wait = 14;                                 // (without a drill: the same, with nothing to start afterwards)
    scene_again = false; scene_tries = 0;
    clear_blocks(c, SV.me.x, SV.me.y);
    spot_put(c, steve, SV.me);
    place_foe(c);
}
static bool state_frame(Ctx *c, u32 now, u32 down, int status, int situation) {   // true: the buttons of this frame are used up
    static bool mute;                                // (until the D-pad and the shield are let go: no taunt and no roll out of it)
    const u32 side = 1u << K.appeal_l | 1u << K.appeal_r, up = 1u << K.appeal_hi;
    if (S.drill >= 0 && S.drill < ndrills && drills[S.drill].setup) { mute = false; state_wait = 0; return false; }   // (a setup has its own start: setups.inc, move.inc)
    if (now >> K.guard & 1 && !mute && !state_wait) {
        if (down & side) { state_save(c); mute = true; }
        else if (down & up) { state_load(c); mute = true; }
    }
    if (state_wait) {
        if (scene_waits(c)) state_wait = 14;
        else if (scene_again && scene_tries++ < 40) {
            scene_again = false;
            if (off_spot(c, steve, SV.me)) spot_put(c, steve, SV.me);
            place_foe(c);
            state_wait = 14;
        } else {
            scene_hold(c);
            if (--state_wait == 7) { if (!SV.me.air) spot_put(c, steve, SV.me); place_foe(c); }
            if (!state_wait) { kit_set_percent(c, steve, SV.my_percent); if (SV.has_foe && foe_there()) kit_set_percent(c, foe, SV.foe_percent); if (verbose) say("state loaded: Steve at %.2f, %.2f", callf(c, f_pos_x, steve), callf(c, f_pos_y, steve)); }
        }
    }
    if (mute && !(now & (side | up)) && !(now >> K.guard & 1)) mute = false;
    if (!mute && !state_wait) return false;
    callx(c, f_reset_button, steve); callx(c, f_reset_trigger, steve); callx(c, f_clear_command, steve, 1);
    return true;
}

// ---- hits ------------------------------------------------------------------------------------------

static Fn f_motion_frame = {LB("24MotionModule__frame_impl")}, f_param_float = {LB("32WorkModule__get_param_float_impl") "mm"};
static struct { float percent, stun, motion; int status, since; } HIT;   // of the last frame; since: frames after the last hit
static struct { int hits, opener, free, gap, ender; float left; } CB;    // this try: hits; Steve's status at the first; frames he has been free; the longest he was; the frame of the last move's hit; the hitstun he had left

static int foe_weight(Ctx *c) {
    if (!foe_there() || !find(f_param_float)) return 0;
    u32 crc = ~0u;                                   // (the game names a parameter by its CRC32 and its length)
    for (const char *p = "weight"; *p; p++) { crc ^= (uint8_t)*p; for (int i = 0; i < 8; i++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0); }
    Keep k(c);
    c->x[0] = foe; c->x[1] = (u64)6 << 32 | (u32)~crc; c->x[2] = 0;
    api->call(c, f_param_float.at);
    const float w = low_float(c, 0);
    return w > 20 && w < 300 ? (int)lroundf(w) : 0;
}
static bool holds_him(int status) { return status >= 0x37 && status <= 0x40; }   // (Steve's grab to his throw: no hitstun yet, but no escape either)
static bool watch_hits(Ctx *c, int status) {
    const float motion = callf(c, f_motion_frame, steve);
    bool stopped = callx(c, f_is_stop, steve) & 1;
    if (HIT.since < 1000) HIT.since++;
    if (foe_there()) {
        const float p = callf(c, f_damage, foe, 0), stun = stun_left(c, foe);
        if (S.phase == RUNNING && p > HIT.percent + 0.01f) {
            const int last = S.drill >= 0 ? drills[S.drill].steps - 1 : -1;
            HIT.since = 0;
            if (!CB.hits++) CB.opener = status;
            else if (last > 0 && S.hit[last] >= 0 && CB.ender < 0 && status != CB.opener) { CB.ender = S.frame; CB.left = HIT.stun; }
        }
        if (CB.hits && CB.ender < 0) {
            CB.free = stun > 0 || holds_him(status) ? 0 : CB.free + 1;
            CB.gap = std::max(CB.gap, CB.free);
        }
        HIT.percent = p; HIT.stun = stun;
    }
    // A hit all but stops his own animation for some frames, and the game's stop flag does not tell for most moves.
    if (HIT.since > 0 && HIT.since < 16 && status == HIT.status && motion >= HIT.motion && motion - HIT.motion < 0.25f) stopped = true;
    HIT.status = status; HIT.motion = motion;
    return stopped;
}
static void combo_begin(Ctx *c) { CB = {}; CB.ender = -1; HIT.since = 1000; if (foe_there()) HIT.percent = callf(c, f_damage, foe, 0); }

static void finish(bool good, const char *f, ...);
static int window_from(const Drill &d, int i);
static void combo_frame(const Drill &d) {
    int done = 0, late = -1, wrong = -1, off = 0;
    for (int i = 0; i < d.steps; i++) {
        S.target[i] = window_from(d, i);
        if (S.hit[i] >= 0) {
            done++;
            const int at = S.hit[i] - S.target[i], by = S.target[i] < 0 ? 0 : at < d.step[i].lo ? at - d.step[i].lo : at > d.step[i].hi ? at - d.step[i].hi : 0;
            if (by && wrong < 0) { wrong = i; off = by; }
        } else if (S.target[i] >= 0 && S.frame > S.target[i] + d.step[i].hi + 20 && late < 0) late = i;
    }
    if (CB.ender >= 0) {                             // the last move hit him: was he still in hitstun, and all the time before?
        if (CB.gap) finish(false, "Not a true combo: he was free for %d frame%s before the last hit", CB.gap, CB.gap == 1 ? "" : "s");
        else if (wrong >= 0) finish(true, "TRUE COMBO, %.0f frames to spare (%s %d %s)", CB.left, d.step[wrong].label, abs(off), off < 0 ? "early" : "late");
        else finish(true, "TRUE COMBO, %.0f frames to spare", CB.left);
        return;
    }
    if (late >= 0) { finish(false, "%s never came", d.step[late].label); return; }
    if (S.frame > 300) { finish(false, "Out of time"); return; }
    if (done < d.steps || S.frame < S.hit[d.steps - 1] + 32) return;   // (the last move still may hit)
    for (int i = 0; i < d.steps; i++) if (S.hop[i] < 0) { finish(false, d.step[i].hop == HOP_FULL ? "That was a short hop: hold jump for a full hop" : "That was a full hop: tap jump for a short hop"); return; }
    if (wrong >= 0) finish(false, "%s was %d frame%s %s", d.step[wrong].label, abs(off), abs(off) == 1 ? "" : "s", off < 0 ? "early" : "late");
    else if (CB.hits) finish(false, "On time, but %s missed him (weight %d)", d.step[d.steps - 1].label, S.foe_weight);
    else finish(true, "TRUE by its timing (nobody was hit)");
}
