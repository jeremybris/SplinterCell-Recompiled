"""Checkpoint test in slot 1: starts a new game with the profile there, sent to the first T'bilisi map by swapping the map's name in memory, and saves a checkpoint. usage: save_test.py <script> <seconds to run>"""
import sys, time, os, ctypes as C, ctypes.wintypes as W, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import live
K = live.K; K.WriteProcessMemory.argtypes = [W.HANDLE, C.c_void_p, C.c_void_p, C.c_size_t, C.c_void_p]
t0 = time.time(); p = live.start('1', '', open(sys.argv[1]).read())
old, new = '0_0_2_Training', '1_1_0Tbilisi'
try:
    done = set()
    while time.time() - t0 < 12:
        time.sleep(1.5)
        if time.time() - t0 < 6: continue
        for a, b in live.snap(p).items():
            for enc in ('utf-16le', 'latin1'):
                x = old.encode(enc); y = new.encode(enc).ljust(len(x), b'\0'); i = b.find(x)
                while i >= 0:
                    n = K.WriteProcessMemory(int(p._handle), live.BASE + a + i, y, len(y), None); done.add((hex(a + i), enc, n)); i = b.find(x, i + 1)
    print('swapped', sorted(done)[:8])
    P = os.path.join(live.ROOT, 'tools', 'shot.ps1')
    def game():  # starting a game relaunches the program, as on the console
        o = subprocess.run(['powershell', '-NoProfile', '-Command', "Get-Process SplinterCell -ErrorAction SilentlyContinue | Where-Object { $_.Path -like '*sweep\\1\\*' } | ForEach-Object Id"], capture_output=True, text=True).stdout.split()
        return o[-1] if o else None
    for t in sys.argv[2].split(','):
        time.sleep(max(0, t0 + float(t) - time.time())); subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', P, str(game() or p.pid), os.path.join(live.ROOT, 'analysis', f'save-{t}.png')])
finally:
    p.kill(); i = game()
    if i: subprocess.run(['taskkill', '/F', '/PID', i], capture_output=True)
