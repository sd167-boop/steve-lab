// The picture of the up special trainer (elytra.inc): the stick now, its path over the frames against the best one, and the height.
static void draw_elytra(const State &s, const Drill &d, float u) {
    const float h = 262 * u, y = 24 * u;
    float x, w;
    bar_place(s, u, h, 1100 * u, 880 * u, 0, 0, &x, &w);
    rect(x, y, w, h, PANEL);
    draw_header(s, d, x, y, w, u);
    const bool on = s.phase == RUNNING, waiting = s.phase == READY && !s.kept;
    const int f = s.frame;
    // the stick
    const float r = 52 * u, cx = x + 78 * u, cy = y + 104 * u;
    line(cx, cy, cx, cy, 2 * r + 6 * u, RGBA(90, 96, 88, 255));
    line(cx, cy, cx, cy, 2 * r, CELL);
    const int want = !on || f < EL_UP - 3 ? 0 : f < EL_DOWN ? 1 : f < EL_DOWN + EL_LEN ? -1 : f < EL_SHOWN ? 1 : 0;   // (where it should be now)
    if (want) line(cx, cy - want * r * 0.8f, cx, cy - want * r * 0.8f, 26 * u, RGBA(250, 196, 72, 130));
    line(cx, cy, cx + s.stick_x * r * 0.8f, cy - s.stick_y * r * 0.8f, 4 * u, DIM);
    line(cx + s.stick_x * r * 0.8f, cy - s.stick_y * r * 0.8f, cx + s.stick_x * r * 0.8f, cy - s.stick_y * r * 0.8f, 20 * u, want && s.stick_y * want > 0.6f ? GOOD : INK);
    text(cx, cy + r + 8 * u, 20 * u, want ? GOLD : DIM, want > 0 ? "UP" : want < 0 ? "DOWN" : "Stick", 1);
    // its path: up at the top, down at the bottom
    const float bx = x + 160 * u, by = y + 50 * u, bw = w - 330 * u, bh = 116 * u, cw = bw / EL_SHOWN, mid = by + bh / 2, amp = bh / 2 - 10 * u;
    rect(bx, by, bw, bh, CELL);
    rect(bx, mid, bw, std::max(1.f, u), RGBA(110, 116, 108, 255));
    rect(bx + 20 * cw, by, 10 * cw, bh, RGBA(238, 120, 60, 46));   // (the rocket)
    text(bx + 25 * cw, by + bh - 19 * u, 13 * u, RGBA(240, 150, 100, 255), "rocket", 1);
    const u32 lane = RGBA(250, 196, 72, 110);
    rect(bx + EL_UP * cw, by + 4 * u, (EL_DOWN - EL_UP) * cw, 14 * u, lane);
    rect(bx + EL_DOWN * cw, by + bh - 18 * u, EL_LEN * cw, 14 * u, RGBA(250, 196, 72, 220));
    rect(bx + (EL_DOWN + EL_LEN) * cw, by + 4 * u, (EL_SHOWN - 20 - EL_DOWN - EL_LEN) * cw, 14 * u, lane);
    for (int i = 1; i < s.traced && i < EL_SHOWN; i++) {
        const int a = s.trace[i - 1], b = s.trace[i];
        const bool down = i >= EL_DOWN && i < EL_DOWN + EL_LEN, fits = i < EL_UP + 3 || i >= EL_SHOWN - 20 || (down ? b < -50 : b > 50);
        line(bx + (i - 0.5f) * cw, mid - a * amp / 100, bx + (i + 0.5f) * cw, mid - b * amp / 100, 3.5f * u, fits ? GOOD : BAD);
    }
    if (on && f < EL_SHOWN) rect(bx + f * cw, by, 2, bh, INK);
    for (int i = 0; i < EL_SHOWN; i += 10) { char t[8]; snprintf(t, sizeof t, "%d", i); text(bx + i * cw, by + bh + 1 * u, 13 * u, DIM, t, 1); }
    // the height
    const ElGoal &g = el_goals[s.from_floor];
    const float mx = x + w - 146 * u, mh = bh, top = g.best * 1.08f;
    auto at = [&](float v) { return by + mh * (1 - std::max(0.f, std::min(1.f, v / top))); };
    rect(mx, by, 26 * u, mh, CELL);
    if (s.gain > 0) rect(mx, at(s.gain), 26 * u, by + mh - at(s.gain), s.gain > g.hold + 0.5f ? GOOD : RGBA(150, 170, 200, 255));
    char t[60];
    rect(mx - 4 * u, at(g.hold), 34 * u, 2 * u, INK); snprintf(t, sizeof t, "%.0f holding up", g.hold); text(mx + 36 * u, at(g.hold) - 10 * u, 14 * u, INK, t);
    rect(mx - 4 * u, at(g.best), 34 * u, 2 * u, GOLD); snprintf(t, sizeof t, "%.0f best line", g.best); text(mx + 36 * u, at(g.best) - 10 * u, 14 * u, GOLD, t);
    snprintf(t, sizeof t, "%.0f high", s.gain); text(mx + 13 * u, by + mh + 2 * u, 17 * u, INK, t, 1);
    if (s.best_gain > 0) { snprintf(t, sizeof t, "yours %.0f", s.best_gain); text(x + w - 16 * u, by + mh + 3 * u, 14 * u, DIM, t, 2); }
    // what happened, and what to change
    if (waiting) text_fit(x + 16 * u, y + h - 62 * u, 17 * u, DIM, d.hint, w - 32 * u);
    else if (!on) text_fit(x + 16 * u, y + h - 66 * u, 21 * u, s.good ? GOOD : BAD, s.verdict, w - 32 * u);
    text_fit(x + 16 * u, y + h - 34 * u, 18 * u, GOLD, on ? "" : waiting ? "Up special starts it. The yellow lane shows where the stick belongs." : s.tip, w - 32 * u);
}
