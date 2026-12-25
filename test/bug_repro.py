"""Ways a player can get a setup into a bad state, played in one hidden game each (see test/REGRESS.md):
    python test/bug_repro.py [case ...] [--full] [--copy=folder]      without a case: the list; --copy: another copy's code and drills
Prints the mod's log lines of the run. A case: drills of steve_lab.ini in this order, the presses, VAR=value."""
import os, re, subprocess, sys, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import regress
MENU, CLOSE, NEXT = '0:ZR+DOWN/4', '0:B/4', regress.NEXT
COPY = os.path.abspath(next((a[7:] for a in sys.argv if a.startswith('--copy=')), os.path.dirname(HERE)))
clips = {c['name']: c for c in regress.read_clips(COPY) if not c['gone']}
seq = lambda name: clips[name]['seq']
WALL, BRAKE, STEPS, STOP, ANVIL, DROP, TNT = 'Fast wall of three', 'Landing brake', 'Two steps back', 'Stop block', 'Anvil perch over a TNT roll trap', 'Ledge drop block', 'Ledge TNT with a wall behind it'
CASES = {
    # the menu opened after the first block of a wall, closed again; then the wall as it should be played
    'menu-mid-try': ([WALL], '0:X/5 0:B/4 20 %s 40 %s 60 %s 300 0:ZR+UP/4 120 %s 300' % (MENU, CLOSE, seq(WALL), seq(WALL)), {}),
    # the menu left open for 3 s while the setup holds Steve in the air (then over the pit) and the opponent too
    'menu-in-air': ([BRAKE, STEPS, STOP], '%s 180 %s 200 %s 110 %s 180 %s 300 %s 110 %s 180 %s 300' % (MENU, CLOSE, NEXT, MENU, CLOSE, NEXT, MENU, CLOSE), {}),
    # a timing drill picked while a setup holds Steve over the pit, on the ledge, in the air
    'drill-from-air': ([STEPS, 'NIL 1 (short hop)', DROP, 'NIL 2 (full hop)', BRAKE, 'NIL 3'],
                       '%s 500 %s 110 %s 500 %s 110 %s 500' % (NEXT, NEXT, NEXT, NEXT, NEXT), {}),
    # waiting before the first press: the opponent's and Steve's time on the ledge runs out
    'wait-on-ledge': ([DROP, ANVIL], '1300 %s 1300 0:SDOWN+B/4 200' % NEXT, {}),
    # walking off before a try, then playing the presses from there
    'walk-first': ([WALL, STOP], '0:SLEFT/40 40 %s 400 0:SRIGHT/60 40 %s 400 %s 110 0:SLEFT/50 200 0:SRIGHT/90 400' % (seq(WALL), seq(WALL), NEXT), {}),
    # a setup which starts on the floor, picked while Steve hangs on the ledge
    'pick-from-ledge': ([DROP, ANVIL, STEPS], '200 %s 400 %s 400 %s 300' % (NEXT, seq(ANVIL), NEXT), {}),
    # against a computer player of level 9
    'cpu': ([WALL, ANVIL, STOP], '%s 300 %s 300 %s 110 %s 300 %s 300 %s 110 %s 300 %s 300' % (seq(WALL), seq(WALL), NEXT, seq(ANVIL), seq(ANVIL), NEXT, seq(STOP), seq(STOP)),
            {'SSBU_DEBUG_MATCH': regress.MATCH.replace('p2=human', 'p2=cpu,cpu=9')}),
    # a timing drill with an opponent close by, picked with a normal press of Attack (8 frames); then its opponent KO'd before a reset
    'pick-with-attack': (['NIL 1 (short hop)', 'Up tilt > NIL 1 > up smash', 'Up tilt > NIL 2 > up smash'],
                         '%s 20:DOWN/4 20:A/8 200 %s 20:DOWN/4 20:A/8 200 %s 330 %s 330 %s 330 %s 330' % ((MENU, MENU) + (seq('Up tilt > NIL 2 > up smash'),) * 4), {}),
}


def main():
    full = '--full' in sys.argv; names = [a for a in sys.argv[1:] if not a.startswith('--')]
    if not names: print(__doc__); [print('  ' + n) for n in CASES]; return
    built = os.path.join(regress.WORK, 'br%s_build' % time.strftime('%d%H%M%S')); os.makedirs(built)
    subprocess.run([sys.executable, regress.GAME + r'\ssbu-recomp\fighter_sdk\tools\build_mod.py', COPY.replace('\\', '/') + '/src/steve_lab.cpp', built.replace('\\', '/')], check=True, stdout=subprocess.DEVNULL)
    class A: set = []
    for n in names:
        drills, s, env = CASES[n]; env = dict(env)
        s = '%d %s' % (regress.LEAD, ' '.join(s.split()))
        g = dict(number=0, mode=env.pop('MODE', 'instant'), sets=env, clips=[clips[d] for d in drills], seq=s, frames=regress.length(s) + 30)
        regress.play(g, os.path.join(built, 'steve_lab.dll'), '_%s_%s' % (n, time.strftime('%H%M%S')), A)
        print('=== %s: exit %s, %s' % (n, g['exit'], g['log']))
        for l in open(g['log'], errors='replace'):
            if 'steve_lab:' not in l: continue
            t = l.split('steve_lab: ', 1)[1].rstrip()
            if full or not re.match(r'  Steve status|    block|setup drawn|a floor|statuses|jump squat|Steve is kind', t) : print('  ' + t[:190])
if __name__ == '__main__': main()
