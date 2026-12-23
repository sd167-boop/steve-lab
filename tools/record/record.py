"""Record a Steve Lab tutorial clip: the real game, played by a script, with the overlay on it.

    python tools/record/record.py <drill number> <seq file> <out.mp4> [options]
    python tools/record/record.py --batch <index file> <out folder> [--only name,name] [options]

  --clip <file>     the clip's words (default: the seq file's name with .txt, if there is one). See CLIP below.
  --ini <file>      another drill list than native/steve_lab.ini
  --set VAR=value   another switch for the game or the mod (as often as needed), e.g. --set STEVELAB_OFF=20
  --allow-miss      a try the mod does not call GOOD is an error; this makes it a warning
  --marks           a cross where the mod says Steve's feet are (to check that picture and overlay belong together)
  --keep            keep the raw frames (6 MB each) for another cut:
  --reuse           cut again from kept frames, without a run of the game

CLIP: key = value lines, all optional, # for comments:
  title = NIL 2                    (default: the seq file's name)
  subtitle = One line.             (under the title, and beside the inputs at full speed)
  label B = Special                (what a key is called: A B X Y L R ZL ZR SLEFT SRIGHT SUP SDOWN UP DOWN LEFT RIGHT)
  at 9 = Double jump + Block       (the caption at frame 9 of the slow part, instead of the one made from the keys;
                                    also at a frame without a key, e.g. the landing. An empty one: no stop there)
  first = 1                        (which press of the sequence is the first of the clip; frame 0 is its first frame)
  presses = 2                      (how many presses to show, for a file with more than one try)
  end = 90                         (the clip's last frame; default: 75 after the last key, or just before the scene resets)
  slow_end = 40                    (the slow part's last frame; default: 30 after the last key or caption)
  poster = 20                      (the poster's frame; default: 6 after the try is graded)
  bar = right                      (where Steve Lab's own panel goes: left, middle, right; default: the first of middle, right,
                                    left that Steve never gets behind)
  spot = left                      (a setup's own panel: where the mod itself puts it, left, middle or right)
  fit = 1                          (the whole picture, smaller, above the strip: for play under the stage)
  speed = 25                       (of the slow part, in percent: 50, 25, 20 or 10)

INDEX: one clip a line, its fields split by | (or tabs, or commas): the name, the drill, the seq file, and options for this clip,
  e.g.  nil2 | 1 | nil2.seq | --quality 60     Paths count from the index file's folder. The order does not matter: the seq file
  is the field that ends in .seq, options start with --, the drill is a number or a drill's name in the ini; without a name
  the clip is called as its seq file.
The drill can be given by its name on the command line too.
Frames are counted from the clip's first press, as on Steve Lab's bar. The video is silent.
"""
import argparse, glob, hashlib, os, re, shutil, statistics, subprocess, sys, time
HERE = os.path.dirname(os.path.abspath(__file__)); LAB = os.path.dirname(os.path.dirname(HERE)); GAME = r'C:\Games\OpenSmash'
sys.path.insert(0, os.path.join(LAB, 'test'))
import labslot
WORK = os.path.join(r'C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad', os.environ.get('LAB_LANE', os.path.basename(LAB)), 'rec')
MENUS = '@movie 60 @until:2500-9000/30:A/120 60:SUP/30 20:SLEFT/18 30:A 90:PLUS 100:A @untilmark:module:lua2cpp_mario:A+PLUS/40/6 @fight '
LEAD = 520        # frames of the fight before the sequence starts (the entrance, the drill's own start, a moment of rest)
TITLE = 130       # frames of the title, taken from the rest before the first press
RUNUP = 24        # frames before the first press in the full speed parts
SHIFT = 214       # Steve's frame count minus the runtime's fight frame, about: only to choose which frames to save (the pairing is measured)
MARGIN = 12
LAG = 1           # a picture drawn in logic frame n shows the fighters as frame n - 1 read them (seen with --marks: with 0, Steve leaves the ground a frame after his mark)
FREE_GB, RAW_GB = 100, 15
FRAME_BYTES = 1920 * 1080 * 3 + 54
LABELS = dict(A='Attack', B='Block', X='Jump', Y='Jump', L='Grab', R='Grab', ZL='Shield', ZR='Shield', SLEFT='Stick left', SRIGHT='Stick right', SUP='Stick up',
              SDOWN='Stick down', UP='Up taunt', DOWN='Down taunt', LEFT='Left taunt', RIGHT='Right taunt', PLUS='Plus', MINUS='Minus')
COLOURS = {'Jump': '78c8ff', 'Block': 'fac448', 'Special': 'fac448', 'Attack': 'ff7a6b', 'Shield': 'b79cff', 'Grab': 'ff9ed8'}
STICK = '8fe0a0'
BITS = dict(A=0, B=1, X=2, Y=2, ZL=3, ZR=3)     # the mod's button bits, to find the first press


class Fail(Exception):
    pass


# ---- what is played ------------------------------------------------------------------------------------

def presses_of(text):
    """The sequence as [(first frame, frames held, [keys])], counted from its start."""
    t, out = 0, []
    for step in re.sub(r'#.*', '', text).split():
        m = re.fullmatch(r'(\d+)(?::([A-Za-z+]+)(?:/(\d+))?)?', step)
        if not m:
            raise Fail('the sequence has a step the recorder does not know: %s' % step)
        t += int(m[1])
        if m[2]:
            hold = int(m[3] or 8)
            out.append((t, hold, m[2].upper().split('+')))
            t += hold
    if not out:
        raise Fail('the sequence presses nothing')
    return out


def read_clip(path):
    clip = dict(at={}, label={})
    for line in open(path, encoding='utf-8-sig') if path else ():
        line = line.split('#')[0].strip()
        if not line:
            continue
        key, eq, val = (x.strip() for x in line.partition('='))
        if not eq:
            raise Fail('%s: not understood: %s' % (path, line))
        if key.startswith('at '): clip['at'][int(key[3:])] = val
        elif key.startswith('label '): clip['label'][key[6:].strip().upper()] = val
        elif key in ('title', 'subtitle'): clip[key] = val
        elif key in ('bar', 'spot') and val in BARS: clip[key] = val
        elif key in ('first', 'presses', 'end', 'slow_end', 'poster', 'speed', 'fit'): clip[key] = int(val)
        else: raise Fail('%s: %s is not used here' % (path, key))
    return clip


class Clip:
    def __init__(self, seq, clip_path):
        c = read_clip(clip_path)
        self.text = open(seq, encoding='utf-8-sig').read()
        every = presses_of(self.text)
        first = c.get('first', 1) - 1
        shown = every[first:first + c['presses']] if 'presses' in c else every[first:]
        if not shown:
            raise Fail('the clip starts after the last press')
        self.zero = shown[0][0]                                    # (frames from the sequence's start)
        self.first_key = shown[0][2]
        names = dict(LABELS, **c['label'])
        self.rows, self.holds = [], []                             # labels; (row, first frame, frames)
        by_frame = {}
        for start, hold, keys in shown:
            f = start - self.zero
            for label in dict.fromkeys(names.get(k, k) for k in keys):
                if label not in self.rows: self.rows.append(label)
                self.holds.append((self.rows.index(label), f, hold))
                by_frame.setdefault(f, []).append((label, hold))
        self.last_key = max(f + n for _, f, n in self.holds)
        self.caps = {}
        for f, got in by_frame.items():
            what = ' + '.join(l for l, _ in got)
            self.caps[f] = what + (' together' if len(got) > 1 else ', held %d frames' % got[0][1])
        self.caps.update(c['at'])
        self.caps = {f: t for f, t in sorted(self.caps.items()) if t}
        self.title = c.get('title', os.path.splitext(os.path.basename(seq))[0].replace('_', ' '))
        self.subtitle = c.get('subtitle', '')
        self.speed = c.get('speed', 25)
        if self.speed not in (50, 25, 20, 10): raise Fail('speed is 50, 25, 20 or 10')
        self.end_given = 'end' in c
        self.end = c.get('end', self.last_key + 75)
        self.slow_end = c.get('slow_end', max([self.last_key] + list(self.caps)) + 30)
        self.poster = c.get('poster')
        self.bar = 'middle' if 'spot' in c else c.get('bar')
        self.spot = dict(middle='0', left='1', right='2')[c.get('spot', 'middle')]
        self.fit = c.get('fit')


# ---- the run -------------------------------------------------------------------------------------------

def run_game(tag, drill, clip, args):
    if b'STEVELAB_DUMP_ALL' not in open(LAB + r'\native\steve_lab.dll', 'rb').read():
        raise Fail('native\\steve_lab.dll is older than the recorder: build it again (NOTES.md, Build and test)')
    out = os.path.join(WORK, tag)
    shutil.rmtree(out, ignore_errors=True)
    for d in ('data', 'hud', 'cap'): os.makedirs(os.path.join(out, d))
    shutil.copytree(GAME + r'\save', out + r'\data\save', ignore=shutil.ignore_patterns('*.work.*'))
    shutil.copytree(LAB + r'\native', out + r'\mod')
    if args.ini: shutil.copy(args.ini, out + r'\mod\steve_lab.ini')
    press = LEAD + 3 + clip.zero                                   # (Steve's frame of the first press, as measured)
    lo, hi = press - TITLE - RUNUP - SHIFT - MARGIN, press + clip.end - SHIFT + MARGIN
    need, free = (hi - lo + 1) * FRAME_BYTES / 1e9, shutil.disk_usage(WORK).free / 1e9
    if need > RAW_GB: raise Fail('%d frames are %.0f GB of raw pictures, over %d: shorten the clip (end = ...)' % (hi - lo + 1, need, RAW_GB))
    if free - need < FREE_GB: raise Fail('%.0f GB are free and the run needs %.1f: less than %d GB would be left' % (free, need, FREE_GB))
    env = {k: v for k, v in os.environ.items() if not k.startswith(('SSBU_', 'STEVELAB_'))}
    env.update(SSBU_DEBUG_MATCH='p1=pickel,p2=mario,p2=human,stage=end,stock=9,items=off,hazards=off,tag1=0,tag2=0', SSBU_SEQ=MENUS + '%d ' % LEAD + clip.text,
               SSBU_SEQ2='10', SSBU_SKIP_MOVIES='1', SSBU_VOLUME='0', SSBU_HEADLESS='1', SSBU_DETERMINISTIC='1', SSBU_FIXED_SEED='1', SSBU_DATA_ROOT=out + r'\data',
               SSBU_DEBUG_END=str(hi + 8), SSBU_SPEED='0', SSBU_MODS=out + r'\mod', STEVELAB_ANYMODE='1', STEVELAB_DRILL=str(drill), STEVELAB_VERBOSE='1',
               STEVELAB_DUMP=out + r'\hud', STEVELAB_DUMP_ALL='1', SSBU_RENDERER='d3d11', SSBU_CAPTURE=out + r'\cap', SSBU_CAPTURE_EVERY='0',
               SSBU_CAPTURE_MAX=str(hi - lo + 50), SSBU_CAPTURE_FROM=str(lo), SSBU_CAPTURE_TO=str(hi), SSBU_LAT_TRACE=out + r'\lat.txt', SSBU_FIGHT_HASH=out + r'\hash.txt')
    env['STEVELAB_BAR'] = clip.spot
    env.update(a.split('=', 1) for a in args.set)
    with open(out + r'\game.log', 'w') as f:
        code = labslot.launch([GAME + r'\build\ssbu.exe', labslot.DUMP, '--status', '30'], GAME, env, f, 540)
    if code: raise Fail('the game ended with %s: see %s' % (code, out + r'\game.log'))
    return out


def vote(pairs):
    votes = {}
    for d in pairs: votes[d] = votes.get(d, 0) + 1
    return max(votes.items(), key=lambda v: v[1]) if votes else (None, 0)


def pair(out, clip):
    """Which picture shows which of Steve's frames. The runtime's own trace counts the game's logic frames: it says at which
    one Steve's status changed (so does ticks.txt, in Steve's frames) and which one each picture shown was drawn in."""
    ticks = {}
    for line in open(out + r'\hud\ticks.txt'):
        p = line.split()
        ticks[int(p[0])] = dict(phase=int(p[1]), frame=int(p[2]), buttons=int(p[3]), x=float(p[4]), y=float(p[5]), drill=int(p[6]), status=int(p[7]))
    log = open(out + r'\game.log', errors='replace').read()
    changes = {}
    for t in ticks:
        if t - 1 in ticks and ticks[t]['status'] != ticks[t - 1]['status']: changes.setdefault(ticks[t]['status'], []).append(t)
    logic, shown = [], []
    for line in open(out + r'\lat.txt'):
        p = line.split()
        if p[0] == 'C': logic.append((int(p[2]), int(p[3])))
        elif p[0] == 'S' and int(p[4]) > 0 and p[7] == '1': shown.append(int(p[6]) - int(p[4]))
    game, sure = vote(at - t for at, status in logic for t in changes.get(status, ()))
    if sure < 3: raise Fail('the status changes of the two logs do not line up (%d do)' % sure)
    pic = int(statistics.median(shown))
    odd = sum(d != pic for d in shown)
    pictures = {int(f) + pic - game - LAG: os.path.join(out, 'cap', n) for n, f in re.findall(r'\[capture\] (frame_\d+\.bmp) at fight frame (\d+)', log)}
    print('pairing: Steve\'s frame = picture\'s fight frame %+d (%d status changes agree; %d of %d pictures shown are traced to exactly that)'
          % (pic - game - LAG, sure, len(shown) - odd, len(shown)))
    press = LEAD + 3 + clip.zero
    bits = {BITS[k] for k in clip.first_key if k in BITS}
    if bits:
        seen = [t for t in range(press - 20, press + 20) if t in ticks and t - 1 in ticks and
                any(ticks[t]['buttons'] >> b & 1 and not ticks[t - 1]['buttons'] >> b & 1 for b in bits)]
        if not seen: raise Fail('the first press was not seen by the mod near Steve\'s frame %d' % press)
        press = min(seen, key=lambda t: abs(t - press))
    print('first press at Steve\'s frame %d' % press)
    return ticks, pictures, press, log


# ---- the cut -------------------------------------------------------------------------------------------

def tool():
    src = os.path.join(HERE, 'vidtool.cpp')
    exe = os.path.join(WORK, '_vidtool', hashlib.sha1(open(src, 'rb').read()).hexdigest()[:12] + '.exe')
    if not os.path.exists(exe):
        os.makedirs(os.path.dirname(exe), exist_ok=True)
        where = os.path.join(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'), r'Microsoft Visual Studio\Installer\vswhere.exe')
        vs = subprocess.run([where, '-products', '*', '-latest', '-property', 'installationPath'], capture_output=True, text=True).stdout.strip()
        bat = exe[:-4] + '.bat'
        open(bat, 'w').write('@call "%s\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\n@cl /nologo /std:c++17 /O2 /EHsc /W3 "%s" /Fo"%s.obj" /Fe"%s"\n' % (vs, src, exe[:-4], exe))
        r = subprocess.run(['cmd', '/c', bat], capture_output=True, text=True)
        if not os.path.exists(exe): raise Fail('vidtool does not build:\n' + r.stdout + r.stderr)
    return exe


TOP = 850                                   # the strip under the picture covers only the game's own percent display
X0, X1 = 282, 1190                          # the inputs' time line
BARS = dict(middle=0, right=385, left=-385)  # Steve Lab's panel, moved this far (it is 1100 wide in the middle, down to about y 210)
INK, DIM, GREEN = 'fff4f4f2', 'ffaab0aa', 'ff78d660'


def strip(clip, frame, tag, caption):
    """The input display: a row a key, its holds on a time line, lit while it is down; the words on the right."""
    p = ['R 0 %d 1920 %d 0 ff12151a' % (TOP, 1080 - TOP), 'R 0 %d 1920 4 0 %s' % (TOP, GREEN)]
    total, page = clip.last_key + 12, 75
    lo = 0
    if total > page: lo = max(0, min(total - page, frame - 45))
    n = max(45, min(page, total))
    cell = (X1 - X0) / n
    row = min(72, 176 / len(clip.rows))
    top = TOP + 14 + (176 - row * len(clip.rows)) / 2
    at = lambda f: X0 + (f - lo) * cell
    for i, label in enumerate(clip.rows):
        y, h = top + i * row, row - 6
        col = COLOURS.get(label, STICK)
        down = any(r == i and f <= frame < f + k for r, f, k in clip.holds)
        size = min(38, h * .72, 38 * 11 / max(11, len(label)))
        p.append('R 24 %.1f 240 %.1f 12 %s' % (y, h, 'ff' + col if down else 'ff2a2f38'))
        p.append('T 144 %.1f %.1f 1 1 %s %s' % (y + h / 2 - size * .68, size, 'ff12151a' if down else INK, label))
        p.append('R %d %.1f %d %.1f 8 ff20242c' % (X0, y, X1 - X0, h))
        for r, f, k in clip.holds:
            a, b = max(at(f), X0), min(at(f + k), X1)
            if r != i or b <= a: continue
            p.append('R %.1f %.1f %.1f %.1f 8 %s' % (a, y, b - a - 1, h, ('ff' if frame >= f else '78') + col))
            s = min(32, h * .62)
            for text, big in (('hold %d' % k, s), ('hold %d' % k, 24), (str(k), s)):
                if big <= s and b - a >= big * .56 * len(text) + 8: p.append('T %.1f %.1f %.1f 1 1 ff12151a %s' % ((a + b) / 2, y + h / 2 - big * .68, big, text)); break
    y = top + row * len(clip.rows)
    for f in range(lo - lo % 10, lo + n + 1, 10):
        if f >= lo and at(f) < X1 - 20: p.append('T %.1f %.1f 25 1 0 %s %d' % (at(f) + cell / 2, 1080 - 36, DIM, f))
    p.append('T 144 %d 25 1 0 %s frame' % (1080 - 36, DIM))
    if lo <= frame < lo + n: p.append('R %.1f %.1f 4 %.1f 0 ffffffff' % (at(frame) + cell / 2 - 2, top - 4, y - top + 4))
    p.append('T 1226 %d 32 0 1 %s %s' % (TOP + 16, GREEN if 'Slow' in tag else DIM, tag))
    if frame >= 0: p.append('T 1896 %d 32 2 1 %s Frame %d' % (TOP + 16, INK, frame))
    size = 46 if len(caption) <= 52 else 38 if len(caption) <= 80 else 32
    p.append('C 1226 %d 672 %d 1 %s %s' % (TOP + 64, size, INK, caption))
    return p


def cut(out, mp4, clip, args):
    ticks, pictures, press, log = pair(out, clip)
    reset = next((t for t in range(press + 1, press + clip.end + 1) if t in ticks and ticks[t - 1]['phase'] == 2 and ticks[t]['phase'] == 0), None)
    end = clip.end
    if reset and not clip.end_given: end = min(end, reset - 1 - press)
    slow_end = min(clip.slow_end, end)
    lost = [t for t in range(press - TITLE - RUNUP, press + end + 1) if t not in pictures or not os.path.exists(pictures[t]) or t not in ticks]
    if lost: raise Fail('%d frames of the span were not saved (first: %d after the press)' % (len(lost), lost[0] - press))
    low = max((ticks[t]['y'], t - press) for t in range(press, press + end + 1))
    if low[0] > TOP and not clip.fit: print('warning: Steve\'s feet are under the strip at frame %d (y %.0f of %d)' % (low[1], low[0], TOP))
    def hidden(bar):   # frames with Steve behind the panel (he is about 200 wide and 250 high on the picture)
        x0, x1 = 410 + BARS[bar] - 100, 1510 + BARS[bar] + 100
        return sum(x0 < ticks[t]['x'] < x1 and -50 < ticks[t]['y'] and ticks[t]['y'] - 250 < 210 for t in range(press - RUNUP, press + end + 1))
    bar = clip.bar or min(BARS, key=hidden)
    print('Steve Lab\'s panel: %s; %s' % (bar, 'Steve is behind it for about %d frames' % hidden(bar) if hidden(bar) else 'Steve is never behind it'))
    grades = re.findall(r'steve_lab: ((?:GOOD|MISS): .*)', log)
    graded = next((t for t in range(press, press + end + 1) if ticks[t]['phase'] == 2), None)
    print('graded: %s' % (grades[0] if grades else 'nothing'))
    if not args.allow_miss and int(args.drill) >= 0 and (not grades or any(g.startswith('MISS') for g in grades)): raise Fail('the try was not GOOD (--allow-miss takes it all the same)')

    plan = ['out ' + mp4, 'size 1920 1080 60 %d' % args.quality]
    shown = 0
    def picture(frame):
        t = press + frame
        p = ['G ' + pictures[t], r'O %d %s\hud\hud_%05d.rle' % (BARS[bar], out, t)]
        if args.marks: p += ['R %.1f %.1f 60 3 0 ffff00ff' % (ticks[t]['x'] - 30, ticks[t]['y'] - 1), 'R %.1f %.1f 3 60 0 ffff00ff' % (ticks[t]['x'] - 1, ticks[t]['y'] - 30)]
        if clip.fit: p.append('Z %d' % TOP)
        return p
    def show(frame, count, tag, caption, extra=()):
        nonlocal shown
        plan.extend(picture(frame) + strip(clip, frame, tag, caption) + list(extra) + ['E %d' % count])
        shown += count
    parts = []
    for f in range(-TITLE - RUNUP, -RUNUP):
        left = -RUNUP - f
        fade = min(1, left / 15)
        size = min(150, 1700 / max(1, len(clip.title)) * 1.75)
        a = lambda v: '%02x' % int(v * fade)
        show(f, 1, 'Coming up', clip.subtitle, [
            'R 0 0 1920 %d 0 %s0a0c10' % (TOP, a(190)), 'T 960 250 44 1 1 %s78d660 Steve Lab' % a(255), 'T 960 %.0f %.0f 1 1 %sf4f4f2 %s' % (400 - size / 2, size, a(255), clip.title),
            'T 960 540 %d 1 0 %sdcdfda %s' % (min(56, 3200 / max(1, len(clip.subtitle))), a(255), clip.subtitle)])
    parts.append(('title', 0))
    full = 'Full speed'
    parts.append(('full speed', shown))
    for f in range(-RUNUP, end + 1): show(f, 1, full, clip.subtitle)
    parts.append(('slow', shown))
    cap = ''
    for f in range(-8, slow_end + 1):
        hold = 100 // clip.speed
        if f in clip.caps:
            cap = 'Frame %d: %s' % (f, clip.caps[f])
            hold += int(55 + 1.6 * len(cap))
        show(f, hold, 'Slow motion, %d%%' % clip.speed, cap)
    show(slow_end, 30, 'Slow motion, %d%%' % clip.speed, cap)
    parts.append(('full speed again', shown))
    for f in range(-RUNUP, end + 1): show(f, 1, full, clip.subtitle)
    show(end, 30, full, clip.subtitle)
    f = clip.poster if clip.poster is not None else min(end, (graded - press + 6) if graded else slow_end)
    size = min(110, 1800 / max(1, len(clip.title)) * 1.75)
    poster = os.path.splitext(mp4)[0] + '.png'
    plan += picture(f) + ['R 0 %d 1920 %d 0 ff12151a' % (TOP, 1080 - TOP), 'R 0 %d 1920 4 0 %s' % (TOP, GREEN), 'T 960 %.0f %.0f 1 1 %s %s' % (TOP + 70 - size * .55, size, INK, clip.title),
                          'T 960 %d %d 1 0 %s %s' % (TOP + 155, min(46, 3200 / max(1, len(clip.subtitle))), DIM, clip.subtitle), 'P ' + poster]
    path = os.path.join(out, 'plan.txt')
    open(path, 'w', encoding='utf-8').write('\n'.join(plan) + '\n')
    os.makedirs(os.path.dirname(mp4), exist_ok=True)
    r = subprocess.run([tool(), 'render', path], capture_output=True, text=True)
    if r.returncode: raise Fail(r.stdout + r.stderr)
    print(r.stdout.strip() + '; parts start at ' + ', '.join('%s %.2f s' % (n, s / 60) for n, s in parts))
    return shown


def record(drill, seq, mp4, args):
    t0 = time.time()
    seq, mp4 = os.path.abspath(seq), os.path.abspath(mp4)
    args.drill = drill = drill_number(str(drill), args.ini)
    if drill is None: raise Fail('no drill of that name in the ini')
    words = args.clip or os.path.splitext(seq)[0] + '.txt'
    clip = Clip(seq, words if os.path.exists(words) else None)
    tag = re.sub(r'\W+', '_', os.path.splitext(os.path.basename(mp4))[0])
    os.makedirs(WORK, exist_ok=True)
    out = os.path.join(WORK, tag)
    done = False
    try:
        if not args.reuse: out = run_game(tag, drill, clip, args)
        raw = sum(os.path.getsize(f) for d in ('cap', 'hud') for f in glob.glob(os.path.join(out, d, '*')))
        t1 = time.time()
        shown = cut(out, mp4, clip, args)
        done = True
    finally:
        if not args.keep and not args.reuse:                       # (the logs and the plan stay; they are small)
            for d in ('cap', 'hud', 'data', 'mod'): shutil.rmtree(os.path.join(out, d), ignore_errors=True)
    print('%s: %.1f s of video, %.1f MB; run %.0f s, cut %.0f s, %.2f GB of raw frames%s'
          % (mp4, shown / 60, os.path.getsize(mp4) / 1e6, t1 - t0, time.time() - t1, raw / 1e9, ' kept' if args.keep or args.reuse else ' deleted'), flush=True)


def drill_number(what, ini):
    if re.fullmatch(r'-?\d+', what): return int(what)
    names = [l.split('=', 1)[1].strip().lower() for l in open(ini or LAB + r'\native\steve_lab.ini', encoding='utf-8-sig') if re.match(r'\s*name\s*=', l)]
    return names.index(what.lower()) if what.lower() in names else None


def index_line(line, ini, base=''):
    fields = [x.strip() for x in re.split(r'\||\t' if '|' in line or '\t' in line else ',', line)]
    seq = next((x for x in fields if x.lower().endswith('.seq')), None)
    more = ' '.join(x for x in fields if x.startswith('--'))
    m = re.search(r'--ini[ =](\S+)', more)
    left = [x for x in fields if x and x != seq and not x.startswith('--')]
    if m: ini = os.path.join(base, m[1])
    by_name = [x for x in left if not re.fullmatch(r'-?\d+', x) and drill_number(x, ini) is not None]
    drill = next((x for x in left if re.fullmatch(r'-?\d+', x)), by_name[-1] if by_name else None)
    if not seq or drill is None: raise Fail('no seq file or no drill in the index line: ' + line)
    name = next((x for x in left if x != drill), os.path.splitext(os.path.basename(seq))[0])
    return re.sub(r'[<>:"/\\|?*]+', '_', name), drill, seq, more


def options(words, parent=None):
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('what', nargs='*'); a.add_argument('--batch'); a.add_argument('--only'); a.add_argument('--clip'); a.add_argument('--ini')
    a.add_argument('--set', action='append', default=[]); a.add_argument('--quality', type=int, default=70)
    for flag in ('--allow-miss', '--marks', '--keep', '--reuse'): a.add_argument(flag, action='store_true')
    return a.parse_args(words, parent)


def main():
    argv = sys.argv[1:]
    # (a drill number of -1 is no option)
    args = options([' -1' if w == '-1' else w for w in argv])
    if not args.batch:
        if len(args.what) != 3: options(['--help'])
        try: record(args.what[0].strip(), args.what[1], args.what[2], args)
        except Fail as e: sys.exit('record: %s' % e)
        return
    if len(args.what) != 1: options(['--help'])
    base, bad, n = os.path.dirname(os.path.abspath(args.batch)), [], 0
    for line in open(args.batch, encoding='utf-8-sig'):
        line = line.split('#')[0].strip()
        if not line: continue
        try: name, drill, seq, more = index_line(line, args.ini, base)
        except Fail as e: print('record: %s' % e, flush=True); bad.append(line); n += 1; continue
        if args.only and name not in args.only.split(','): continue
        mine = options([w for w in argv if w != '--batch' and w != args.batch] + more.split())
        for key in ('clip', 'ini'):
            if getattr(mine, key): setattr(mine, key, os.path.join(base if '--' + key in more else os.getcwd(), getattr(mine, key)))
        print('== ' + name, flush=True); n += 1
        try: record(drill, os.path.join(base, seq), os.path.join(args.what[0], name + '.mp4'), mine)
        except Fail as e: print('record: %s' % e, flush=True); bad.append(name)
    print('%d of %d clips made%s' % (n - len(bad), n, '; not made: ' + ', '.join(bad) if bad else ''))
    sys.exit(bool(bad))


if __name__ == '__main__':
    main()
