// Ghosts: see-through pictures of the things a setup or a layout wants, where they go. Included by steve_lab.cpp before
// draw_blocks. A thing is a few boxes in the game's own space, drawn through the game's camera, so it sits right on the
// real one. The patterns are made here, pixel by pixel: nothing comes from the game's files.

enum { G_DIRT, G_ANVIL, G_TNT, G_TABLE, G_CART, G_KINDS };
static const char *const ghost_name[G_KINDS] = {"dirt", "anvil", "tnt", "table", "minecart"};
static int ghost_kind(const char *s) {               // -1: no such thing
    for (int i = 0; i < G_KINDS; i++) if (!_stricmp(s, ghost_name[i])) return i;
    return -1;
}

// ---- patterns, 16x16 each -------------------------------------------------------------------------

enum { P_DIRT, P_TNT, P_TNT_END, P_IRON, P_PLANK, P_PLANK_TOP, P_CART, P_CART_IN, P_WHEEL, P_COUNT };
static u32 pattern[P_COUNT][256];
static u32 shade(int r, int g, int b, int by) {      // (by: 100 leaves it as it is)
    auto k = [&](int v) { return (u32)std::max(0, std::min(255, v * by / 100)); };
    return 0xff000000u | k(r) << 16 | k(g) << 8 | k(b);
}
static int grain(int x, int y, int seed) {           // a fixed speckle, 0 to 99
    u32 h = (u32)(x * 374761393 + y * 668265263 + seed * 2147483647);
    h = (h ^ h >> 13) * 1274126177u;
    return (int)((h ^ h >> 16) % 100);
}
static void make_patterns() {
    static const char *const letters[5] = {"### #  # ###", " #  ## #  # ", " #  # ##  # ", " #  #  #  # ", " #  #  #  # "};   // (TNT)
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            const int at = y * 16 + x, n = grain(x, y, 1), m = grain(x / 2, y / 2, 2), rim = !x || !y || x == 15 || y == 15;
            u32 *p[P_COUNT];
            for (int i = 0; i < P_COUNT; i++) p[i] = &pattern[i][at];
            *p[P_DIRT] = n < 9 ? shade(150, 138, 122, 100) : n < 26 ? shade(92, 62, 40, 100) : n < 44 ? shade(176, 126, 84, 100) : shade(136, 94, 62, m < 40 ? 92 : 104);
            bool band = y >= 5 && y <= 10, ink = y >= 5 && y < 10 && x >= 2 && x < 14 && letters[y - 5][x - 2] == '#';
            *p[P_TNT] = band ? (ink ? shade(30, 28, 30, 100) : shade(232, 226, 216, n < 30 ? 93 : 100)) : shade(214, 58, 36, x % 4 == 3 ? 62 : x % 4 == 0 ? 116 : n < 25 ? 90 : 100);
            int cx = x % 4, cy = y % 4;
            *p[P_TNT_END] = (cx == 1 || cx == 2) && (cy == 1 || cy == 2) ? shade(226, 206, 180, 100) : shade(196, 52, 34, cx == 3 || cy == 3 ? 60 : 100);
            *p[P_IRON] = shade(88, 91, 100, rim ? 122 : n < 20 ? 86 : n > 82 ? 114 : 100);
            bool gap = y % 4 == 3, joint = (x + (y / 4 % 2) * 7) % 14 == 3;
            *p[P_PLANK] = shade(164, 124, 74, gap || joint ? 62 : n < 24 ? 90 : 104);
            if ((x == 3 || x == 12) && y > 3 && y < 12) *p[P_PLANK] = shade(96, 98, 104, 100);
            if ((y == 4 || y == 5) && ((x > 1 && x < 6) || (x > 10 && x < 15))) *p[P_PLANK] = shade(150, 152, 158, 100);
            *p[P_PLANK_TOP] = rim ? shade(104, 72, 40, 100) : (x % 5 == 0 || y % 5 == 0) ? shade(116, 80, 46, 100) : shade(188, 142, 88, n < 25 ? 90 : 102);
            *p[P_CART] = shade(134, 134, 140, rim ? 76 : (y == 4 || y == 8) && x % 3 == 1 ? 62 : y == 12 ? 84 : n < 22 ? 93 : 104);   // (rivets)
            *p[P_CART_IN] = shade(58, 60, 66, n < 30 ? 86 : 100);
            *p[P_WHEEL] = shade(46, 46, 50, rim ? 150 : n < 30 ? 84 : 100);
        }
}

// ---- shapes: boxes in game units, x and y from the middle of the foot, z towards the viewer ---------

struct Part { float x0, x1, y0, y1, z0, z1; uint8_t side, top; };
struct Shape { const Part *part; int parts; float number; };   // (number: how high its number stands, where it hides the least)
static const Part dirt_parts[] = {{-5, 5, 0, 10, -5, 5, P_DIRT, P_DIRT}};
static const Part tnt_parts[] = {{-4.1f, 4.1f, 0, 8.2f, -4.1f, 4.1f, P_TNT, P_TNT_END}};
static const Part table_parts[] = {{-5, 5, 0, 10, -5, 5, P_PLANK, P_PLANK_TOP}};
static const Part anvil_parts[] = {{-4, 4, 0, 2, -4, 4, P_IRON, P_IRON}, {-3, 3, 2, 3, -3, 3, P_IRON, P_IRON}, {-1.8f, 1.8f, 3, 6, -2.4f, 2.4f, P_IRON, P_IRON}, {-5, 5, 6, 10, -3, 3, P_IRON, P_IRON}};
static const Part cart_parts[] = {{-6, 6, 0, 1, -4.5f, 4.5f, P_CART, P_CART_IN}, {-6, 6, 0, 6.2f, 3.7f, 4.5f, P_CART, P_CART}, {-6, 6, 0, 6.2f, -4.5f, -3.7f, P_CART_IN, P_CART}, {-6, -5.2f, 0, 6.2f, -3.7f, 3.7f, P_CART, P_CART},
                                  {5.2f, 6, 0, 6.2f, -3.7f, 3.7f, P_CART, P_CART}, {-4.6f, -2.4f, 0, 1.4f, 4.5f, 4.7f, P_WHEEL, P_WHEEL}, {2.4f, 4.6f, 0, 1.4f, 4.5f, 4.7f, P_WHEEL, P_WHEEL}};
#define SHAPE(a, n) {a, (int)(sizeof a / sizeof *a), n}
static const Shape shapes[G_KINDS] = {SHAPE(dirt_parts, 5), SHAPE(anvil_parts, 8), SHAPE(tnt_parts, 1.45f), SHAPE(table_parts, 5), SHAPE(cart_parts, 3.3f)};

// ---- drawing ---------------------------------------------------------------------------------------

struct Eye { bool on; float m[4][3]; };              // a point's x, y, z and 1 to (picture x times w, picture y times w, w)
static Eye eye_of(const State &s) {                  // (the same as project(), with a depth)
    Eye e = {};
    if (!s.cam) return e;
    bool column = fabsf(s.proj[14] + 1) < 1e-3f && fabsf(s.proj[11] + 1) > 1e-3f;
    for (int i = 0; i < 4; i++) {
        float p[4] = {};
        for (int j = 0; j < 4; j++) for (int k = 0; k < 4; k++) p[j] += s.view[4 * i + k] * (column ? s.proj[4 * j + k] : s.proj[4 * k + j]);
        e.m[i][0] = (p[0] + p[3]) * 0.5f * W; e.m[i][1] = (p[3] - p[1]) * 0.5f * H; e.m[i][2] = p[3];
    }
    e.on = true;
    return e;
}
static bool see(const Eye &e, float x, float y, float z, float *sx, float *sy) {
    float p[3];
    for (int j = 0; j < 3; j++) p[j] = x * e.m[0][j] + y * e.m[1][j] + z * e.m[2][j] + e.m[3][j];
    if (p[2] < 1e-4f) return false;
    *sx = p[0] / p[2]; *sy = p[1] / p[2];
    return true;
}
struct Box { float x, y, w, h; };

// The picture of one ghost is made in a tile of its own, solid and with depth, and laid over the game's in one go: where
// two of its faces cover each other it is no thicker, and its outline is that of the whole thing.
enum { TILE = 536 };
static u32 tile[TILE * TILE];
static float tile_near[TILE * TILE];
static void tile_face(const Eye &e, int tx, int ty, int tw, int th, const float o[3], const float a[3], const float b[3], const u32 *tex, int light) {
    // The face is o + s a + t b, s and t from 0 to 1. (s, t, 1) / w is linear on the picture: the inverse of [a b o] there.
    float m[3][3], c[3][3];
    for (int j = 0; j < 3; j++) {
        m[0][j] = a[0] * e.m[0][j] + a[1] * e.m[1][j] + a[2] * e.m[2][j];
        m[1][j] = b[0] * e.m[0][j] + b[1] * e.m[1][j] + b[2] * e.m[2][j];
        m[2][j] = o[0] * e.m[0][j] + o[1] * e.m[1][j] + o[2] * e.m[2][j] + e.m[3][j];
    }
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) c[j][i] = m[(i + 1) % 3][(j + 1) % 3] * m[(i + 2) % 3][(j + 2) % 3] - m[(i + 1) % 3][(j + 2) % 3] * m[(i + 2) % 3][(j + 1) % 3];
    float det = m[0][0] * c[0][0] + m[0][1] * c[1][0] + m[0][2] * c[2][0];
    if (fabsf(det) < 1e-3f) return;                  // (seen edge on)
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int k = 0; k < 4; k++) {
        float p[3];
        for (int j = 0; j < 3; j++) p[j] = m[2][j] + (k & 1 ? m[0][j] : 0) + (k & 2 ? m[1][j] : 0);
        if (p[2] < 1e-4f) return;
        x0 = std::min(x0, p[0] / p[2]); x1 = std::max(x1, p[0] / p[2]); y0 = std::min(y0, p[1] / p[2]); y1 = std::max(y1, p[1] / p[2]);
    }
    u32 lit[256];
    for (int i = 0; i < 256; i++) lit[i] = shade(tex[i] >> 16 & 255, tex[i] >> 8 & 255, tex[i] & 255, light);
    const int i0 = std::max(0, (int)floorf(x0) - tx), i1 = std::min(tw, (int)ceilf(x1) - tx + 1), j0 = std::max(0, (int)floorf(y0) - ty), j1 = std::min(th, (int)ceilf(y1) - ty + 1);
    for (int j = j0; j < j1; j++) {
        const float px = tx + i0 + 0.5f, py = ty + j + 0.5f;
        float r[3], d[3];
        for (int k = 0; k < 3; k++) { r[k] = (px * c[0][k] + py * c[1][k] + c[2][k]) / det; d[k] = c[0][k] / det; }
        for (int i = i0, at = j * TILE + i0; i < i1; i++, at++, r[0] += d[0], r[1] += d[1], r[2] += d[2]) {
            if (r[2] <= tile_near[at] || r[0] < 0 || r[1] < 0 || r[0] >= r[2] || r[1] >= r[2]) continue;
            const float z = 16 / r[2];
            tile_near[at] = r[2];
            tile[at] = lit[std::min(15, (int)(r[1] * z)) * 16 + std::min(15, (int)(r[0] * z))];
        }
    }
}
enum { HIDE_TOP = 1, HIDE_LEFT = 2, HIDE_RIGHT = 4 };
struct Look { float alpha; u32 line; float edge, halo; u32 halo_col; float fill; u32 fill_col; int hide; };
// x, y: the middle of its foot. alpha 0: the outline alone. halo: a second line so many pixels outside. fill: a colour from
// the foot up to this part of its height. hide: sides that lie against another thing (HIDE_*). The answer is where it is on the picture.
static Box ghost_box(const Eye &e, int kind, float x, float y) {
    const Shape &g = shapes[kind];
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, sx, sy;
    for (int i = 0; i < g.parts; i++) for (int k = 0; k < 8; k++) {
        const Part &p = g.part[i];
        if (!see(e, x + (k & 1 ? p.x1 : p.x0), y + (k & 2 ? p.y1 : p.y0), k & 4 ? p.z1 : p.z0, &sx, &sy)) return {};
        x0 = std::min(x0, sx); x1 = std::max(x1, sx); y0 = std::min(y0, sy); y1 = std::max(y1, sy);
    }
    return {x0, y0, x1 - x0, y1 - y0};
}
static void draw_ghost(const Eye &e, int kind, float x, float y, const Look &l) {
    static bool made;
    if (!made) { made = true; make_patterns(); }
    const Box b = ghost_box(e, kind, x, y);
    const int pad = (int)(l.halo + l.edge * 2) + 6;
    const int tx = (int)floorf(b.x) - pad, ty = (int)floorf(b.y) - pad, tw = (int)ceilf(b.w) + 2 * pad + 1, th = (int)ceilf(b.h) + 2 * pad + 1;
    if (b.w < 2 || tw > TILE || th > TILE || tx >= W || ty >= H || tx + tw <= 0 || ty + th <= 0) return;
    for (int j = 0; j < th; j++) { memset(tile + j * TILE, 0, tw * 4); memset(tile_near + j * TILE, 0, tw * 4); }
    const Shape &g = shapes[kind];
    for (int i = 0; i < g.parts; i++) {
        const Part &p = g.part[i];
        const float X0 = x + p.x0, X1 = x + p.x1, Y0 = y + p.y0, Y1 = y + p.y1, w = X1 - X0, h = Y1 - Y0, z = p.z1 - p.z0;
        const float right[3] = {w, 0, 0}, down[3] = {0, -h, 0}, in[3] = {0, 0, -z}, out[3] = {0, 0, z};
        const float ftl[3] = {X0, Y1, p.z1}, btl[3] = {X0, Y1, p.z0}, ftr[3] = {X1, Y1, p.z1}, fbl[3] = {X0, Y0, p.z1};
        const u32 *side = pattern[p.side], *top = pattern[p.top];
        tile_face(e, tx, ty, tw, th, ftl, right, down, side, 100);
        if (!(l.hide & HIDE_TOP)) tile_face(e, tx, ty, tw, th, btl, right, out, top, 122);
        if (!(l.hide & HIDE_LEFT)) tile_face(e, tx, ty, tw, th, btl, out, down, side, 70);
        if (!(l.hide & HIDE_RIGHT)) tile_face(e, tx, ty, tw, th, ftr, in, down, side, 70);
        tile_face(e, tx, ty, tw, th, fbl, right, in, p.side == p.top ? side : top, 55);   // (its foot, when the camera is below)
    }
    // The outline: what is less than its width from an empty pixel. The halo: the empty ones just so far from a full one.
    const int edge = std::max(2, (int)(l.edge + 0.5f)), thin = std::max(1, edge / 2), dark = edge + thin, glow = (int)l.halo + 1;
    auto beside = [&](int at, int r) { return !tile[at - r] || !tile[at + r] || !tile[at - r * TILE] || !tile[at + r * TILE]; };   // (a full pixel is at least dark from the tile's rim)
    auto touches = [&](int i, int j, int r) {
        const int x0 = std::max(0, i - r), x1 = std::min(tw - 1, i + r), y0 = std::max(0, j - r) * TILE, y1 = std::min(th - 1, j + r) * TILE;
        return tile[y0 + x0] || tile[y0 + i] || tile[y0 + x1] || tile[j * TILE + x0] || tile[j * TILE + x1] || tile[y1 + x0] || tile[y1 + i] || tile[y1 + x1];
    };
    const u32 body = (u32)(256 * std::min(1.f, l.alpha)), glaze = l.fill > 0 ? (l.fill_col >> 24) * 257 / 256 : 0;
    const int level = (int)(b.y + b.h * (1 - l.fill));
    const u32 fc = 0xff000000u | l.fill_col;
    auto over = [](u32 d, u32 c, u32 a) {            // c, solid, over the premultiplied d with a of 256
        const u32 k = 256 - a;
        return (((c & 0xff00ff) * a + (d & 0xff00ff) * k) >> 8 & 0xff00ff) | (((c >> 8 & 0xff00ff) * a + (d >> 8 & 0xff00ff) * k) & 0xff00ff00);
    };
    for (int j = std::max(0, -ty), j1 = std::min(th, H - ty); j < j1; j++) {
        u32 *row = pix + (size_t)(ty + j) * W + tx;
        const bool low = glaze && ty + j >= level;
        for (int i = std::max(0, -tx), i1 = std::min(tw, W - tx), at = j * TILE + i; i < i1; i++, at++) {
            if (!tile[at]) { if (l.halo > 0 && touches(i, j, glow + thin) && !touches(i, j, glow)) blend(tx + i, ty + j, l.halo_col, 255); continue; }
            if (beside(at, dark)) {
                if (beside(at, edge)) { blend(tx + i, ty + j, l.line, 255); continue; }
                row[i] = over(row[i], tile[at], body); row[i] = over(row[i], 0xff000000u, 120);   // (to stand out from a bright sky too)
                continue;
            }
            if (body) row[i] = over(row[i], tile[at], body);
            if (low) row[i] = over(row[i], fc, glaze);
        }
    }
}

// ---- a ghost with its number, as its place in the order wants it ------------------------------------

enum { MARK_WAITING, MARK_NEXT, MARK_DONE, MARK_GONE, MARK_WRONG };   // (gone: it was placed, and broke or left since)
struct GhostMark { int state, number, hide; float x, y, beat, fill; bool steve; };   // x, y: the middle of its front on the picture; fill: the show, 0 to 1; steve: he stands in it
static void line(float x0, float y0, float x1, float y1, float t, u32 col);   // setups.inc
static void ghost_number(const Box &b, const GhostMark &m, float u, u32 disc, u32 ink) {
    char t[8];
    snprintf(t, sizeof t, "%d", m.number);
    const float size = std::min(30 * u, b.h * 0.42f);   // (small enough to leave the picture round it)
    line(m.x, m.y, m.x, m.y, size * 1.25f, disc);
    text(m.x, m.y - size * 0.68f, size, ink, t, 1);
}
static bool holds_steve(const State &s, float x, float y) {   // the ghost of a block's size with its foot at x, y
    return fabsf(s.steve_x - x) < 0.8f * s.grid && s.steve_y < y + s.grid && s.steve_y + 1.6f * s.grid > y;
}
static void draw_marked(const Eye &e, int kind, float x, float y, const Box &b, const GhostMark &m, float u) {
    const float edge = std::max(2.f, 2 * u);
    Look l = {};
    l.hide = m.hide;
    if (m.state >= MARK_DONE) {                      // the real one is there: only its outline, and a tick in the corner
        const u32 col = m.state == MARK_WRONG ? BAD : m.state == MARK_DONE ? GOOD : RGBA(120, 214, 96, 130);
        l.line = col; l.edge = m.state == MARK_WRONG ? edge * 2 : edge * 1.4f; l.alpha = m.state == MARK_GONE ? 0.16f : 0;
        draw_ghost(e, kind, x, y, l);
        const float r = std::min(11 * u, b.h * 0.2f), cx = b.x + r * 0.9f, cy = b.y + r * 0.9f, t = std::max(2.f, r * 0.28f);
        line(cx, cy, cx, cy, 2 * r, m.state == MARK_WRONG ? BAD : RGBA(40, 122, 34, m.state == MARK_DONE ? 255 : 150));
        if (m.state == MARK_WRONG) { line(cx - r * 0.4f, cy - r * 0.4f, cx + r * 0.4f, cy + r * 0.4f, t, INK); line(cx + r * 0.4f, cy - r * 0.4f, cx - r * 0.4f, cy + r * 0.4f, t, INK); }
        else { line(cx - r * 0.5f, cy, cx - r * 0.1f, cy + r * 0.4f, t, INK); line(cx - r * 0.1f, cy + r * 0.4f, cx + r * 0.55f, cy - r * 0.4f, t, INK); }
        return;
    }
    const bool now = m.state == MARK_NEXT;
    l.alpha = m.steve ? now ? 0.44f + 0.08f * m.beat : 0.38f : now ? 0.70f + 0.10f * m.beat : 0.58f;   // (thin enough to see him through)
    if (!m.steve && (kind == G_ANVIL || kind == G_CART)) l.alpha = std::max(l.alpha, 0.78f);   // (grey: too faint against a dark sky)
    l.line = now ? RGBA(255, 255, 255, 255) : RGBA(232, 242, 255, 200);
    l.edge = now ? edge * 1.6f : edge;
    l.fill = m.fill; l.fill_col = RGBA(250, 196, 72, m.steve ? 32 : 56);
    if (now) { l.halo = (2 + 6 * m.beat) * u; l.halo_col = RGBA(255, 255, 255, (int)(200 - 130 * m.beat)); }
    draw_ghost(e, kind, x, y, l);
    ghost_number(b, m, u, RGBA(10, 14, 18, now ? 215 : 165), now ? INK : RGBA(244, 244, 242, 225));
}
