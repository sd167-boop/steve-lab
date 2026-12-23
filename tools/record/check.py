"""Open a finished MP4 again: size, fps, length, and some decoded frames as PNG.
    python tools/record/check.py <in.mp4> <folder for the PNGs> [frame,frame,...]     (default: one a second)"""
import os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import record
mp4, folder = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
os.makedirs(folder, exist_ok=True)
frames = sys.argv[3] if len(sys.argv) > 3 else ','.join(str(n) for n in range(0, 60 * 120, 60))
sys.exit(subprocess.run([record.tool(), 'check', mp4, os.path.join(folder, os.path.splitext(os.path.basename(mp4))[0]), frames]).returncode)
