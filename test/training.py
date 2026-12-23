"""Hidden, muted walk through the real menus: training.py <tag> <menu steps> [seconds]"""
import os,shutil,subprocess,sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import labslot
G=r'C:\Games\OpenSmash'; LAB=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
o=os.path.join(r'C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad', os.environ.get('LAB_LANE', os.path.basename(LAB)), sys.argv[1])
shutil.rmtree(o,True); os.makedirs(o+r'\data'); os.makedirs(o+r'\cap'); os.makedirs(o+r'\hud')
shutil.copytree(G+r'\save',o+r'\data\save',ignore=shutil.ignore_patterns('*.work.*')); shutil.copytree(LAB+r'\native',o+r'\mod')
e={k:v for k,v in os.environ.items() if not k.startswith('SSBU_')}
e.update(SSBU_SEQ=sys.argv[2],SSBU_SEQ_LOG='60',SSBU_SKIP_MOVIES='1',SSBU_VOLUME='0',SSBU_HEADLESS='1',SSBU_DATA_ROOT=o+r'\data',SSBU_RENDERER='d3d11',SSBU_CAPTURE=o+r'\cap',SSBU_CAPTURE_EVERY='1',SSBU_CAPTURE_MAX='60',SSBU_MODS=o+r'\mod',STEVELAB_VERBOSE='1')
e.update(a.split('=',1) for a in sys.argv[4:])
with open(o+r'\game.log','w') as f:
    print('exit', labslot.launch([G+r'\build\ssbu.exe',labslot.DUMP,'--status','30'],G,e,f,float(sys.argv[3]) if len(sys.argv)>3 else 60))
