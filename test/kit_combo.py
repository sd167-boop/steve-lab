"""Does a combo connect? Many tries in one hidden game, each with its own tool material, opponent's percent and presses.
kit_combo.py <tag> <first step> <foe x> <file>      file: one try a line: material, percent, presses in absolute frames ("16 X 2; 32 B 3")
Presses count from the first frame of the up tilt when the first step is status:0x1e1 (a real tilt out of a hop), else from the first press.
Prints one line a try: every hit on the opponent as <frame>:<damage>(<his hitstun left just before>), Steve's takeoffs and landings.
"True" = the last hit came with hitstun left. Builds a copy of the mod with a log; the source is not changed."""
import os, re, shutil, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); LAB = os.path.dirname(HERE); sys.path.insert(0, HERE)
import routes_probe
from routes_lib import frames, steps
OUT = r'C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad' + '\\' + os.environ.get('LAB_LANE', 'v3_kit')
routes_probe.OUT = OUT; PROBE = routes_probe.PROBE = OUT + r'\comboprobe'
def patch(s, a, b):
    assert s.count(a) == 1, a
    return s.replace(a, b)
def build():
    os.makedirs(PROBE, exist_ok=True)
    s = open(LAB + r'\src\steve_lab.cpp', encoding='utf-8').read()
    s = patch(s, 'static void steve_frame(Ctx *c) {\n    ticks++;\n', r'''
static void combo_log(Ctx *c) {
    static int react = -2, ls = -1, lsit = -1; static float ld = 0, lh = 0;
    if (!foe) return;
    if (react == -2) react = constant(c, "FIGHTER_INSTANCE_WORK_ID_FLOAT_DAMAGE_REACTION_FRAME", -1);
    float d = callf(c, f_damage, foe, 0), h = callf(c, f_kit_float, foe, (u32)react);
    int s = (int)callx(c, f_status, steve), sit = (int)callx(c, f_situation, steve);
    if (S.phase == RUNNING) {
        if (d > ld + 0.01f) say("C %d hit %.1f %.0f %#x %.1f %.1f", S.frame + 1, d - ld, lh, (int)callx(c, f_status, foe), callf(c, f_pos_x, foe) - home_x, callf(c, f_pos_y, foe) - home_y);
        if (sit != lsit) say("C %d %s %#x %.1f", S.frame + 1, sit == K.ground ? "land" : "air", s, (callf(c, f_pos_y, steve) - home_y) / 10);
    }
    ld = d; lh = h; ls = s; lsit = sit;
}
static void steve_frame(Ctx *c) {
    ticks++;
    if (S.drill >= 0) combo_log(c);
''')
    open(PROBE + r'\steve_lab.cpp', 'w', encoding='utf-8').write(s)
    k = open(LAB + r'\src\kit.inc', encoding='utf-8').read()
    k = patch(k, 'static float kit_foe_want() {\n', '''static float kit_foe_want() {
    if (const char *e = getenv("STEVELAB_TRIES")) {   // "<material 0-4>,<percent>;...": each try's
        for (int i = 0; i < S.tries && strchr(e, ';'); i++) e = strchr(e, ';') + 1;
        float p = 0; sscanf(e, "%d,%f", &S.tool, &p); return p;
    }
''')
    k = patch(k, 'static void kit_numbers(Ctx *c) {\n', 'static void kit_numbers(Ctx *c) {\n    kit_foe_want();\n')
    open(PROBE + r'\kit.inc', 'w', encoding='utf-8').write(k)
    for f in os.listdir(LAB + r'\src'):
        if f.endswith('.inc') and f != 'kit.inc': shutil.copy(LAB + '\\src\\' + f, PROBE)
    subprocess.check_call([sys.executable, r'C:\Games\OpenSmash\ssbu-recomp\fighter_sdk\tools\build_mod.py', PROBE.replace('\\', '/') + '/steve_lab.cpp', PROBE.replace('\\', '/')], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
MAT = ['wood', 'stone', 'iron', 'gold', 'diamond']
def run(tag, first, foex, tries, length=0, gap=36, show=True):
    """tries: (material, percent, presses). Returns [(material, percent, presses, hits, takeoffs, landings)]"""
    tilt = first == 'status:0x1e1'
    seqs = []
    for m, p, t in tries:
        ev = [e.split() for e in t.split(';') if e.strip()]
        if tilt: t = '0 X+SUP 2; 2 SUP 40; 40 A 3; ' + '; '.join('%d %s %s' % (int(a) + 41, k, h) for a, k, h in ev)
        seqs.append(t)
    n = length or max(max(int(e.split()[0]) + 25 for e in t.split(';')) for t in seqs)
    fr = []
    for t in seqs: fr += frames(t, n)[:max(n, len(frames(t)))] + ['ZR'] * 2 + [''] * gap
    ini = OUT + '\\' + tag + '.ini'
    open(ini, 'w').write('[timing]\nname = x\nstep = %s, start, 0, 0, a\nstep = shield, start, 0, 230, end\nopponent = %s, 0\n' % (first, foex))
    secs = (520 + len(fr)) // 60 - 3
    print('%d tries, %d s' % (len(tries), secs), flush=True)
    lines = routes_probe.run(tag, ini, 0, secs, steps(fr), ('STEVELAB_QUICK=1', 'STEVELAB_TRIES=' + ';'.join('%d,%g' % (MAT.index(m), p) for m, p, t in tries)))
    out, i, now = [], 0, None
    for l in lines:
        if 'kit at the start of a try' in l: now = ([], [], [], l)
        elif now and l.startswith('C '):
            a = l.split()
            if a[2] == 'hit': now[0].append((int(a[1]), float(a[3]), float(a[4]), a[5], a[6], a[7]))
            else: now[1 if a[2] == 'air' else 2].append((int(a[1]), a[3], a[4]))
        elif now and re.match('GOOD|MISS', l):
            if i < len(tries):
                r = tries[i] + now[:3]; out.append(r)
                if show: print('%-8s %4g%% %-34s hits %s | air %s | land %s%s' % (r[0], r[1], r[2], ' '.join('%d:%.1f(%.0f)' % h[:3] for h in r[3]), ' '.join(str(x[0]) for x in r[4]), ' '.join('%d@%s' % (x[0], x[2]) for x in r[5]), '' if 'GOOD' in l else ' ' + l[:60]))
            i += 1; now = None
    if len(out) != len(tries): print('ONLY %d of %d tries' % (len(out), len(tries)))
    return out
if __name__ == '__main__':
    build()
    tries = []
    for l in open(sys.argv[4]):
        l = l.split('#')[0].strip()
        if l: a = l.split(',', 2); tries.append((a[0].strip(), float(a[1]), a[2].strip()))
    run(sys.argv[1], sys.argv[2], sys.argv[3], tries)
