"""Do the scripted inputs really build setups/setups.ini? ledge_check.py <game.log of a ledge_run> [...]
Compares the blocks that appeared, in order, with the cells of each setup, and times them from Steve's first input (buttons or stick:
a sequence starts at frame 20 and the game answers at 23)."""
import os, re, sys
LAB = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
want, cur = {}, None
for l in open(os.path.join(LAB, 'setups', 'setups.ini'), encoding='utf-8'):
    if l.startswith('[setup]'): cur = {'cells': []}
    elif cur is None: continue
    elif l.startswith('start'): p = [x.strip() for x in l.split('=')[1].split(',')]; cur['col0'] = 8 if p[0] == 'ledge' else int(float(p[1]) // 10)
    elif l.startswith('cell'): cur['cells'].append(tuple(int(x) for x in l.split('=')[1].split(',')[:2]))
    elif l.startswith('# seq:'): want['ledge_' + l.split(':')[1].strip()] = cur
bad = 0
for log in sys.argv[1:]:
    name, tries = None, {}
    for l in open(log, errors='replace'):
        m = re.search(r'steve_lab: TRY \d+ (\S+)', l)
        if m:
            name = m[1] if m[1] in want else None
            if name:   # (the wait before the first input is the sequence's first number)
                seq = open(os.path.join(LAB, 'test', name + '.seq')).read().splitlines()[-1]
                tries[name] = {'press': 23 + int(re.match(r'\d+', seq)[0]), 'got': []}
        m = re.search(r'f(\d+) block NEW x (-?\d+)\S* y (-?\d+)', l)
        if m and name: tries[name]['got'].append((int(m[1]), int(m[2]) // 10, int(m[3]) // 10))
    for n, t in tries.items():
        w = want[n]; got = [(c - w['col0'], r) for _, c, r in t['got']]
        ok = got == w['cells']; bad += not ok
        print('%-18s %s  %s  last block %s frames after the first input' % (n, 'OK ' if ok else 'BAD', got, t['got'][-1][0] - t['press'] if got else '-'))
sys.exit(bad)
