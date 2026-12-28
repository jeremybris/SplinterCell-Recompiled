"""Real seconds against the game's own clocks, in a test copy it starts and closes itself. usage: clock.py <slot> <level> <input script>"""
import sys, time, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np, live
p = live.start(sys.argv[1], sys.argv[2], open(sys.argv[3]).read())
try:
    time.sleep(27); S = []
    for i in range(3):
        t0 = time.perf_counter(); s = live.snap(p); S.append(((t0 + time.perf_counter()) / 2, time.perf_counter() - t0, s)); time.sleep(5)
finally: p.kill()
w = [S[1][0] - S[0][0], S[2][0] - S[1][0]]; print('real', w, 'each read took', [round(x[1], 2) for x in S])
c = collections.defaultdict(list)
for a, b0 in S[0][2].items():
    b1, b2 = S[1][2].get(a), S[2][2].get(a)
    if b1 is None or b2 is None or not len(b0) == len(b1) == len(b2): continue
    v = [np.frombuffer(bytes(x)[:len(x) // 4 * 4], '<f4').astype('f8') for x in (b0, b1, b2)]
    with np.errstate(all='ignore'):
        d, e = v[1] - v[0], v[2] - v[1]
        for i in np.where((v[0] > 1) & (v[0] < 200) & (d > w[0] * .6) & (d < w[0] * 1.6) & (e > w[1] * .6) & (e < w[1] * 1.6))[0]:
            c[(round(d[i] / w[0], 2), round(e[i] / w[1], 2))].append((hex(a - live.BASE + 4 * int(i)), round(float(v[0][i]), 2)))
for k, x in sorted(c.items(), key=lambda t: -len(t[1]))[:10]: print('speed', k, len(x), x[:4])
