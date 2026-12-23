"""Many tries in one hidden game: ledge_run.py <tag> <every n frames|0> <seq file> ...
A try file is an SSBU_SEQ sequence (player 1) with these comment lines:
  # steve = dx, dy, in|out          from the right ledge at floor height, +x outward (or: center, dx, dy, in|out)
  # foe = dx, dy, percent, stand|fall
  # foe seq = <sequence for player 2>
  # tail = <frames to watch after the last input>
Input starts at frame 20 of a try. Prints the log of the probe (ledge_probe.cpp)."""
import os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
HERE = os.path.dirname(os.path.abspath(__file__)); LAB = os.path.dirname(HERE); PY = sys.executable
LEDGE = float(os.environ.get('LEDGE_X', '80'))
OUT = r'C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad\ledge'
FIRST, LEAD = 520, 20
def length(s):
    n = 0
    for t in s.split():
        m = re.fullmatch(r'(\d+)(?::[A-Z+]+(?:/(\d+))?)?', t)
        if not m: sys.exit('step not understood: ' + t)
        n += int(m[1]) + (int(m[2] or 8) if ':' in t else 0)
    return n
def read(path):
    d = dict(steve='-25, 0, out', foe='-60, 0, 0, stand', tail='60'); d['foe seq'] = ''; seq = []
    for l in open(path, encoding='utf-8'):
        m = re.match(r'#\s*(steve|foe seq|foe|tail)\s*=\s*(.*)', l)
        if m: d[m[1]] = m[2].strip()
        seq.append(l.split('#')[0].strip())
    d['seq'] = ' '.join(s for s in seq if s)
    return d
def show(log):   # one short paragraph a try
    names = {0: 'stand', 3: 'dash', 0xa: 'squat', 0xb: 'jump', 0xc: 'jump2', 0xe: 'fall', 0x16: 'land', 0x17: 'land', 0x76: 'cliff', 0x77: 'HANG', 0x201: 'B', 0x202: 'B', 0x203: 'B', 0x204: 'Bland', 0x1fc: 'NIL'}
    line = ''
    for l in open(log, errors='replace'):
        if 'steve_lab:' not in l: continue
        l = l.split('steve_lab:')[1].strip()
        if l.startswith('TRY'):
            if line: print(line)
            line = l + ':'; seen = 0; continue
        m = re.match(r'f(\d+) (.*)', l)
        if not m or int(m[1]) < 7: continue
        f, t = int(m[1]), m[2]
        b = re.match(r'block (\w+).* x (-?\d+)\S* y (-?\d+)', t)
        s = re.match(r'(steve|FOE) status (\S+) at (\S+), (\S+) lr (..) sit (\d) (\S+)', t)
        if b: line += '' if b[1] == 'GONE' else ' | %d %s[%s,%s]' % (f, {'NEW': '+', 'GONE': '-'}[b[1]], b[2], b[3])
        elif s: line += ' | %d %s%s %s,%s%s %s' % (f, 'M:' if s[1] == 'FOE' else '', names.get(int(s[2], 16), s[2]), s[3], s[4], s[5][0], '' if s[7] == '0.0%' else s[7])
        elif t.startswith('BREAK'): line += ' | %d x[%s]' % (f, t[6:])
        elif t.startswith('wear'): line += ' | %d ~[%s]' % (f, t[5:].replace(' a frame', ''))
        elif ' OUT ' in t: line += ' | %d %s' % (f, t)
        elif t.startswith('press'): line += ' | %d p%s' % (f, t.split()[1])
        elif 'material' in t: line += ' | %d mat %s' % (f, t[9:])
    print(line)
def main():
    tag, every, files = sys.argv[1], sys.argv[2], sys.argv[3:]
    out = os.path.join(OUT, 'probe'); os.makedirs(out, exist_ok=True)
    src, dll = HERE + r'\ledge_probe.cpp', out + r'\ledge_probe.dll'
    if not os.path.exists(dll) or os.path.getmtime(dll) < os.path.getmtime(src):
        if subprocess.run([PY, r'C:\Games\OpenSmash\ssbu-recomp\fighter_sdk\tools\build_mod.py', src, out]).returncode: sys.exit(1)
    at, one, two, rows = FIRST, '', '', []
    for f in files:
        d = read(f)
        p = [x.strip() for x in d['steve'].split(',')]
        x0 = LEDGE
        if p[0] == 'center': x0 = 0; p = p[1:]
        q = [x.strip() for x in d['foe'].split(',')]
        sx = x0 + float(p[0]); fx = x0 + float(q[0])
        flr = -1 if fx > sx or fx > LEDGE else 1
        name = os.path.splitext(os.path.basename(f))[0]
        rows.append('%d %g %g %d %g %g %d %g %d %s' % (at, sx, float(p[1]), 1 if p[2] == 'out' else -1, fx, float(q[1]), flr, float(q[2]), q[3] != 'stand', name))
        a, b = length(d['seq']), length(d['foe seq'])
        n = LEAD + max(a, b) + int(d['tail'])
        one += ' %d %s %d' % (LEAD, d['seq'], n - LEAD - a); two += ' %d %s %d' % (LEAD, d['foe seq'], n - LEAD - b)
        at += n
    os.makedirs(OUT + r'\in', exist_ok=True)
    t, s = OUT + r'\in\%s.tries' % tag, OUT + r'\in\%s.seq' % tag
    open(t, 'w').write('\n'.join(rows) + '\n'); open(s, 'w').write(one)
    print('%d tries, %.1f s of fight' % (len(rows), at / 60))
    r = subprocess.run([PY, HERE + r'\run.py', tag, '-1', s, str(int(at / 60) + 2), 'SSBU_MODS=' + out, 'LEDGE_TRIES=' + t, 'LEDGE_EVERY=' + every,
                    'SSBU_SEQ2=@fight %d %s' % (FIRST, two)] + os.environ.get('LEDGE_ARGS', '').split(), capture_output=True, text=True)
    print(r.stdout.split('[')[0][:300], r.stderr[-500:]); show(os.path.join(OUT, tag, 'game.log'))
main()
