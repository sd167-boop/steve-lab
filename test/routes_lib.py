"""Tries written with absolute frames: "0 X 2; 5 SUP+A 3" = jump held frames 0-1, up+attack held frames 5-7."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import routes_probe
def frames(t, length=0):
    ev = [e.split() for e in t.split(';') if e.strip()]
    n = max([int(a) + int(h) for a, k, h in ev] + [length]); f = [set() for _ in range(n)]
    for a, k, h in ev:
        for i in range(int(a), int(a) + int(h)): f[i] |= set(k.split('+'))
    return ['+'.join(sorted(x)) for x in f]
def steps(fr):
    out, wait, i = [], 0, 0
    while i < len(fr):
        j = i
        while j < len(fr) and fr[j] == fr[i]: j += 1
        if fr[i]: out.append('%d:%s/%d' % (wait, fr[i], j - i)); wait = 0
        else: wait += j - i
        i = j
    if wait: out.append(str(wait))
    return ' '.join(out)
def tries(ts, length=120, gap=40, end='ZR', jabs=0):
    """every try: its keys, at <length> an end key, then a gap for the scene to be put back"""
    fr = []
    for t in ts:
        f = frames(t, length)
        if end: f += [end] * 2
        fr += f + ([''] * 8 + ['A'] * jabs if jabs else []) + [''] * (gap - (jabs + 8 if jabs else 0))
    return steps(fr)
def explore(tag, first, foe, ts, length=120, extra=()):
    """a drill that starts with <first> and ends with a grab press; prints the probe per try"""
    ini = routes_probe.OUT + '\\' + tag + '.ini'; os.makedirs(routes_probe.OUT, exist_ok=True)
    open(ini, 'w').write('[timing]\nname = x\nstep = %s, start, 0, 0, a\nstep = shield, start, 0, 230, end\nopponent = %s\n' % (first, foe))
    secs = (520 + len(ts) * (length + 42)) // 60 - 6
    lines = routes_probe.run(tag, ini, 0, secs, tries(ts, length), ('STEVELAB_QUICK=1',) + tuple(extra))
    n = 0
    for l in lines:
        if 'scene reset' in l: print('=== try', n, ts[n] if n < len(ts) else ''); n += 1
        elif l.startswith('P ') or 'no ' in l[:16]: print(l)
    return lines
def short(lines, ts, foe=False):
    """one line per try: <drill frame>:<Steve's status>@<height>, with foe also [status percent hitstun-left] when it changes"""
    n = -1; row = []; lf = None
    def out():
        if n >= 0: print('%2d %-44s %s' % (n, ts[n] if n < len(ts) else '', ' '.join(row)))
    for l in lines:
        if 'scene reset' in l: out(); n += 1; row = []; lf = None; ls = None
        elif l.startswith('P ') and n >= 0:
            a, b = l.split(' | F '); a = a.split(); b = b.split()
            if a[2] == 'f-1': continue
            if (a[4], a[5] if foe else 0) != ls or not foe:
                row.append('%s:%s@%s%s' % (a[2][1:], a[4][2:], a[6], '' if not foe else ',%s%s' % (a[5], a[7]))); ls = (a[4], a[5] if foe else 0)
            if foe and (b[0], b[3], b[4] == 'h0') != lf:
                row.append('[%s:%s %s,%s %s %s]' % (a[2][1:], b[0][2:], b[1], b[2], b[3], b[4])); lf = (b[0], b[3], b[4] == 'h0')
        elif 'MISS' in l or 'GOOD' in l: row.append('| ' + l.split(' | ')[0])
    out()
def sweep(tag, first, foe, ts, length=120, extra=(), show=False, gap=40, jabs=0):
    ini = routes_probe.OUT + '\\' + tag + '.ini'
    open(ini, 'w').write('[timing]\nname = x\nstep = %s, start, 0, 0, a\nstep = shield, start, 0, 230, end\nopponent = %s\n' % (first, foe))
    secs = (520 + len(ts) * (length + gap + 2)) // 60 - 7
    short(routes_probe.run(tag, ini, 0, secs, tries(ts, length, gap, jabs=jabs), ('STEVELAB_QUICK=1',) + tuple(extra)), ts, show)

def combo(tag, first, ts, length=120, extra=(), fresh=150):
    """ts: (foe x, foe percent, keys)"""
    sweep(tag, first, '60, 0', ['%s | %s' % (0, 0)] and [t[2] for t in ts], length, ('STEVELAB_FOE=' + ';'.join('%s,%s' % t[:2] for t in ts),) + tuple(extra) + (('STEVELAB_FRESH=%d' % fresh,) if fresh else ()), True, fresh + 60, max(0, fresh - 12))
TILT = '0 X+SUP 2; 2 SUP 45; 40 A 3; '   # a real up tilt from standing: hop with up held, tilt on landing (tilt = try frame 41)
