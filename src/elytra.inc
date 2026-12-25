// The up special trainer: what the stick does from the moment the rocket is lit, and how high that takes Steve.
// Included by steve_lab.cpp; elytra_draw.inc draws it. The numbers were measured in the game: research/elytra.md.
//
// Frame 0 is the first of status 0x20b (the wings open). The glide starts at 7, the rocket burns from 20 to 29. The stick turns
// Steve: held up he climbs at 75 degrees and loses his speed in a stall. A short flick down as the rocket ends makes the
// climb flatter, the speed lasts longer, and he ends up higher.

enum { EL_HOP = 0x20a, EL_OPEN = 0x20b, EL_GLIDE = 0x20c };
enum { EL_UP = 7, EL_DOWN_LO = 28, EL_DOWN = 29, EL_DOWN_HI = 29, EL_LEN_LO = 7, EL_LEN = 8, EL_LEN_HI = 9, EL_SHOWN = 100 };
struct ElGoal { float hold, best; };                 // the height for holding up all the way, and the best found
static const ElGoal el_goals[2] = {{58, 81}, {83, 107}};   // in the air; from the floor (its hop is still going when the wings open)

static int el_flick(const State &s, int *length) {   // the first frame the stick was down, or -1
    for (int i = 8; i < s.traced; i++) if (s.trace[i] < -50) {
        int n = i;
        while (n < s.traced && s.trace[n] < -50) n++;
        *length = n - i;
        return i;
    }
    return -1;
}
static float el_share(const State &s, int from, int to) {   // how much of that time the stick was up
    int up = 0, n = 0;
    for (int i = from; i < to && i < s.traced; i++) { n++; up += s.trace[i] > 60; }
    return n ? (float)up / n : 1;
}
static void el_advice(State &s) {                    // the one thing to change first
    int len = 0;
    const int at = el_flick(s, &len);
    char *t = s.tip;
    const size_t z = sizeof s.tip;
    const int off = at < 0 ? 0 : at < EL_DOWN_LO ? at - EL_DOWN_LO : at > EL_DOWN_HI ? at - EL_DOWN_HI : 0;
    if (off < -2) snprintf(t, z, "Stick down came %d frames early: stay up until the rocket ends", -off);
    else if (el_share(s, EL_UP + 3, EL_DOWN_LO - 1) < 0.75f) snprintf(t, z, "Hold the stick all the way up from the start until the rocket ends");
    else if (at < 0) snprintf(t, z, "Now add the flick: stick down as the rocket ends (frame %d), for %d frames, then up again", EL_DOWN, EL_LEN);
    else if (off) snprintf(t, z, "%sStick down came %d frame%s %s", abs(off) < 3 ? "Very close. " : "", abs(off), abs(off) == 1 ? "" : "s", off < 0 ? "early" : "late");
    else if (len < EL_LEN_LO) snprintf(t, z, "Good moment. Keep the stick down longer: %d frames, not %d", EL_LEN, len);
    else if (len > EL_LEN_HI) snprintf(t, z, "Good moment. Let go of down sooner: %d frames, not %d", EL_LEN, len);
    else if (el_share(s, at + len + 5, at + len + 35) < 0.75f) snprintf(t, z, "Good flick. Then hold up again until the top");
    else snprintf(t, z, "That is the best line there is");
}
static void elytra_frame(Ctx *c, const Drill &d, int status, int situation, float y) {
    static float y0, was;
    static int falling;
    if (S.phase == READY) {
        if (status == EL_OPEN && last_status != EL_OPEN) {
            begin_try();
            S.phase = RUNNING; S.traced = 0; S.gain = 0; S.tip[0] = 0; S.from_floor = last_status == EL_HOP;
            y0 = was = y; falling = 0;
        } else { if (situation == K.ground) follow(c, d, callf(c, f_pos_x, steve), y, status); return; }
    } else S.frame++;
    if (S.traced < 160) S.trace[S.traced++] = (signed char)(std::max(-1.f, std::min(1.f, S.stick_y)) * 100);
    S.gain = std::max(S.gain, y - y0);
    falling = y < was ? falling + 1 : 0; was = y;
    if ((status == EL_OPEN || status == EL_GLIDE) && !(falling > 10 && S.frame > 45) && S.frame < 158) return;
    const ElGoal &g = el_goals[S.from_floor];
    const bool best = S.gain > S.best_gain;
    S.best_gain = std::max(S.best_gain, S.gain);
    el_advice(S);
    const float more = S.gain - g.hold;
    int len = 0, at = el_flick(S, &len);
    if (verbose) say("up special %s: %.1f high, down at %d for %d, %s", S.from_floor ? "from the floor" : "in the air", S.gain, at, len, S.tip);
    if (more >= 0.5f) finish(more > (g.best - g.hold) * 0.4f, "%.0f high: %.0f more than just holding up%s", S.gain, more, best ? " - your best" : "");
    else finish(false, "%.0f high: just holding up gives %.0f", S.gain, g.hold);
}
