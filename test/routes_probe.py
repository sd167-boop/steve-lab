"""ROUTES' measuring build: src/steve_lab.cpp plus a log of both fighters (the source itself is not changed).
routes_probe.py build            -> <lane>\\probe\\steve_lab.dll
routes_probe.py <tag> <ini> <drill> <seconds> "<seq>" [VAR=value ...]  -> runs it, prints the probe's lines
Probe lines: P <ticks> f<drill frame> S <status> <blocks forward> <up> | F <status> <x> <y> <percent> h<hitstun left>"""
import os, shutil, subprocess, sys, time
HERE = os.path.dirname(os.path.abspath(__file__)); LAB = os.path.dirname(HERE); GAME = r'C:\Games\OpenSmash'
sys.path.insert(0, HERE)
OUT = r'C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad\routes'; PROBE = OUT + r'\probe'
def build():
    s = open(LAB + r'\src\steve_lab.cpp', encoding='utf-8').read()
    a = 'static void steve_frame(Ctx *c) {\n    ticks++;\n'
    assert a in s
    probe = r'''
static Fn f_get_float = {LB("26WorkModule__get_float_impl") "i"};
static Fn f_motion_frame = {LB("24MotionModule__frame_impl")};
static void probe(Ctx *c) {
    static int react = -2, ls = -1, lf = -1, lsit = -1; static float ld = -1, llr = 0; static bool lh;
    if (react == -2 && foe) { say("P0 opponent kind %d", (int)callx(c, f_kind, foe)); }
    if (react == -2 && foe) react = constant(c, "FIGHTER_INSTANCE_WORK_ID_FLOAT_DAMAGE_REACTION_FRAME", -1);
    int s = (int)callx(c, f_status, steve), sit = (int)callx(c, f_situation, steve), f = foe ? (int)callx(c, f_status, foe) : 0;
    float d = foe ? callf(c, f_damage, foe, 0) : 0, h = foe && react >= 0 ? callf(c, f_get_float, foe, (u32)react) : 0, lr = callf(c, f_lr, steve);
    float g = S.grid ? S.grid : 10;
    if (s != ls || f != lf || d != ld || lr != llr || sit != lsit || (h > 0) != lh)
        say("P %llu f%d S %#x%s %.2f %.2f %s | F %#x %.1f %.1f %.1f%% h%.0f", (unsigned long long)ticks, S.phase == RUNNING ? S.frame + 1 : -1, s, sit == K.ground ? "g" : "a",
            (callf(c, f_pos_x, steve) - home_x) / g, (callf(c, f_pos_y, steve) - home_y) / g, lr < 0 ? "L" : "R", f, foe ? callf(c, f_pos_x, foe) - home_x : 0, foe ? callf(c, f_pos_y, foe) - home_y : 0, d, h);
    ls = s; lf = f; ld = d; llr = lr; lsit = sit; lh = h > 0;
}
'''
    s = s.replace(a, probe + a + '    if (S.drill >= 0) probe(c);\n')
    # STEVELAB_FOE="x,percent;x,percent;...": the opponent of each try in turn
    b = "    const Drill &d = drills[S.drill];\n    if (!d.foe || !foe || ticks - foe_seen >= 30) return;\n"
    assert b in s
    s = s.replace(b, """    Drill d = drills[S.drill];
    if (!d.foe || !foe || ticks - foe_seen >= 30) return;
    if (const char *e = getenv("STEVELAB_FOE")) {
        for (int i = 0; i < S.tries && strchr(e, ';'); i++) e = strchr(e, ';') + 1;
        sscanf(e, "%f,%f", &d.foe_x, &d.foe_percent);
    }
""")
    # STEVELAB_FRESH=<frames>: between tries Steve jabs the opponent for so long, which fills the game's list of stale moves with jabs
    b = "else if (S.phase == RESULT) { if (--S.hold <= 0) {"
    assert b in s
    s = s.replace(b, """else if (S.phase == RESULT) {
            static const int fresh = getenv("STEVELAB_FRESH") ? atoi(getenv("STEVELAB_FRESH")) : 0;
            static int left = 0;
            if (fresh && !left && S.hold == 1) { left = fresh; clear_blocks(c, home_x, home_y); place(c, steve, home_x, home_y, home_lr); }
            if (left && left % 16 == 8) place_foe(c);
            if (left && --left) S.hold = 2;
            if (--S.hold <= 0) {""")
    os.makedirs(PROBE, exist_ok=True); open(PROBE + r'\steve_lab.cpp', 'w', encoding='utf-8').write(s)
    subprocess.check_call([sys.executable, GAME + r'\ssbu-recomp\fighter_sdk\tools\build_mod.py', PROBE.replace('\\', '/') + '/steve_lab.cpp', PROBE.replace('\\', '/')])
def run(tag, ini, drill, secs, seq, extra=()):
    import labslot
    out = OUT + '\\' + tag; shutil.rmtree(out, ignore_errors=True); os.makedirs(out + r'\data'); os.makedirs(out + r'\mod')
    shutil.copytree(GAME + r'\save', out + r'\data\save', ignore=shutil.ignore_patterns('*.work.*'))
    shutil.copy(PROBE + r'\steve_lab.dll', out + r'\mod'); shutil.copy(ini, out + r'\mod\steve_lab.ini')
    MENUS = '@movie 60 @until:2500-9000/30:A/120 60:SUP/30 20:SLEFT/18 30:A 90:PLUS 100:A @untilmark:module:lua2cpp_mario:A+PLUS/40/6 @fight 520 '
    env = {k: v for k, v in os.environ.items() if not k.startswith('SSBU_')}
    env.update(SSBU_DEBUG_MATCH='p1=pickel,p2=mario,p2=human,stage=end,stock=9,items=off,hazards=off', SSBU_SEQ=MENUS + seq, SSBU_SEQ2='10',
               SSBU_SKIP_MOVIES='1', SSBU_VOLUME='0', SSBU_HEADLESS='1', SSBU_DETERMINISTIC='1', SSBU_FIXED_SEED='1', SSBU_DATA_ROOT=out + r'\data',
               SSBU_DEBUG_END=str(secs) + 's', SSBU_SPEED='0', SSBU_MODS=out + r'\mod', STEVELAB_ANYMODE='1', STEVELAB_DRILL=str(drill), STEVELAB_VERBOSE='1')
    env.update(a.split('=', 1) for a in extra)
    t = time.time()
    with open(out + r'\game.log', 'w') as f: code = labslot.launch([GAME + r'\build\ssbu.exe', labslot.DUMP, '--status', '30'], GAME, env, f, 420)
    print(tag, 'exit', code, 'after %.0f s' % (time.time() - t))
    return [l.split('steve_lab: ', 1)[1].rstrip() for l in open(out + r'\game.log', errors='replace') if 'steve_lab: ' in l] or open(out + r'\game.log', errors='replace').read()[-1500:].splitlines()
if __name__ == '__main__':
    if sys.argv[1] == 'build': build()
    else:
        for l in run(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5], sys.argv[6:]): print(l)
