"""Did anything break? Plays the known-good presses of every drill and setup, several tries in a row in the same game,
and compares each try with test/regress_expected.txt. See test/REGRESS.md.

    python test/regress.py [folder of a copy] [options]

  --only name,name       only these (part of a clip's or drill's name is enough)
  --resets free|instant|both      the menu's reset choice (default: instant; in Free play Shield + Up taunt puts every try back)
  --tries n              tries in a row for each drill (default: 3)
  --set VAR=value        another switch for the game or the mod (as often as needed)
  --dll                  play native/steve_lab.dll as it is (default: build src/steve_lab.cpp, away from the copy)
  --write                write each drill's first try as the expected table (nothing had to be reset before it)
  --wear                 after each try the mod breaks the tools, takes and gives resources and hurts both (STEVELAB_WEAR=1): does the reset mend it all?
  --slots n              games at a time (default: 2, the most the machine may run for everyone)
  --gap n                more frames between tries, if a change makes the reset take longer
Ends with 0 when nothing broke, 1 when something did, 2 when the test itself could not run."""
import argparse, os, re, shutil, subprocess, sys, threading, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import labslot
GAME = r'C:\Games\OpenSmash'
WORK = os.path.join(r'C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad', os.environ.get('LAB_LANE', 'v3_regress'))
MENUS = '@movie 60 @until:2500-9000/30:A/120 60:SUP/30 20:SLEFT/18 30:A 90:PLUS 100:A @untilmark:module:lua2cpp_mario:A+PLUS/40/6 @fight '
MATCH = 'p1=pickel,p2=mario,p2=human,stage=end,stock=9,items=off,hazards=off,tag1=0,tag2=0'
LEAD = 520                 # frames from the start of the fight to the first press (3, 2, 1, GO and the first drill's start)
NEXT = '0:ZR+DOWN/4 20:DOWN/4 20:A/1'          # the menu: open, one down, start (Attack for one frame only: held longer, Steve attacks as a timing drill starts)
BACK = '0:ZR+UP/4'          # Free play: back to the start
SETTLE = 110               # frames for a drill to get ready after it is picked
LONGEST = 80               # game seconds a game may be planned for
SLOW_MS = 40               # drawing the setup (1920 x 1080) longer than this on average is a problem (7 to 16 now, the slowest on a battery)
KIT = re.compile(r'kit at the start of a try: (.*)')
KIT_PARTS = re.compile(r'tools [^|]*|stock [^|]*|Steve [^|]*|stale [^|]*|items [^|]*')   # (what every try has to start with; not the shield, which grows by itself, the jumps or the table's place)
WORN = re.compile(r'kit worn: ')
ERRORS = re.compile(r"the game has no|can't be|no hook|no shield|not understood|is no state|is not used here|more than \d+ (steps|drills)|No floor found|has no blocks|launch:vx|reads as|= anchor", re.I)
CRASH = re.compile(r'\[crash|unhandled|access violation|exception 0x|fatal|assert', re.I)


def length(seq):
    n = 0
    for t in seq.split():
        m = re.fullmatch(r'(\d+)(?::[A-Z+]+(?:/(\d+))?)?', t)
        if not m: sys.exit('step not understood: ' + t)
        n += int(m[1]) + (int(m[2] or 8) if ':' in t else 0)
    return n


def read_ini(path):        # name -> (its lines, is it a setup, has it an opponent)
    out, block = {}, None
    for l in open(path, encoding='utf-8-sig'):
        l = l.rstrip()
        if re.match(r'\s*\[\w+\]', l): block = [l]; blocks = out.setdefault(None, []); blocks.append(block); continue
        if block is not None and l.strip() and not l.lstrip().startswith(('#', ';')): block.append(l)
    for b in out.pop(None, []):
        keys = [(k.strip(), v.strip()) for k, _, v in (l.partition('=') for l in b[1:])]
        name = dict(keys).get('name')
        out[name] = dict(lines=[b[0]] + ['%s = %s' % (k, v) for k, v in keys if k != 'group'] + ['group = Regress'], setup='setup' in b[0].lower(), foe=dict(keys).get('opponent', ''),
                         ledge=dict(keys).get('start', '').startswith('ledge'), hangs=bool(re.match(r'ledge, *\d+, *-\d+, *in', dict(keys).get('start', ''))), ends=[k for k, _ in keys if k in ('do', 'cell')][-1:] == ['cell'])
    return out


def read_clips(copy):
    folder, clips = os.path.join(copy, 'test', 'clips'), []
    drills = read_ini(os.path.join(copy, 'native', 'steve_lab.ini'))
    for index in ('all.txt', 'setups.txt'):
        for l in open(os.path.join(folder, index), encoding='utf-8-sig'):
            l = l.split('#')[0].strip()
            if not l: continue
            p = [x.strip() for x in l.split('|')]
            if p[1] not in drills: print('MISSING  %s: no such drill in native/steve_lab.ini' % p[1]); clips.append(dict(clip=p[0], name=p[1], gone=True)); continue
            seq = ' '.join(re.sub(r'#.*', '', open(os.path.join(folder, p[2]), encoding='utf-8-sig').read()).split())
            seq = re.sub(r'^\d+', '0', seq)               # (a wait before the first press is the run's to choose)
            seq = re.sub(r'( \d+)+$', '', seq)               # (nor the wait after the last)
            sets = dict(s.split('=', 1) for s in re.findall(r'--set (\S+)', p[3] if len(p) > 3 else ''))
            clips.append(dict(clip=p[0], name=p[1], seq=seq, sets=sets, gone=False, **drills[p[1]]))
    return clips


def read_expected():       # name -> result, and name -> why its later tries may differ
    out, loose, path = {}, {}, os.path.join(HERE, 'regress_expected.txt')
    for l in open(path, encoding='utf-8') if os.path.exists(path) else ():
        p = [x.strip() for x in l.split('|')]
        if len(p) < 2 or l.startswith('#'): continue
        out[p[0]] = p[1]
        if len(p) > 2: loose[p[0]] = p[2]
    return out, loose


def frames_of(result, seq):   # the last frame a result names: how long the try took
    return max([int(n) for n in re.findall(r'\d+', result.split('blocks at')[-1].split('steps at')[-1])] + [0]) if result else length(seq) + 30


def period(c, mode, expected, gap):   # frames from one try's first press to the next one's
    hold = 50
    ready = (28 + (170 if c['hangs'] else 100 if 'recover' in c['foe'] else 50)) if c['setup'] else 60
    return max(length(c['seq']) + 20, frames_of(expected, c['seq']) + hold) + ready + gap


def plan(clips, args, expected, loose):
    """Games: lists of drills with the same switches. Within a game: the middle of the stage before the ledge (a ledge setup turns Steve,
    and the others take the way he faces), setups without an opponent before those that move it. The timing drills that hit the opponent have games of their own,
    and of the drills whose later tries may differ each wants a game in which nothing was hit or left lying about yet."""
    games = []
    for mode in ('free', 'instant') if args.resets == 'both' else (args.resets,):
        kinds = {}
        for c in clips: kinds.setdefault((c['setup'], not c['setup'] and bool(c['foe']), tuple(sorted(c['sets'].items()))), []).append(c)
        for (setup, hits, sets), some in kinds.items():
            took = {c['name']: SETTLE + 60 + args.tries * (60 * (mode == 'free') + period(c, mode, expected.get(c['name']), args.gap)) for c in some}
            parts = [[] for _ in range(max(1, -(-sum(took.values()) // (LONGEST * 60)), sum(c['name'] in loose for c in some) if hits else 0))]
            for c in sorted(some, key=lambda c: (c['name'] not in loose, -took[c['name']])):
                min(parts, key=lambda p: (sum(d['name'] in loose for d in p) if c['name'] in loose else 0, sum(took[d['name']] for d in p))).append(c)
            for part in parts:
                if part: games.append(dict(mode=mode, sets=dict(sets), clips=sorted(part, key=lambda c: (c['ledge'], bool(c['foe']), (c['name'] in loose) == setup))))
    for i, g in enumerate(games):
        steps, at = [str(LEAD)], LEAD
        for n, c in enumerate(g['clips']):
            if n: steps += [NEXT, str(SETTLE)]; at += length(NEXT) + SETTLE
            per = period(c, g['mode'], expected.get(c['name']), args.gap)
            for _ in range(args.tries):
                if g['mode'] == 'free':
                    rest = max(length(c['seq']), frames_of(expected.get(c['name']), c['seq'])) + 45 - length(c['seq'])
                    steps += [c['seq'], str(rest), BACK, str(per + 60 - rest - 4 - length(c['seq']))]; at += per + 60
                else: steps += [c['seq'], str(per - length(c['seq']))]; at += per
        g.update(number=i + 1, seq=' '.join(steps), frames=at + 30)
    return games


def play(g, mod, stamp, args):
    out = os.path.join(WORK, 'rg%s_%d' % (stamp, g['number']))
    os.makedirs(out + r'\data')
    shutil.copytree(GAME + r'\save', out + r'\data\save', ignore=shutil.ignore_patterns('*.work.*'))
    os.makedirs(out + r'\mod')
    shutil.copy(mod, out + r'\mod\steve_lab.dll')
    open(out + r'\mod\steve_lab.ini', 'w', encoding='utf-8').write('\n\n'.join('\n'.join(c['lines']) for c in g['clips']) + '\n')
    env = {k: v for k, v in os.environ.items() if not k.startswith(('SSBU_', 'STEVELAB_'))}
    env.update(SSBU_DEBUG_MATCH=MATCH, SSBU_SEQ=g.get('menus', MENUS) + g['seq'], SSBU_SEQ2='10', SSBU_SKIP_MOVIES='1', SSBU_VOLUME='0', SSBU_HEADLESS='1',
               SSBU_DETERMINISTIC='1', SSBU_FIXED_SEED='1', SSBU_DATA_ROOT=out + r'\data', SSBU_DEBUG_END=str(g['frames']), SSBU_SPEED='0', SSBU_MODS=out + r'\mod',
               STEVELAB_ANYMODE='1', STEVELAB_DRILL='0', STEVELAB_VERBOSE='2', STEVELAB_RESET=g['mode'], STEVELAB_DUMP=out + r'\no-pictures')   # (a folder that is not there: the overlay is drawn and timed, nothing is written)
    env.update(g['sets'])
    env.update(a.split('=', 1) for a in args.set)
    g['log'] = out + r'\game.log'
    try:
        with open(g['log'], 'w') as f: g['exit'] = labslot.launch([GAME + r'\build\ssbu.exe', labslot.DUMP, '--status', '30'], GAME, env, f, 1200)
    except Exception as e: g['exit'] = repr(e)
    g['ended'] = time.time()


def read_log(g):
    """Each drill's tries, in the order they were played: result, state at the start; and what the log complains about."""
    tries, states, notes, slow, now, blocks, fresh, worn = {}, {}, [], 0, None, [], None, 0
    for l in open(g['log'], errors='replace'):
        l = l.rstrip()
        if 'steve_lab:' not in l:
            if CRASH.search(l): notes.append(l[:200])
            continue
        t = l.split('steve_lab:', 1)[1].strip()
        m = re.match(r'(?:drill \d+: (.*), from |setup \d+ at tick \d+: (.*))', t)
        if m: now = m[1] or m[2]; tries.setdefault(now, []); states.setdefault(now, []); blocks, fresh = [], None; continue
        m = KIT.match(t)
        if m: fresh = ' | '.join(x.strip() for x in KIT_PARTS.findall(m[1])); continue
        if WORN.match(t): worn += 1; continue
        m = re.match(r'block (\d+) at frame (\d+)', t)
        if m: blocks.append(m[2]); continue
        m = re.match(r'setup drawn in ([\d.]+) ms on average', t)
        if m: slow = float(m[1]); continue
        m = re.match(r'(GOOD|MISS): (.*?) \| steps at(.*?) \| took off at (-?\d+), landed at (-?\d+)', t)
        if m and now is not None:
            d = next((c for c in g['clips'] if c['name'] == now), None)
            if d and d['setup']: r = '%s blocks at %s' % (m[1], ' '.join(blocks)) + ('' if m[1] == 'GOOD' else ' (%s)' % m[2])
            else: r = '%s steps at%s, off %s, landed %s' % (m[1], m[3], m[4], m[5]) + ('' if m[1] == 'GOOD' else ' (%s)' % m[2])
            tries[now].append(r); states[now].append(fresh); blocks, fresh = [], None
            continue
        if ERRORS.search(t): notes.append(t[:200])
    g.update(tries=tries, states=states, worn=worn, slow=slow, notes=list(dict.fromkeys(notes)))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('copy', nargs='?', default=os.path.dirname(HERE)); p.add_argument('--only', default='')
    p.add_argument('--resets', choices=('free', 'instant', 'both'), default='instant'); p.add_argument('--tries', type=int, default=3)
    p.add_argument('--set', action='append', default=[]); p.add_argument('--dll', action='store_true'); p.add_argument('--write', action='store_true')
    p.add_argument('--gap', type=int, default=0); p.add_argument('--wear', action='store_true'); p.add_argument('--slots', type=int, choices=(1, 2), default=2)
    args = p.parse_args()
    if args.wear: args.set.append('STEVELAB_WEAR=1')
    copy, began, stamp = os.path.abspath(args.copy), time.time(), time.strftime('%d%H%M%S')
    clips, (expected, loose) = read_clips(copy), read_expected()
    only = [o.strip().lower() for o in args.only.split(',') if o.strip()]
    if only: clips = [c for c in clips if any(o in c['clip'].lower() or o in c['name'].lower() for o in only)]
    gone, clips = [c for c in clips if c['gone']], [c for c in clips if not c['gone']]
    if not clips: print('nothing to play'); return 2
    if args.dll: mod = os.path.join(copy, 'native', 'steve_lab.dll')
    else:
        built = os.path.join(WORK, 'rg%s_build' % stamp); os.makedirs(built)
        r = subprocess.run([sys.executable, GAME + r'\ssbu-recomp\fighter_sdk\tools\build_mod.py', os.path.join(copy, 'src', 'steve_lab.cpp').replace('\\', '/'), built.replace('\\', '/')], capture_output=True, text=True)
        mod = os.path.join(built, 'steve_lab.dll')
        if r.returncode or not os.path.exists(mod): print('it does not build:\n' + (r.stdout + r.stderr)[-3000:]); return 2
    games = plan(clips, args, expected, loose)
    print('%s: %d drills, %d tries each, %d games (%s s of fight)' % (copy, len(clips), args.tries, len(games), ' + '.join(str(g['frames'] // 60) for g in games)), flush=True)
    left, guard = sorted(games, key=lambda g: -g['frames']), threading.Lock()
    def worker():
        while True:
            with guard:
                if not left: return
                g = left.pop(0)
            play(g, mod, stamp, args)
            if g['exit'] != 0 and 'steve_lab: Steve found' not in open(g['log'], errors='replace').read():   # (the port itself, on its way through the menus)
                print('game %d ended with %s before its fight began (%s): once more' % (g['number'], g['exit'], g['log']), flush=True)
                play(g, mod, stamp + 'b', args)
    slots = [threading.Thread(target=worker) for _ in range(args.slots)]
    for t in slots: t.start()
    for t in slots: t.join()

    bad, known, stateless, table, starts = len(gone), 0, 0, dict(expected), {}
    for g in games:
        read_log(g)
        print('\ngame %d (%s): %s' % (g['number'], g['mode'], g['log']))
        if g['exit'] != 0: bad += 1; print('  CRASH    the game ended with %s' % g['exit'])
        for n in g['notes']: bad += 1; print('  ERROR    ' + n)
        if args.wear and not g['worn']: bad += 1; print('  ERROR    nothing was worn: this copy does not know STEVELAB_WEAR')
        if g['slow'] > SLOW_MS: bad += 1; print('  SLOW     the setup is drawn in %.1f ms on average' % g['slow'])
        for c in g['clips']:
            got, want, states = g['tries'].get(c['name'], []), expected.get(c['name']), g['states'].get(c['name'], [])
            same = len(got) == args.tries and len(set(got)) == 1
            state = [s for s in states if s]
            if not state: stateless += 1
            for s in state: starts.setdefault(' | '.join(s.split(' | ')[:2]), set()).add(c['name'])
            drift = len(set(state)) > 1 or (state and len(state) != len(states))
            ok = same and got[0] == want and not drift
            if args.write and got: table[c['name']] = got[0]      # (the first try: nothing was there to reset yet)
            loosely = not ok and not drift and c['name'] in loose and got[:1] == [want]
            if loosely: known += 1
            elif not ok: bad += 1
            print('  %-8s %-34s %s' % ('ok' if ok else 'KNOWN' if loosely else 'NEW' if same and want is None else 'BROKEN', c['name'], got[0] if same else '%d of %d tries' % (len(got), args.tries)))
            if not ok:
                if want is not None and (not same or got[0] != want): print('           expected: %s' % want)
                if not same: [print('           try %d: %s' % (i + 1, r)) for i, r in enumerate(got)]
                if loosely: print('           ' + loose[c['name']])
                if drift: [print('           start of try %d: %s' % (i + 1, s or 'no state line')) for i, s in enumerate(states)]
    if stateless: print('\nno state line for %d of %d: what a reset puts back is not checked there' % (stateless, sum(len(g['clips']) for g in games)))
    if starts: print('\ntools and resources at the start of a try:')
    for s, names in starts.items(): print('  %s (%d drills%s)' % (s, len(names), '' if len(names) > 3 else ': ' + ', '.join(sorted(names))))
    if len(starts) > 1: bad += 1; print('  ERROR    not the same for every drill')
    slow = max(g['slow'] for g in games)
    print('drawing a setup: %s' % ('%.1f ms on average in the slowest game' % slow if slow else 'not measured'))
    if args.write:
        with open(os.path.join(HERE, 'regress_expected.txt'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('# What each drill gives with the presses in test/clips (regress.py --write). Frames count from the first press.\n# A third column: later tries in the same game differ today, and why. Take it out once they no longer do.\n')
            f.writelines('%s | %s%s\n' % (n, r, ' | ' + loose[n] if n in loose else '') for n, r in table.items())
        print('regress_expected.txt written: %d drills' % len(table))
    if known: print('%d KNOWN: their first try is right, a later one is not, as before' % known)
    print('%s after %.0f s' % ('ALL GOOD' if not bad else '%d PROBLEMS' % bad, time.time() - began))
    return 1 if bad else 0
if __name__ == '__main__': sys.exit(main())
