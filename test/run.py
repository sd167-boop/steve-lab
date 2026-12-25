"""Hidden, muted test match of Steve Lab: run.py <tag> <drill number> <fight sequence file> <fight seconds> [VAR=value ...]"""
import os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import labslot
HERE = os.path.dirname(os.path.abspath(__file__)); LAB = os.path.dirname(HERE); GAME = r'C:\Games\OpenSmash'
tag, drill, seq, secs = sys.argv[1:5]
out = os.path.join(r'C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad', os.environ.get('LAB_LANE', os.path.basename(LAB)), tag); shutil.rmtree(out, ignore_errors=True); os.makedirs(out + r'\data')
shutil.copytree(GAME + r'\save', out + r'\data\save', ignore=shutil.ignore_patterns('*.work.*')); os.makedirs(out + r'\hud'); os.makedirs(out + r'\cap'); os.environ.setdefault('X',''); shutil.copytree(LAB + r'\native', out + r'\mod')
if os.path.exists(HERE + '\\' + tag + '.ini'): shutil.copy(HERE + '\\' + tag + '.ini', out + r'\mod\steve_lab.ini')
MENUS = '@movie 60 @until:2500-9000/30:A/120 60:SUP/30 20:SLEFT/18 30:A 90:PLUS 100:A @untilmark:module:lua2cpp_mario:A+PLUS/40/6 @fight 520 '
env = {k: v for k, v in os.environ.items() if not k.startswith('SSBU_')}
env.update(SSBU_DEBUG_MATCH='p1=pickel,p2=mario,p2=human,stage=end,stock=9,items=off,hazards=off', SSBU_SEQ=MENUS + open(seq).read(), SSBU_SEQ2='10',
           SSBU_SKIP_MOVIES='1', SSBU_VOLUME='0', SSBU_HEADLESS='1', SSBU_DETERMINISTIC='1', SSBU_FIXED_SEED='1', SSBU_DATA_ROOT=out + r'\data',
           SSBU_DEBUG_END=secs + 's', SSBU_SPEED='0', SSBU_MODS=out + r'\mod', STEVELAB_ANYMODE='1', STEVELAB_DRILL=drill, STEVELAB_VERBOSE='1')
env.update(a.split('=', 1) for a in sys.argv[5:])
env['SSBU_SEQ'] = env['SSBU_SEQ'].replace('lua2cpp_mario', 'lua2cpp_' + re.search(r'p2=(\w+)', env['SSBU_DEBUG_MATCH'])[1])   # (the menus wait for the opponent's code)
t = time.time()
with open(out + r'\game.log', 'w') as f:
    code = labslot.launch([GAME + r'\build\ssbu.exe', labslot.DUMP, '--status', '30'], GAME, env, f, 420)
print('exit', code, 'after %.0f s' % (time.time() - t))
for l in open(out + r'\game.log', errors='replace'):
    if '[mod]' in l or 'SSBU_DEBUG_END' in l: print(l.rstrip()[:260])
