"""Mission video test in slot SLOT (made by test.sh, without a profile): runs an input script from the menu with movies on, with
the first map's name and folder in the game's memory changed to another's. usage: SLOT=n movie_test.py <script> <seconds,...> <map>
Pictures go to analysis/mv-<seconds>.png, the log lines about movies are printed."""
import ctypes as C, ctypes.wintypes as W, glob, os, re, struct, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import live
K = live.K; K.WriteProcessMemory.argtypes = [W.HANDLE, C.c_void_p, C.c_void_p, C.c_size_t, C.c_void_p]
S = os.environ['SLOT']; D = os.path.join(live.ROOT, 'out', 'sweep', S)
def games():
    o = subprocess.run(['powershell', '-NoProfile', '-Command', "Get-Process SplinterCell -ErrorAction SilentlyContinue | Sort-Object StartTime | ForEach-Object { \"$($_.Id)|$($_.Path)\" }"], capture_output=True, text=True).stdout.split('\n')
    return [x.split('|')[0] for x in o if x.strip().lower().endswith(os.path.join(D, 'SplinterCell.exe').lower())]
os.environ['XBE_VERBOSE'] = '1'
t0 = time.time(); p = live.start(S, '', open(sys.argv[1]).read(), movies=True)
u = lambda va: struct.unpack('<I', live.rd(p, va, 4))[0]
text = lambda va: live.rd(p, va, 80).decode('utf-16le', 'replace').split('\0')[0]
try:
    time.sleep(8); t = u(0x2D66C4)   # 0x1C bytes a level: folder, map, ...
    k = next(k for k in range(25) if text(u(t + 0x1C * k + 4)) == sys.argv[3]); folder = text(u(t + 0x1C * k))
    put = lambda va, x, room: K.WriteProcessMemory(int(p._handle), live.BASE + va, x.encode('utf-16le').ljust(room, b'\0'), room, None)
    old = text(u(t + 0x1C + 4)); x = old.encode('utf-16le')
    for a, d in live.snap(p).items():   # every copy of the first map's name: the table's and the menu's
        i = d.find(x)
        while i >= 0: put(a + i, sys.argv[3], len(x)); i = d.find(x, i + 1)
    put(u(t + 0x1C), folder, 24)
    print('new game goes to', text(u(t + 0x1C)), text(u(t + 0x1C + 4)))
    for s in sys.argv[2].split(','):
        time.sleep(max(0, t0 + float(s) - time.time())); g = games()
        if g: subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', os.path.join(live.ROOT, 'tools', 'shot.ps1'), g[-1], os.path.join(live.ROOT, 'analysis', f'mv-{s}.png')])
finally:
    for _ in range(3):   # a relaunch may be under way
        for g in games(): subprocess.run(['taskkill', '/F', '/PID', g], capture_output=True)
        time.sleep(1)
for f in sorted(glob.glob(os.path.join(D, 'logs', '*.log')), key=os.path.getmtime):
    if os.path.getmtime(f) > t0: print('-', os.path.basename(f), *(x[:120].rstrip() for x in open(f, errors='replace') if re.search(r'movie|LMaps.*(start.tga|\.lin)', x)), sep='\n  ')
