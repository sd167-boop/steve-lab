"""Input sequences for moving setups: move_make.py <words> ... > file.seq
fast gapped roofed brake: the recorded clip (a ! after it: go on at once; an x before it: mirrored); R L U D or Rn: taunt presses, n frames held; miss: a block out of order;
walkr walkl: walk; menu:<down presses>: pick a row; +n: wait n frames"""
import os, re, sys
C = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'record', 'clips')
NAME = dict(fast='setup-fast-wall-of-three', gapped='setup-gapped-wall', roofed='setup-roofed-wall', brake='setup-landing-brake')
gap = int(os.environ.get('GAP', '130'))
out = []
for w in sys.argv[1:]:
    m = w.lstrip('x').rstrip('!')
    if m in NAME:
        s = open(os.path.join(C, NAME[m] + '.seq')).read().split()
        if w[0] == 'x': s = [t.replace('SLEFT', '?').replace('SRIGHT', 'SLEFT').replace('?', 'SRIGHT') for t in s]
        out += s + [str(0 if w[-1] == '!' else gap)]
    elif re.fullmatch(r'[RLUD]\d*', w):
        out += ['0:%s/%s' % (dict(R='RIGHT', L='LEFT', U='UP', D='DOWN')[w[0]], w[1:] or 3), '24']
    elif w == 'miss': out += ['0:X/5', '14:Y/2', '6:B/3', str(gap + 40)]
    elif w == 'walkr': out += ['0:SRIGHT/25', '12']
    elif w == 'walkl': out += ['0:SLEFT/25', '12']
    elif w[:5] == 'menu:': out += ['0:ZR+DOWN/4', '20'] + ['0:%s/3 6' % ('DOWN' if int(w[5:]) > 0 else 'UP')] * abs(int(w[5:])) + ['10:A/4', '75']
    elif w[0] == '+': out.append(w[1:])
    else: sys.exit('what is ' + w)
print(' '.join(out))
