"""隠れ場所に置く火の道具: ろうそく(3本の束)とランタン。色は描く時に付ける(単色の部品)
使い方: python3 make_fire_props.py <出力フォルダ(Assets/Model/fire)>
  座標はゲームと同じ(左手系 / +Y 上 / 1 = 1m)。底が y=0、炎の中心は火の根もと(下の値)
    ろうそく: 炎の根もと y = 0.17(いちばん高い1本)  / ランタン: 炎の根もと y = 0.17
"""
import sys, os, math
import numpy as np

OUT = sys.argv[1]; os.makedirs(OUT, exist_ok=True)

class Mesh:
    def __init__(self): self.v = []; self.n = []; self.f = []
    def vert(self, p, n): self.v.append(p); self.n.append(n); return len(self.v)
    def quad(self, a, b, c, d): self.f += [(a, b, c), (a, c, d)]
    def tri(self, a, b, c): self.f.append((a, b, c))
    def write(self, name):
        with open(f"{OUT}/{name}.obj", "w") as f:
            f.write(f"# {name}(make_fire_props.py)\n")
            for p in self.v: f.write("v %.4f %.4f %.4f\n" % tuple(p))
            for n in self.n: f.write("vn %.4f %.4f %.4f\n" % tuple(n))
            for a, b, c in self.f: f.write(f"f {a}//{a} {b}//{b} {c}//{c}\n")
        print(name, len(self.v), len(self.f))

def lathe(m, prof, segs=14, cx=0.0, cz=0.0, cap_top=True, cap_bot=True):
    """回転体。prof = [(半径, 高さ)...] 下から上へ"""
    rings = []
    for i, (r, y) in enumerate(prof):
        # 法線: となりの点との傾きから
        r0, y0 = prof[max(0, i - 1)]; r1, y1 = prof[min(len(prof) - 1, i + 1)]
        dr, dy = r1 - r0, y1 - y0; nl = math.hypot(dr, dy) or 1
        nr, ny = dy / nl, -dr / nl
        ring = []
        for k in range(segs + 1):
            a = 2 * math.pi * k / segs; s, c = math.sin(a), math.cos(a)
            ring.append(m.vert((cx + r * s, y, cz + r * c), (nr * s, ny, nr * c)))
        rings.append(ring)
    for a, b in zip(rings[:-1], rings[1:]):
        for k in range(segs): m.quad(a[k], a[k + 1], b[k + 1], b[k])
    for cap, (r, y), up in ((cap_bot, prof[0], -1), (cap_top, prof[-1], 1)):
        if cap and r > 1e-4:
            c = m.vert((cx, y, cz), (0, up, 0))
            ring = [m.vert((cx + r * math.sin(2 * math.pi * k / segs), y, cz + r * math.cos(2 * math.pi * k / segs)), (0, up, 0)) for k in range(segs + 1)]
            for k in range(segs): m.tri(c, ring[k], ring[k + 1])

def box(m, c, s):
    c = np.array(c, float); h = np.array(s, float) / 2
    for ax in range(3):
        for sg in (-1, 1):
            n = [0, 0, 0]; n[ax] = sg; u, v = [(1, 2), (0, 2), (0, 1)][ax]; pts = []
            for du, dv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = c.copy(); p[ax] += sg * h[ax]; p[u] += du * h[u]; p[v] += dv * h[v]; pts.append(m.vert(p, n))
            m.quad(*pts)

# ---- ろうそく(3本。高さちがい)と、とけたろうの受け皿 ----
m = Mesh()
for (x, z, h, r) in ((0.0, 0.0, 0.15, 0.024), (0.055, 0.035, 0.10, 0.021), (-0.045, 0.045, 0.07, 0.02)):
    drip = [(r * 1.25, 0.012), (r, 0.03)]
    lathe(m, [(r * 1.35, 0.0)] + drip + [(r, h - 0.012), (r * 0.9, h)], 12, x, z + 0.0)
m.write("candle_wax")
m = Mesh(); lathe(m, [(0.11, 0.0), (0.12, 0.008), (0.115, 0.014), (0.0, 0.014)], 16); m.write("candle_dish")
m = Mesh()                                         # 芯(黒い糸)
for (x, z, h) in ((0.0, 0.0, 0.15), (0.055, 0.035, 0.10), (-0.045, 0.045, 0.07)):
    lathe(m, [(0.0025, h), (0.002, h + 0.02)], 5, x, z)
m.write("candle_wick")

# ---- 炎(しずく形。高さ1・根もとが y=0。描く時に大きさを決める) ----
m = Mesh()
prof = [(0.0, 0.0)] + [(0.33 * math.sin(math.pi * min(1, t / 0.45)) ** 0.8 * (1 - t) ** 0.6 + 0.0, t) for t in np.linspace(0.04, 0.98, 14)] + [(0.0, 1.0)]
lathe(m, prof, 12, cap_top=False, cap_bot=False); m.write("flame")

# ---- ランタン(古い灯油ランタン。高さ 0.42m) ----
m = Mesh()
lathe(m, [(0.085, 0.0), (0.09, 0.01), (0.09, 0.06), (0.075, 0.075), (0.05, 0.08)], 16)            # 灯油タンク
lathe(m, [(0.05, 0.27), (0.08, 0.28), (0.085, 0.30), (0.04, 0.33), (0.02, 0.36)], 16)             # 上のふた
for k in range(4):                                                                              # 4本の柱
    a = math.pi / 4 + k * math.pi / 2
    box(m, (0.066 * math.sin(a), 0.175, 0.066 * math.cos(a)), (0.008, 0.2, 0.008))
# 取っ手(半円の針金)
pts = [(0.075 * math.cos(t), 0.36 + 0.06 * math.sin(t)) for t in np.linspace(0, math.pi, 12)]
for (x0, y0), (x1, y1) in zip(pts[:-1], pts[1:]):
    box(m, ((x0 + x1) / 2, (y0 + y1) / 2, 0), (abs(x1 - x0) + 0.006, abs(y1 - y0) + 0.006, 0.006))
m.write("lantern_frame")
m = Mesh(); lathe(m, [(0.045, 0.08), (0.06, 0.12), (0.064, 0.18), (0.058, 0.24), (0.045, 0.275)], 16, cap_top=False, cap_bot=False); m.write("lantern_glass")
