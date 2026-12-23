"""Writes drills/routes/*.seq and index.txt from the tries below, then plays them in one match through the mod's own menu.
routes_make.py write | routes_make.py check <a|b|c|d|e>"""
import os, shutil, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import routes_lib as L, routes_probe as P
def D(t):   # keys counted from the up tilt's first frame; the tilt is a real one: a hop with up held, attack on landing
    return '0 X+SUP 2; 2 SUP 40; 40 A 3; ' + '; '.join('%d %s %s' % (int(a) + 41, k, h) for a, k, h in (e.split() for e in t.split(';')))
S = [  # slug, drill name, keys, length
 ('uptilt-nil2-upsmash', 'Up tilt > NIL 2 > up smash', D('16 X 10; 31 Y+B 3; 40 SUP+A 4'), 190),
 ('uptilt-nil1-upsmash', 'Up tilt > NIL 1 > up smash', D('16 X 2; 32 B 3; 40 SUP+A 4'), 190),
 ('uptilt-upsmash', 'Up tilt > up smash', D('32 SUP+A 4'), 180),
 ('nil1', 'NIL 1 (short hop)', '0 X 2; 16 B 3', 70),
 ('nil2', 'NIL 2 (full hop)', '0 X 5; 9 Y+B 4', 70),
 ('nil3', 'NIL 3', '0 X 5; 21 Y 2; 25 B 3', 80),
 ('nil4', 'NIL 4', '0 X 5; 21 Y 2; 43 B 3', 95),
 ('upair-nil1', 'Short hop up air > NIL 1', '0 X 2; 4 SUP+A 2; 19 B 3', 75),
 ('upair-nil3', 'Full hop up air > NIL 3', '0 X 5; 6 SUP+A 2; 21 Y 2; 25 B 3', 80),
 ('upair-upair-nil4', 'Up air > up air > NIL 4', '0 X 5; 6 SUP+A 2; 21 Y 2; 24 SUP+A 2; 43 B 3', 95),
 ('fair-nil', 'Full hop fair > fast NIL', '0 X 5; 5 SRIGHT+A 3; 38 Y 2; 42 B 3', 95),
 ('turnaround-block-cancel', 'Turnaround block cancel', '0 X 5; 9 SLEFT 3; 12 B 2; 14 SLEFT+A 3', 80),
 ('downthrow-dash-jab', 'Down throw > dash > jab', '0 L 3; 20 SDOWN 4; 54 SRIGHT 12; 68 A 20', 150),
]
def write():
    d = P.LAB + r'\drills\routes'; os.makedirs(d, exist_ok=True)
    with open(d + r'\index.txt', 'w', newline='\n') as ix:
        for slug, name, keys, n in S:
            open(d + '\\' + slug + '.seq', 'w', newline='\n').write(L.steps(L.frames(keys, n)) + '\n'); ix.write('%s\t%s\t%d\n' % (slug, name, n))
def drills():
    t = open(P.LAB + r'\native\steve_lab.ini').read().split('\n[blocks]\n')[0] + open(P.LAB + r'\drills\routes.ini').read()
    return {b.split('name = ')[1].split('\n')[0].strip(): '[timing]\n' + b for b in t.split('[timing]\n')[1:]}
def check(tag, some):
    dr = drills(); ini = P.OUT + '\\' + tag + '.ini'; open(ini, 'w').write('\n'.join(dr[s[1]] for s in some))
    seq = ' 120 0:ZR+DOWN/4 30:SDOWN/4 30:A/4 60 '.join(open(P.LAB + r'\drills\routes\%s.seq' % s[0]).read().strip() for s in some)
    secs = (520 + sum(s[3] + 252 for s in some)) // 60 - 1
    for l in P.run(tag, ini, 0, secs, seq):
        if l.startswith(('GOOD', 'MISS', 'drill ')) or ('| F ' in l and ' f-1 ' not in l and some[0][0][:6] in ('uptilt', 'downth')): print(l)
if __name__ == '__main__':
    write()
    if sys.argv[1] == 'check': check('v' + sys.argv[2], S[:3] if sys.argv[2] == 'a' else S[1:2] if sys.argv[2] == 'd' else S[12:] if sys.argv[2] == 'e' else S[3:8] if sys.argv[2] == 'b' else S[8:12])
