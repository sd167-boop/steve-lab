"""The one way to start a hidden test game: launch(args, cwd, env, stdout, timeout) -> exit code or 'timeout'.
Waits for a slot shared by every agent: 1 hidden game while the person is playing, else 2. Low priority. Stops only its own game."""
import msvcrt, os, subprocess, time
S = r'C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad\slots'
os.makedirs(S, exist_ok=True)
# the game's files, with a mod list of its own: the person's installed Steve Lab is left out
DUMP = r'C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad\root\dump\modules'
def _pids():
    out = subprocess.run(['tasklist', '/NH', '/FO', 'CSV', '/FI', 'IMAGENAME eq ssbu.exe'], capture_output=True, text=True).stdout
    return {int(l.split('","')[1]) for l in out.splitlines() if l.startswith('"ssbu.exe')}
def _ours():
    r = set()
    for i in (0, 1):
        try: r.add(int(open(S + r'\pid%d' % i).read()))
        except (OSError, ValueError): pass
    return r
def launch(args, cwd, env, stdout, timeout):
    waited = time.time()
    while True:
        for i in ((0,) if _pids() - _ours() else (0, 1)):
            f = open(S + r'\lock%d' % i, 'a+')
            try: f.seek(0); msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
            except OSError: f.close(); continue
            p = None
            try:
                p = subprocess.Popen(args, cwd=cwd, env=env, stdout=stdout, stderr=subprocess.STDOUT, creationflags=0x4000 | 0x08000000)
                open(S + r'\pid%d' % i, 'w').write(str(p.pid))
                print('slot %d after %.0f s of waiting' % (i, time.time() - waited), flush=True)
                try: return p.wait(timeout)
                except subprocess.TimeoutExpired: return 'timeout'
            finally:
                if p and p.poll() is None: p.kill(); p.wait()
                try: os.remove(S + r'\pid%d' % i)
                except OSError: pass
                f.seek(0); msvcrt.locking(f.fileno(), msvcrt.LK_UNLCK, 1); f.close()
        time.sleep(2)
