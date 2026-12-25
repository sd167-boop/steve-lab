// The full reset, and the choice of the tools' material. Included by steve_lab.cpp before its own reset.
//
// kit_reset(c)          both resets call it: tools, resources, percents, shields, stale moves and leftovers, as at the start of a try.
// kit_frame(c)          once a frame of Steve's: holds the percents until the try starts, and gives the rest again at its first frame.
// kit_foe_percent(c)    what the opponent starts a try with: the drill's percent (its percent = line for the chosen material first).
// kit_choose(c, step)   the menu's material choice.
//
// Read in the game (13.0.5) with test/kit_probe.cpp: at the start of a match all four tools are of wood, sword 25, the others
// 70, and the resources are 36 dirt, 18 wood, 0 stone, 3 iron, 0 gold, 2 redstone, 0 diamond. A move takes from the
// durability as it hits (sword) or digs (pickaxe); crafting sets both numbers through the function used here.

enum { TOOLS = 4, STOCKS = 7, TOOL_KINDS = 5 };      // sword, axe, pickaxe, shovel; dirt, wood, stone, iron, gold, redstone, diamond
static const char *const tool_name[TOOL_KINDS] = {"Wood", "Stone", "Iron", "Gold", "Diamond"};
static const int tool_material[TOOL_KINDS] = {1, 2, 3, 4, 6};   // (the game's FIGHTER_PICKEL_MATERIAL_KIND_*)
static const int kit_stock[STOCKS] = {36, 18, 12, 12, 0, 2, 0};   // (a match's start, with more stone and iron: enough for every setup, TNT's 25 dirt too)

#define PICKEL(s) "_ZN3app25FighterSpecializer_Pickel" s
static Fn f_tool_set = {PICKEL("22set_craft_weapon_paramERNS_7FighterENS_28FighterPickelCraftWeaponKindENS_25FighterPickelMaterialKindEf")};
static Fn f_tool_full = {PICKEL("32get_init_weapon_durability_paramENS_28FighterPickelCraftWeaponKindENS_25FighterPickelMaterialKindE")};
static Fn f_tool_wear = {PICKEL("27get_craft_weapon_durabilityERNS_7FighterENS_28FighterPickelCraftWeaponKindE")};
static Fn f_tool_kind = {PICKEL("30get_craft_weapon_material_kindERNS_7FighterENS_28FighterPickelCraftWeaponKindE")};
static Fn f_tool_drop = {PICKEL("28remove_have_craft_weapon_allERNS_26BattleObjectModuleAccessorE")};
static Fn f_sub_material = {PICKEL("16sub_material_numERNS_26BattleObjectModuleAccessorEii")};
static Fn f_kit_float = {LB("26WorkModule__get_float_impl") "i"}, f_kit_set_float = {LB("26WorkModule__set_float_impl") "fi"};
static Fn f_article_on = {LB("28ArticleModule__is_exist_impl") "i"};
static Fn f_article_off = {LB("32ArticleModule__remove_exist_impl") "iNS_22ArticleOperationTargetE"};
static Fn f_kit_kind = {"_ZN3app16sv_battle_object4kindEj"};

static struct { bool known; int shield, shield_max, block, bomb, table, article[8]; } KK;
static const char *const kit_article[8] = {"TROLLEY", "PLATE", "STONE", "STUFF", "FORGE", "MELT", "FISHINGROD", "FENCE"};   // (minecart, pressure plate, ..., anvil, ...; not the crafting table, the wings or the tools)
static int kit_wait;                                 // frames until the leftovers go once more

static u64 steve_object(Ctx *c) {                    // the Fighter behind his module accessor: the frame line's agent has both
    u64 agent = c->x[0], o = agent ? *(u64 *)(uintptr_t)(agent + 0x38) : 0;
    return o && *(u64 *)(uintptr_t)(o + 0x20) == steve ? o : 0;
}
static void kit_constants(Ctx *c) {
    if (KK.known) return;
    KK.known = true;
    KK.shield = constant(c, "FIGHTER_INSTANCE_WORK_ID_FLOAT_GUARD_SHIELD", -1);
    KK.shield_max = constant(c, "FIGHTER_INSTANCE_WORK_ID_FLOAT_GUARD_SHIELD_MAX", -1);
    KK.block = constant(c, "ITEM_KIND_PICKELOBJECT", -1);
    KK.bomb = constant(c, "ITEM_KIND_PICKELBOMB", -1);
    KK.table = constant(c, "FIGHTER_PICKEL_GENERATE_ARTICLE_TABLE", -1);
    for (int i = 0; i < 8; i++) { char n[80]; snprintf(n, sizeof n, "FIGHTER_PICKEL_GENERATE_ARTICLE_%s", kit_article[i]); KK.article[i] = constant(c, n, -1); }
}
static void kit_tools(Ctx *c) {                      // all four whole again, of the chosen material (a broken one too)
    u64 o = steve_object(c);
    if (!o || !find(f_tool_set) || !find(f_tool_full)) return;
    const int m = tool_material[S.tool];
    for (int w = 0; w < TOOLS; w++) {
        float full = callf(c, f_tool_full, w, m);
        if (!(full > 0 && full < 1000)) { say("tool %d has no durability for material %d: left alone", w, m); continue; }
        Keep k(c);
        c->x[0] = o; c->x[1] = w; c->x[2] = m;
        memset(&c->v[0], 0, 16); memcpy(&c->v[0], &full, 4);
        api->call(c, f_tool_set.at);
    }
}
static void kit_stocks(Ctx *c) {                     // the exact amounts, down as well as up
    for (int down = 1; down >= 0; down--)            // (down first: the game caps the sum)
        for (int i = 0; i < STOCKS; i++) {
            int d = kit_stock[i] - (int)callx(c, f_get_material, steve, i);
            if (down ? d < 0 : d > 0) callx(c, down ? f_sub_material : f_add_material, steve, i, (u64)abs(d));
        }
}
static void kit_set_percent(Ctx *c, u64 boma, float want) {
    float now = callf(c, f_damage, boma, 0);
    if (now == want) return;
    if (now > 0) call_with_float(c, f_heal, boma, -now);
    if (want > 0) call_with_float(c, f_add_damage, boma, want);
}
static float setup_percent(int n);                   // setups.inc
static bool free_play();                             // state.inc
static bool state_keeps(u32 id);
static float state_percent(bool foe_s);
static float kit_foe_want() {
    if (S.drill < 0 || S.drill >= ndrills) return 0;
    const Drill &d = drills[S.drill];
    if (S.state_on) return state_percent(true);
    return d.percent_by[S.tool] > 0 ? d.percent_by[S.tool] - 1 : d.setup ? setup_percent(S.drill) : d.foe ? d.foe_percent : 0;   // (kept as percent + 1: 0 is "not given")
}
static bool kit_foe_here() { return foe && ticks - foe_seen < 30; }
static void kit_foe_percent(Ctx *c) { if (kit_foe_here()) kit_set_percent(c, foe, kit_foe_want()); }
static void kit_shield(Ctx *c, u64 boma) {
    float full = KK.shield_max < 0 ? 0 : callf(c, f_kit_float, boma, (u32)KK.shield_max);
    if (KK.shield >= 0 && full > 0 && full < 200) call_with_float(c, f_kit_set_float, boma, full, (u32)KK.shield);
}

// The queue of the last 9 moves that hit, which makes a repeated move weaker: no function of the game's reaches it. It is in
// the player's entry (13.0.5): its length at +0x1be8, the newest one's place at +0x1bf0, 9 records of 0x1c bytes from +0x1c08.
// Found by comparing the entry before and after hits. Emptied only if both numbers look like that.
static int *stale_queue(int entry) {
    u64 holder = *(u64 *)(uintptr_t)0x71052b94f8ull, all = holder ? *(u64 *)(uintptr_t)holder : 0, e = all ? *(u64 *)(uintptr_t)(all + 0x20 + 8 * entry) : 0;
    int *q = e ? (int *)(uintptr_t)(e + 0x1be8) : nullptr;
    return q && q[0] >= 0 && q[0] <= 9 && !q[1] && q[2] >= 0 && q[2] < 9 && !q[3] ? q : nullptr;
}
static void kit_fresh_moves(int entry) { if (int *q = stale_queue(entry)) q[0] = q[2] = 0; }

static int kit_items(Ctx *c, bool remove) {          // Steve's own items, wherever they are: blocks out of the grid's reach, TNT
    u64 holder = *(u64 *)(uintptr_t)0x71052c4070ull, m = holder;
    if (!m) return 0;
    u64 *first = *(u64 **)(uintptr_t)(m + 0x28), *end = *(u64 **)(uintptr_t)(m + 0x30);
    u32 id[64];
    int n = 0;
    if (!first || end < first || end - first > 512) return 0;
    for (u64 *p = first; p < end && n < 64; p++) if (*p) {
        u32 i = *(u32 *)(uintptr_t)(*p + 8);
        if (i >> 28 != 4 || !(callx(c, f_active, i) & 1)) continue;
        int kind = (int)callx(c, f_kit_kind, i);
        if ((kind == KK.block || kind == KK.bomb) && !state_keeps(i)) id[n++] = i;
    }
    if (remove) for (int i = 0; i < n; i++) callx(c, f_remove_item, id[i]);   // (after the walk: this changes the list)
    return n;
}
static int kit_articles(Ctx *c, bool remove) {       // minecart, anvil, pressure plate and so on
    int n = 0;
    for (int a : KK.article) if (a >= 0 && callx(c, f_article_on, steve, (u32)a) & 1) { n++; if (remove) callx(c, f_article_off, steve, (u32)a, 0); }
    return n;
}
// The crafting table: back where it stood when the drill was picked, also when it was broken or Steve made one elsewhere.
static Fn f_article = {LB("31ArticleModule__get_article_impl") "i"}, f_article_id = {"_ZN3app8lua_bind34Article__get_battle_object_id_implEPNS_7ArticleE"};
static Fn f_accessor = {"_ZN3app16sv_battle_object15module_accessorEj"};
static Fn f_table = {PICKEL("12create_tableERNS_26BattleObjectModuleAccessorEbb")};
static struct { int drill; bool had; float x, y; int wait; } KT = {-1};
static u64 table_at(Ctx *c, float *x, float *y) {    // its module accessor, or 0
    if (KK.table < 0 || !(callx(c, f_article_on, steve, (u32)KK.table) & 1)) return 0;
    u64 a = callx(c, f_article, steve, (u32)KK.table);
    u32 id = a ? (u32)callx(c, f_article_id, a) : 0;
    if (!id || id == 0x50000000 || !(callx(c, f_active, id) & 1)) return 0;
    u64 b = callx(c, f_accessor, id);
    if (b) { *x = callf(c, f_pos_x, b); *y = callf(c, f_pos_y, b); }
    return b;
}
static void kit_table(Ctx *c) {
    float x, y;
    if (!KT.had) return;
    if (u64 b = table_at(c, &x, &y)) {
        if (fabsf(x - KT.x) < 1) KT.y = y;           // (its height was read before it had landed, right after the start of a match)
        else { vec[0] = KT.x; vec[1] = KT.y; vec[2] = vec[3] = 0; callx(c, f_set_pos, b, (u64)(uintptr_t)vec); if (verbose) say("the table goes back from %.1f to %.1f", x, KT.x); }
        KT.wait = 0;
    } else if (!KT.wait) { callx(c, f_table, steve, 0, 1); KT.wait = 60; if (verbose) say("a new table"); }   // (as the game does at the start of a match: free of charge. It comes at Steve's feet some frames later)
}
static void kit_log(Ctx *c, const char *when) {
    u64 o = steve_object(c);
    char t[300];
    int n = 0;
    for (int w = 0; w < TOOLS && o; w++) n += snprintf(t + n, sizeof t - n, " %d:%.1f", (int)(signed char)callx(c, f_tool_kind, o, w), callf(c, f_tool_wear, o, w));
    n += snprintf(t + n, sizeof t - n, " | stock");
    for (int i = 0; i < STOCKS; i++) n += snprintf(t + n, sizeof t - n, " %d", (int)callx(c, f_get_material, steve, i));
    int *q = stale_queue(0);
    snprintf(t + n, sizeof t - n, " | Steve %.1f%% opponent %.1f%% | shield %.0f %.0f | jumps %d | stale %d | items %d articles %d", callf(c, f_damage, steve, 0), foe ? callf(c, f_damage, foe, 0) : 0,
             callf(c, f_kit_float, steve, (u32)KK.shield), foe ? callf(c, f_kit_float, foe, (u32)KK.shield) : 0, K.jump_count < 0 ? -1 : (int)callx(c, f_get_int, steve, (u32)K.jump_count),
             q ? q[0] : -1, kit_items(c, false), kit_articles(c, false));
    float x = 0, y = 0;
    bool table = table_at(c, &x, &y) != 0;
    say("kit %s: tools%s | table %s %.0f %.0f", when, t, table ? "at" : "none", x, y);
}
static void kit_numbers(Ctx *c) {
    kit_tools(c); kit_stocks(c);
    kit_set_percent(c, steve, S.state_on ? state_percent(false) : 0); kit_foe_percent(c);
    kit_shield(c, steve); if (kit_foe_here()) kit_shield(c, foe);
    kit_fresh_moves(0); kit_fresh_moves(1);
}
static void kit_reset(Ctx *c) {
    kit_constants(c);
    if (verbose) kit_log(c, "before the reset");
    kit_numbers(c);
    callx(c, f_tool_drop, steve);                    // (the tool in his hand may be of the old material: the next move takes the new one)
    callx(c, f_reset_button, steve); callx(c, f_reset_trigger, steve); callx(c, f_clear_command, steve, 1);
    if (kit_foe_here()) callx(c, f_clear_command, foe, 1);
    kit_items(c, true);
    kit_wait = 10;                                   // (minecart and anvil a little later, when nobody is in or on them any more)
}
static void kit_frame(Ctx *c) {
    static int was = READY;
    if (S.drill < 0 && ticks == 60 && S.tool) {      // (Free play: the choice of an earlier session, once a match)
        kit_constants(c); kit_tools(c); callx(c, f_tool_drop, steve);
        if (verbose) kit_log(c, "for Free play");
    }
    if (S.drill < 0 || S.drill >= ndrills) { was = READY; kit_wait = 0; KT.drill = -1; return; }
    kit_constants(c);
    if (KT.drill != S.drill) { KT = {}; KT.drill = S.drill; KT.had = table_at(c, &KT.x, &KT.y) != 0; }
    if (kit_wait && (--kit_wait == 5 || !kit_wait) && S.phase == READY) { kit_items(c, true); kit_articles(c, true); if (!kit_wait) kit_table(c); }
    if (KT.wait) { float x, y; if (table_at(c, &x, &y)) kit_table(c); else KT.wait--; }
    const bool runs_on = free_play() && !drills[S.drill].setup;   // (Free play: what the players did to each other stays)
    if (S.phase == READY && !(runs_on && !settle)) { kit_set_percent(c, steve, S.state_on ? state_percent(false) : 0); kit_foe_percent(c); }   // (a late hit, the last try's or one while he walks about)
    if (S.phase == RUNNING && was != RUNNING) { if (runs_on) { kit_tools(c); kit_stocks(c); } else if (!drills[S.drill].blocks) kit_numbers(c); if (verbose) kit_log(c, "at the start of a try"); }
    static const bool wear = getenv("STEVELAB_WEAR") != nullptr;   // (tests: a result breaks every tool, takes and gives resources and hurts both)
    if (wear && S.phase == RESULT && was == RUNNING) {
        static Fn f_wear = {PICKEL("27sub_craft_weapon_durabilityERNS_7FighterENS_28FighterPickelCraftWeaponKindEf")};
        u64 o = steve_object(c);
        for (int w = 0; w < TOOLS && o; w++) call_with_float(c, f_wear, o, w == 3 ? 12.f : 500.f, w);
        callx(c, f_sub_material, steve, 0, 20); callx(c, f_add_material, steve, 4, 5); callx(c, f_add_material, steve, 6, 3);
        call_with_float(c, f_add_damage, steve, 33);
        if (foe) call_with_float(c, f_add_damage, foe, 21);
        static int turn;
        if (KK.table >= 0 && turn++ & 1) callx(c, f_article_off, steve, (u32)KK.table, 0);   // (every other time no table is left)
        kit_log(c, "worn");
    }
    was = S.phase;
}
static void save_choices();
static void kit_choose(Ctx *c, int step) {
    if (verbose) { kit_constants(c); kit_log(c, "before the choice"); }
    S.tool = (S.tool + step + TOOL_KINDS) % TOOL_KINDS;
    say("tools: %s", tool_name[S.tool]);
    save_choices();
    kit_constants(c);
    kit_tools(c); callx(c, f_tool_drop, steve);
    if (S.drill >= 0) kit_foe_percent(c);
    if (verbose) kit_log(c, "after the choice");
}
static void kit_percents(Drill &d, char *val, int line) {   // percent = wood:110, stone:100, ...
    for (char *p = strtok(val, ","); p; p = strtok(nullptr, ",")) {
        char name[16] = "";
        float v;
        int at = -1;
        if (sscanf(p, " %15[^: ] : %f", name, &v) == 2) for (int i = 0; i < TOOL_KINDS; i++) if (!_stricmp(name, tool_name[i])) at = i;
        if (at < 0 || v < 0 || v > 998) { say("line %d: percent = wood:<n>, stone:<n>, iron:<n>, gold:<n>, diamond:<n>", line); continue; }
        d.percent_by[at] = v + 1;
    }
}
