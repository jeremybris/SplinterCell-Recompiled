"""Opens the settings panel (F10) in a test copy and pictures it, scrolled down step by step.
usage: panel_test.py <slot> <pictures>"""
import ctypes as C, os, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import live
U = C.windll.user32; U.PostMessageW.argtypes = [C.c_void_p, C.c_uint, C.c_size_t, C.c_ssize_t]
p = live.start(sys.argv[1], '', '# nothing\n'); time.sleep(9)
def window():
    found = []
    @C.WINFUNCTYPE(C.c_bool, C.c_void_p, C.c_ssize_t)
    def each(h, _):
        pid = C.c_ulong(); U.GetWindowThreadProcessId(C.c_void_p(h), C.byref(pid))
        if pid.value == p.pid and U.IsWindowVisible(C.c_void_p(h)): found.append(h)
        return True
    U.EnumWindows(each, 0); return found[0]
def key(vk):
    U.PostMessageW(h, 0x100, vk, 1); time.sleep(0.08); U.PostMessageW(h, 0x101, vk, 0xC0000001 - (1 << 32)); time.sleep(0.12)
try:
    h = window(); key(0x79); time.sleep(1); names = []
    for n in range(int(sys.argv[2])):
        out = os.path.join(live.ROOT, 'analysis', f'panel-{n}.png'); names.append(out)
        subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', os.path.join(live.ROOT, 'tools', 'shot.ps1'), str(p.pid), out])
        for _ in range(9): key(0x28)
finally:
    p.kill()
subprocess.run([sys.executable, '-P', os.path.join(live.ROOT, 'tools', 'sheet.py'), os.path.join(live.ROOT, 'analysis', 'panel.png'), *names])
