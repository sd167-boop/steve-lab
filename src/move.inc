// Moving a setup along the stage with the D-pad. Included by setups.inc before setup_frame().
//
// The whole setup shifts by whole block cells, so that the columns and the timing stay the same. setup_layout() lays it
// out at shift 0 and calls move_layout(); from then on T and S.ax hold the shifted places, and every reset uses those.

static struct {
    bool can;                                        // this setup may be moved
    int shift;                                       // cells from where the file puts it, + is right on the screen
    int lo, hi;                                      // how far it may go
    float gx, off, rel;                              // at shift 0: the middle of cell 0,0; Steve from it and the opponent from Steve, + the way he faces
    float left, right;                               // the level floor around the start
    int c0, c1;                                      // the columns that need floor, + the way he faces: the blocks', and one behind
    int way, wait; u64 seen;                         // the direction held, the frames until it repeats, the tick it was last held
    bool told; u64 told_at; int told_way;            // the limit was reported for this press; when
} M;

static bool move_fits(const Setup &s, int shift, float dir, float *foe_x) {
    const float g = S.grid, mid = M.gx + shift * g, sx = mid + M.off * dir;
    const float a = mid + (M.c0 - 0.5f) * g * dir, b = mid + (M.c1 + 0.5f) * g * dir;
    if (std::min(a, b) < M.left - 0.5f || std::max(a, b) > M.right + 0.5f || sx < M.left + 3 || sx > M.right - 3) return false;
    *foe_x = sx + M.rel * dir;
    if (!s.foe) return true;
    const float in = 4;
    if (*foe_x >= M.left + in && *foe_x <= M.right - in) return true;
    // One who only stands there, four blocks away or more, may come up to three blocks near: he is still out of the way.
    if (s.act != FOE_STAND || fabsf(M.rel) < 4 * g) return false;
    *foe_x = std::max(M.left + in, std::min(M.right - in, *foe_x));
    const float gap = (*foe_x - sx) * dir * (M.rel < 0 ? -1 : 1);
    return gap >= 3 * g && (M.rel < 0 || (*foe_x - mid) * dir >= (M.c1 + 2) * g);
}
static bool move_range(const Setup &s, float dir, int near_to, int *at, int *lo, int *hi) {   // the free places around the one nearest to near_to
    float x;
    for (int d = 0; d < 60; d++)
        for (int k = 0; k < 2; k++) {
            int n = near_to + (k ? -d : d);
            if (!move_fits(s, n, dir, &x)) continue;
            *at = *lo = *hi = n;
            while (move_fits(s, *lo - 1, dir, &x)) --*lo;
            while (move_fits(s, *hi + 1, dir, &x)) ++*hi;
            return true;
        }
    return false;
}
static void move_layout(Ctx *c, const Setup &s) {    // (the end of setup_layout: the setup stands at shift 0)
    M = {};
    if (s.move == 2 || (!s.move && s.anchor != AT_CENTER) || T.hang) return;
    M.gx = T.gx; M.off = (T.sx - T.gx) * S.dir; M.rel = (T.fx - T.sx) * S.dir;
    for (int i = 0; i < s.items; i++) if (s.item[i].cell) { M.c0 = std::min(M.c0, s.item[i].x); M.c1 = std::max(M.c1, s.item[i].x); }
    M.c0--;
    float *const end[2] = {&M.left, &M.right};
    for (int k = 0; k < 2; k++) {
        float x = T.sx, step = k ? 1.f : -1.f, hx, hy;
        while (fabsf(x - T.sx) < 400 && x > T.dead[0] + 30 && x < T.dead[1] - 30 && ray(c, x + step, T.floor + 2, 0, -5, &hx, &hy) && fabsf(hy - T.floor) < 0.5f) x += step;
        *end[k] = x;
    }
    int at;
    M.can = move_range(s, S.dir, 0, &at, &M.lo, &M.hi);
    if (!M.can) { say("this setup has no room to move here (level floor from %.1f to %.1f)", M.left, M.right); return; }
    M.lo = std::min(M.lo, 0); M.hi = std::max(M.hi, 0);   // (the place in the file is always allowed)
    say("can move from %+d to %+d cells (level floor from %.1f to %.1f)", M.lo, M.hi, M.left, M.right);
}
// Everybody goes to the new place now. After a try the reset runs its course from there; else a moment to stand still is enough.
static void move_put(Ctx *c, const Setup &s, int status) {
    if (S.phase == RESULT) setup_reset(c);           // (first: it clears the blocks around the old place)
    T.gx = S.ax = M.gx + M.shift * S.grid;
    T.sx = T.gx + M.off * S.dir;
    float x = T.fx;
    if (!M.shift || !move_fits(s, M.shift, S.dir, &x)) x = T.sx + M.rel * S.dir;
    T.fx = x;
    if (go_round(c, steve, status, T.sx, T.sy)) T.prep = 28;
    else { setup_place(c, s); T.prep = std::max(T.prep, 13); }
    swallow_buttons(c);
    say("setup moved to %+d, facing %+.0f: Steve at %.2f, opponent at %.2f, cell 0,0 at %.2f", M.shift, S.dir, T.sx, T.fx, T.gx);
}
static bool taunt_mute;                              // a taunt button that did something here is still held: the taunt would come out late
static bool move_frame(Ctx *c, const Setup &s, u32 now, u32 down, int status) {   // true: this frame is taken
    const u32 keys = 1u << K.attack | 1u << K.special | 1u << K.jump | 1u << K.guard | 1u << K.catch_;
    if (taunt_mute) {
        if ((now & keys) || S.phase == RUNNING || !(now & (1u << K.appeal_hi | 1u << K.appeal_lw | 1u << K.appeal_l | 1u << K.appeal_r))) taunt_mute = false;
        else swallow_buttons(c);
    }
    if (!M.can || !T.laid || S.phase == RUNNING) { M.way = 0; return false; }
    const u32 left = 1u << K.appeal_l, right = 1u << K.appeal_r;
    if (down >> K.appeal_lw & 1 && !(now >> K.guard & 1)) {   // turn round, on the spot where there is room
        int at, lo, hi;
        taunt_mute = true;
        swallow_buttons(c);
        if (!move_range(s, -S.dir, M.shift, &at, &lo, &hi)) { note("No room to turn this setup round here"); return true; }
        S.dir = -S.dir; M.shift = at; M.lo = lo; M.hi = hi; M.way = 0;
        move_put(c, s, status);
        return true;
    }
    if ((down & (left | right)) && now >> K.guard & 1) { note("A setup has its own exact start: no save states here"); taunt_mute = true; swallow_buttons(c); return true; }
    const bool fresh = down & (left | right);
    if (fresh) { taunt_mute = true; M.way = down & right ? 1 : -1; M.told = false; }
    else if (!M.way || !(now & (M.way > 0 ? right : left)) || M.seen + 1 != ticks || (now & keys)) { M.way = 0; return false; }
    M.seen = ticks;
    if (!fresh && --M.wait > 0) return false;
    M.wait = fresh ? 16 : 5;
    if (M.shift + M.way >= M.lo && M.shift + M.way <= M.hi) { M.shift += M.way; move_put(c, s, status); return true; }
    if (!M.told) { M.told = true; M.told_at = ticks; M.told_way = M.way; note("This setup can't go further %s: it needs the floor", M.way > 0 ? "right" : "left"); }
    if (fresh) swallow_buttons(c);
    return fresh;
}

static const char *move_hint(const State &s) {       // for the panel ("": this setup stays where it is, or a try is running)
    if (!M.can || !T.laid || s.phase == RUNNING) return "";
    if (M.told_at && ticks - M.told_at < 90) return M.told_way > 0 ? "No more room on the right" : "No more room on the left";
    return "D-pad left/right: move, down: turn";
}
