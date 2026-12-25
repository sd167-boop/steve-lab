"""Percent ranges of the Combos drills per tool material: kit_sweep.py <combo> <percent,percent,...> [material,...]   (kit_combo.py runs them)
Results are added to <lane>\\sweep.json; kit_sweep.py show prints them all."""
import json, os, sys, threading
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kit_combo as K
DB = K.OUT + r'\sweep.json'
T = dict(wood=(21, 24), stone=(21, 24), iron=(22, 25), gold=(20, 23), diamond=(22, 25))
def keys(combo, m):   # The jump leaves the ground at one of two frames, by whether the up tilt hit at once or a frame later: both are tried, right() keeps the good ones
    if combo == 'nil2': return ['16 X 10; %d Y+B 3; %d SUP+A 4' % (t + 7, t + 16) for t in T[m]]
    if combo == 'nil1': return ['16 X 2; %d B 3; %d SUP+A 4' % (t + 8, t + 17) for t in T[m]]
    if combo == 'smash': return ['33 SUP+A 4']
    if combo == 'jab': return ['0 L 3; 20 SDOWN 4; 54 SRIGHT 12; 68 A 20']
def right(combo, k, hits, air, land):   # were the presses inside the drill's windows? (they are fixed, the takeoff moves by a frame or two)
    if not hits or (combo != 'jab' and hits[0][1] < 5): return False   # (the up tilt missed)
    if combo not in ('nil1', 'nil2'): return True
    e = [x.split() for x in k.split(';')]; b, u = int(e[1][0]), int(e[2][0])
    if not hits or not air or not land: return False
    lo, hi, after, up = (7, 8, 6, '2.0') if combo == 'nil2' else (7, 9, 3, '1.0')
    return lo <= b - air[0][0] <= hi and 0 <= u - land[0][0] <= after and land[0][2] == up
def load(): return json.load(open(DB)) if os.path.exists(DB) else []
def verdict(combo, hits):
    last = [h for h in hits[1:] if (h[1] < 5 if combo != 'jab' else h[1] < 7)]   # (the up smash's first hit; the jab)
    return '-' if not last else 'TRUE' if last[0][2] > 0 else 'late'
def main():
    if sys.argv[1] == 'show':
        d = load()
        for combo in ('nil2', 'nil1', 'smash', 'jab'):
            for m in K.MAT:
                r = sorted((p, verdict(c, h), h) for c, m2, p, k, h, a, l in (e for e in d if len(e) == 7) if c == combo and m2 == m and right(c, k, h, a, l))
                if r: print('%-6s %-8s %s' % (combo, m, ' '.join('%g:%s%s' % (p, v, '' if v == '-' else '(%d)' % [x for x in h[1:] if (x[1] < 5 if combo != 'jab' else x[1] < 7)][0][2]) for p, v, h in r)))
        return
    combo = sys.argv[1]; ps = [float(p) for p in sys.argv[2].split(',')]; ms = sys.argv[3].split(',') if len(sys.argv) > 3 else K.MAT
    if not os.environ.get('KIT_BUILT'): K.build()
    todo = [(m, p, k) for p in ps for m in ms for k in keys(combo, m)]
    first, x = ('grab', 8) if combo == 'jab' else ('status:0x1e1', 6)
    size = 22; tag = 's%s%d' % (combo, os.getpid() % 1000)
    for i in range(0, len(todo), size):
        out = K.run(tag, first, x, todo[i:i + size], show=True)
        d = load(); d += [(combo, m, p, k, h, a, l) for m, p, k, h, a, l in out]; json.dump(d, open(DB, 'w'))
main()
