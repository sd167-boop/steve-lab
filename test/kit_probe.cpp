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
#define SP "_ZN3app25FighterSpecializer_Pickel"
struct H { const char *name; int nx, nf; HookOrig orig; const char *at; int n; };
static H hs[] = {
 {SP "21set_have_craft_weaponERNS_7FighterENS_28FighterPickelCraftWeaponKindEb", 3, 0},
 {SP "22set_craft_weapon_paramERNS_7FighterENS_28FighterPickelCraftWeaponKindENS_25FighterPickelMaterialKindEf", 3, 1},
 {SP "27get_craft_weapon_durabilityERNS_7FighterENS_28FighterPickelCraftWeaponKindE", 2, 0},
 {SP "27sub_craft_weapon_durabilityERNS_7FighterENS_28FighterPickelCraftWeaponKindEf", 2, 1},
 {SP "28remove_have_craft_weapon_allERNS_26BattleObjectModuleAccessorE", 1, 0},
 {SP "30get_craft_weapon_material_kindERNS_7FighterENS_28FighterPickelCraftWeaponKindE", 2, 0},
 {SP "32get_init_weapon_durability_paramENS_28FighterPickelCraftWeaponKindENS_25FighterPickelMaterialKindE", 2, 0},
 {SP "12create_tableERNS_26BattleObjectModuleAccessorEbb", 3, 0},
 {SP "10find_tableERKNS_26BattleObjectModuleAccessorE", 1, 0},
 {SP "12is_have_toolERKNS_26BattleObjectModuleAccessorE", 1, 0},
 {SP "16add_material_numERNS_26BattleObjectModuleAccessorEii", 3, 0},
 {SP "16sub_material_numERNS_26BattleObjectModuleAccessorEii", 3, 0},
 {SP "16generate_articleERNS_7FighterEi", 2, 0},
 {SP "20init_ground_materialERNS_26BattleObjectModuleAccessorE", 1, 0},
 {SP "25get_generate_material_numERKNS_26BattleObjectModuleAccessorENS_25FighterPickelMaterialKindE", 2, 0},
 {SP "39check_material_special_lw_generate_bombERKNS_26BattleObjectModuleAccessorE", 1, 0},
};
static u64 frame, obj, sboma;
static void hooked(Ctx *c, void *u) {
    H &h = *(H *)u;
    u64 a[3] = {c->x[0], c->x[1], c->x[2]}; float f = low_float(c, 0);
    static u64 seen[64][4]; 
    h.orig(c);
    int i = (int)(&h - hs);
    if (seen[i][0] == a[0] && seen[i][1] == a[1] && seen[i][2] == (a[2] & 0xffffffff) && (seen[i][3] == (c->x[0] & 0xffffffff)) ) return;
    seen[i][0] = a[0]; seen[i][1] = a[1]; seen[i][2] = a[2] & 0xffffffff; seen[i][3] = c->x[0] & 0xffffffff;
    if (h.n++ > 40) return;
    char nm[60]; snprintf(nm, sizeof nm, "%.40s", h.name + strlen(SP) + 2);
    say("t%llu %s(%llx%s, %d, %d; %.3f) = %d %.3f", frame, nm, a[0], a[0] == obj ? "=obj" : a[0] == sboma ? "=boma" : "", (int)a[1], (int)a[2], f, (int)c->x[0], low_float(c, 0));
}
static u64 call2(Ctx *c, const char *n, u64 a, u64 b, float *f) { static Fn t[32]; Fn *p = t; while (p->name && strcmp(p->name, n)) p++; p->name = n; if (!find(*p)) return 0; Keep k(c); c->x[0] = a; c->x[1] = b; api->call(c, p->at); if (f) *f = low_float(c, 0); return c->x[0]; }
static Fn f_const = {"_ZN3lib18lua_bind_get_valueIiEEbmRT_"}, f_dmg = {LB("25DamageModule__damage_impl") "i"}, f_st = {LB("30StatusModule__status_kind_impl")};
static u64 foe_boma, foe_obj;
static void consts(Ctx *c) {
    FILE *f = fopen(getenv("KIT_CONSTS"), "r"); char n[200]; unsigned long long k; alignas(16) static int32_t out[4];
    while (f && fscanf(f, "%199s %llx", n, &k) == 2) { out[0] = 0; if (callx(c, f_const, k, (u64)(uintptr_t)out) & 1) say("CONST %s %#x", n, out[0]); }
    if (f) fclose(f);
}
struct Snap { u32 w[0x4000]; bool ok; };
static Snap sn[4];
static bool readable(u64 a) { MEMORY_BASIC_INFORMATION m; return a > 0x10000 && VirtualQuery((void *)a, &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && (u64)m.BaseAddress + m.RegionSize > a + 0x10000; }
static void diff(const char *n, u64 a, Snap &s, bool print) {
    if (!readable(a)) { say("%s unreadable %llx", n, a); return; }
    int k = 0; char l[380] = "";
    if (s.ok && print) for (int i = 0; i < 0x4000; i++) { u32 v = ((u32 *)a)[i]; if (v != s.w[i]) { int q = (int)strlen(l); if (q > 330) { say("  %s", l); l[0] = 0; q = 0; } if (k++ < 90) snprintf(l + q, sizeof l - q, " %x:%x>%x", i * 4, s.w[i], v); } }
    if (print) say("  DIFF %s %d:%s", n, k, l);
    memcpy(s.w, (void *)a, sizeof s.w); s.ok = true;
}
static void extra(Ctx *c) {
    if (frame == 5) { consts(c); say("data ptr %llx vs obj %llx", 0ull, obj); }
    if (frame == 30) for (int i = 0; i < 4; i++) say("tool raw obj+0x70: %d %.2f %d", *(uint8_t *)(obj + 0x70 + 12 * i), *(float *)(obj + 0x74 + 12 * i), *(uint8_t *)(obj + 0x78 + 12 * i));
    u64 mgr = *(u64 *)(uintptr_t)(*(u64 *)(uintptr_t)0x71052b94f8ull); u64 e0 = mgr ? *(u64 *)(uintptr_t)(mgr + 0x20) : 0, e1 = mgr ? *(u64 *)(uintptr_t)(mgr + 0x28) : 0;
    if (frame == 31) say("mgr %llx e0 %llx e1 %llx; foe boma %llx", mgr, e0, e1, foe_boma);
    static float ld; static int wait;
    float d = foe_boma ? callf(c, f_dmg, foe_boma, 0) : 0;
    if (wait && !--wait) { diff("entry0", e0, sn[0], true); diff("entry1", e1, sn[1], true); diff("steve", obj, sn[2], true); }
    if (d != ld) { say("t%llu DAMAGE %.3f (+%.3f) Steve %#x", frame, d, d - ld, (int)callx(c, f_st, sboma)); ld = d; if (e0) { if (!sn[0].ok) { } wait = 2; } }
    else if (!wait && frame > 60 && frame % 4 == 0 && e0) { diff("entry0", e0, sn[0], false); diff("entry1", e1, sn[1], false); diff("steve", obj, sn[2], false); }
}
static void frame_line(Ctx *c, void *) {
    u64 agent = c->x[0], boma = agent ? *(u64 *)(uintptr_t)(agent + 0x40) : 0;
    static u64 first;
    if (boma && *(u32 *)(uintptr_t)(boma + 8) >> 28 == 0) {
        int k = (int)callx(c, f_kind, boma);
        if (k == 0x5c || k == 0x59 || k == 93 || true) {
            if (!first) { for (int i = 0; i < 12; i++) say("agent+%#x = %llx", i * 8, *(u64 *)(uintptr_t)(agent + i * 8)); say("kind %d boma %llx", k, boma); first = boma; }
            else if (boma != first) { foe_boma = boma; }
            if (boma == first) {
                frame++; sboma = boma; obj = *(u64 *)(uintptr_t)(agent + 0x38);
                if (frame == 1) for (int i = 0; i < 8; i++) say("obj+%#x = %llx", i * 8, *(u64 *)(uintptr_t)(obj + i * 8));
                if (frame % 60 == 1) {
                    char l[300]; int n = 0;
                    for (int w = 0; w < 5; w++) { float d; call2(c, hs[2].name, obj, w, &d); int m = (int)call2(c, hs[5].name, obj, w, 0); n += snprintf(l + n, sizeof l - n, "w%d m%d d%.1f | ", w, m, d); }
                    n += snprintf(l + n, sizeof l - n, "have %d mats", (int)call2(c, hs[9].name, boma, 0, 0));
                    for (int m = 0; m < 9; m++) n += snprintf(l + n, sizeof l - n, " %d", (int)call2(c, SP "16get_material_numERKNS_26BattleObjectModuleAccessorEi", boma, m, 0));
                    say("t%llu %s", frame, l);
                }
                extra(c);
                if (frame == 100) for (int w = 0; w < 5; w++) for (int m = 0; m < 9; m++) { float d; int r = (int)call2(c, hs[6].name, w, m, &d); say("init dur w%d m%d = %.2f (%d)", w, m, d, r); }
            }
        }
    }
    line_orig(c);
}
extern "C" MOD_EXPORT void mod_init(const HookApi *a) {
    api = a;
    for (H &h : hs) if (!api->install_name(h.name, hooked, &h, &h.orig)) say("no hook %s: %s", h.name, api->error());
    api->install_name("_ZN7lua2cpp16L2CFighterCommon31sys_line_system_control_fighterEv", frame_line, nullptr, &line_orig);
}
