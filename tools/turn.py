"""How far the view really turns for scripted mouse moves. usage: turn.py <slot> <level> <script> <secs,secs,..>: engine angles (65536 a turn) between those moments"""
import sys, time, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np, live
T = [float(x) for x in sys.argv[4].split(',')]; t0 = time.time(); p = live.start(sys.argv[1], sys.argv[2], open(sys.argv[3]).read()); S = []
try:
    for t in T: time.sleep(max(0, t0 + t - time.time())); S.append(live.snap(p))
finally: p.kill()
import pickle; pickle.dump(S, open(sys.argv[5], 'wb')) if len(sys.argv) > 5 else None
c = collections.defaultdict(list)
for a in S[0]:
    b = [s.get(a) for s in S]
    if None in b or len({len(x) for x in b}) > 1 or len(b[0]) % 4: continue
    v = [np.frombuffer(x, '<i4').astype('i8') for x in b]
    d = [v[i + 1] - v[i] for i in range(len(v) - 1)]
    ok = (abs(v[0]) < 400000) & (d[0] % 65536 > 500) & (d[0] % 65536 < 30000) & (abs(d[0] + d[1]) < 1500) & (abs(d[2]) < 300)
    ok &= (abs(d[0]) < 60000)
    for i in np.where(ok)[0]:
        n = [int(x[i + 0]) for x in d]; q = [int(v[j + 1][i - 1] - v[j][i - 1]) if i else 0 for j in range(len(d))]
        if abs(q[0]) < 1500 and abs(q[1]) < 1500 and 200 < abs(q[2]) % 65536 < 65300 and abs(q[2]) < 70000: c[(tuple(n), tuple(q))].append(hex(a + 4 * int(i)))
for k, x in sorted(c.items(), key=lambda t: -len(t[1]))[:14]: print('yaw', [round(n * 360 / 65536, 1) for n in k[0]], 'pitch', [round(n * 360 / 65536, 1) for n in k[1]], len(x), x[:3])
