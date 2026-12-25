"""The combo drills with their known-good presses against fighters of other weights: which are true on whom?
    python test/combo_weights.py [fighter ...]      (the game's own names: koopa, donkey, cloud, mario, pikachu, purin)
    --only=part of a drill's name"""
import os, re, shutil, sys, threading, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import regress
COPY = os.path.dirname(HERE); TRIES = 2
ONLY = next((a[7:].lower() for a in sys.argv if a.startswith('--only=')), '')
MOD = os.path.join(regress.WORK, 'weights_%s.dll' % time.strftime('%d%H%M%S'))   # (a copy: a build meanwhile changes nothing)


def run(who, stamp):
    clips = [c for c in regress.read_clips(COPY) if not c['gone'] and not c['setup'] and c['foe'] and ONLY in c['name'].lower()]
    steps, at = [str(regress.LEAD)], regress.LEAD
    for n, c in enumerate(clips):
        if n: steps += [regress.NEXT, '110']; at += regress.length(regress.NEXT) + 110
        for _ in range(TRIES): steps += [c['seq'], '170']; at += regress.length(c['seq']) + 170
    class A: set = []
    g = dict(number=0, mode='instant', clips=clips, seq=' '.join(steps), frames=at + 30, sets={'SSBU_DEBUG_MATCH': regress.MATCH.replace('p2=mario', 'p2=' + who)})
    old = regress.MENUS
    g['menus'] = old.replace('lua2cpp_mario', 'lua2cpp_' + who)
    regress.play(g, MOD, '_w%s_%s' % (who, stamp), A)
    out, now = ['=== %s: exit %s, %s' % (who, g['exit'], g['log'])], ''
    for l in open(g['log'], errors='replace'):
        if 'steve_lab: ' not in l: continue
        t = l.split('steve_lab: ', 1)[1].rstrip()
        m = re.match(r'drill \d+: (.*), from ', t)
        if m: now = m[1]
        elif re.match('GOOD|MISS', t): out.append('  %-28s %s' % (now, t[:170]))
    print('\n'.join(out), flush=True)


if __name__ == '__main__':
    stamp, left = time.strftime('%H%M%S'), [a for a in sys.argv[1:] if not a.startswith('--')] or ['koopa', 'cloud', 'pikachu', 'purin']
    shutil.copy(os.path.join(COPY, 'native', 'steve_lab.dll'), MOD)
    def work():
        while left: run(left.pop(0), stamp)
    t = [threading.Thread(target=work) for _ in range(2)]
    [x.start() for x in t]; [x.join() for x in t]
