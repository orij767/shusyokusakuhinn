"""エンディング(地上)の素材を作る: 地形・道路・空・トンネルの入口・岩・車・木
使い方: python3 make_surface.py <出力フォルダ(Assets/Model/surface)>
  座標はゲームと同じ(左手系 / +Z 前 / +Y 上 / 1 = 1m)。読み込みは flip なし(sp_*.obj と同じ)
  配置の数値は EndingScene.h と合わせてある
"""
import sys, os, math
import numpy as np
from PIL import Image, ImageFilter

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(5)

PORTAL_X, PORTAL_Z = -6.0, -10.0          # EndingScene.h kPortalX / kPortalZ
PORTAL_W, PORTAL_H = 4.2, 4.4
ROAD_X, ROAD_HW = 11.0, 3.5
SUN = np.array([0.36, 0.41, 0.84]); SUN /= np.linalg.norm(SUN)

# ---------------------------------------------------------------- 道具
def smooth(v): v = np.clip(v, 0, 1); return v * v * (3 - 2 * v)
def value_noise(shape, cells, seed):
    r = np.random.default_rng(seed)
    g = r.random((cells[0] + 1, cells[1] + 1))
    g[-1, :] = g[0, :]; g[:, -1] = g[:, 0]                    # 端をつなぐ(タイル)
    ys = np.linspace(0, cells[0], shape[0], endpoint=False); xs = np.linspace(0, cells[1], shape[1], endpoint=False)
    y0 = ys.astype(int); x0 = xs.astype(int); fy = smooth(ys - y0)[:, None]; fx = smooth(xs - x0)[None, :]
    a = g[y0][:, x0]; b = g[y0][:, x0 + 1]; c = g[y0 + 1][:, x0]; d = g[y0 + 1][:, x0 + 1]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy
def fbm(shape, base, octaves, seed, gain=0.5):
    out = np.zeros(shape); amp = 1.0; tot = 0
    for o in range(octaves):
        c = base * 2 ** o
        out += amp * value_noise(shape, (c, c), seed + o); tot += amp; amp *= gain
    return out / tot
def save_png(name, arr):
    Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8)).save(f"{OUT}/{name}")
def mtl(name, tex):
    with open(f"{OUT}/{name}.mtl", "w") as f:
        f.write(f"newmtl {name}\nKa 1 1 1\nKd 1 1 1\nKs 0 0 0\nNs 1\nmap_Kd {tex}\n")

class Mesh:
    """三角形の集まり。マテリアルごとに分けて OBJ に書く"""
    def __init__(self): self.v = []; self.n = []; self.t = []; self.f = {}
    def vert(self, p, n, uv):
        self.v.append(p); self.n.append(n); self.t.append(uv); return len(self.v)
    def tri(self, a, b, c, mat="m"): self.f.setdefault(mat, []).append((a, b, c))
    def quad(self, a, b, c, d, mat="m"): self.tri(a, b, c, mat); self.tri(a, c, d, mat)
    def write(self, path, mtllib=None, mats=None):
        with open(path, "w") as f:
            if mtllib: f.write(f"mtllib {mtllib}\n")
            for p in self.v: f.write(f"v {p[0]:.4f} {p[1]:.4f} {p[2]:.4f}\n")
            for n in self.n: f.write(f"vn {n[0]:.4f} {n[1]:.4f} {n[2]:.4f}\n")
            for t in self.t: f.write(f"vt {t[0]:.5f} {1.0 - t[1]:.5f}\n")    # 読み込みで上下が反転するので先に反転
            for m, fs in self.f.items():
                if mats: f.write(f"usemtl {mats.get(m, m)}\n")
                for a, b, c in fs: f.write(f"f {a}/{a}/{a} {b}/{b}/{b} {c}/{c}/{c}\n")
        print(os.path.basename(path), len(self.v), "verts", sum(len(x) for x in self.f.values()), "tris")
def nrm(v): v = np.asarray(v, float); l = np.linalg.norm(v); return v / l if l > 1e-9 else np.array([0, 1, 0.0])

def box(m, c, s, mat="m", uvs=1.0):
    """中心 c・大きさ s の箱(6面、外向きの法線)"""
    c = np.asarray(c, float); h = np.asarray(s, float) / 2
    for ax in range(3):
        for sg in (-1, 1):
            n = np.zeros(3); n[ax] = sg
            u_ax, v_ax = [(1, 2), (0, 2), (0, 1)][ax]
            pts = []
            for du, dv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = c.copy(); p[ax] += sg * h[ax]; p[u_ax] += du * h[u_ax]; p[v_ax] += dv * h[v_ax]
                pts.append(m.vert(p, n, ((p[u_ax]) * uvs, (p[v_ax]) * uvs)))
            m.quad(*pts, mat=mat)

# ---------------------------------------------------------------- 地形の高さ
def ground_h(x, z):
    x = np.asarray(x, float); z = np.asarray(z, float)
    road_flat = 1 - smooth((np.abs(x - ROAD_X) - 5.0) / 4.0)              # 道路のまわりは平ら
    und = 0.35 * np.sin(x * 0.11 + 1.3) * np.sin(z * 0.07) + 0.25 * np.sin(x * 0.043 - z * 0.051)
    h = und * (1 - road_flat)
    # うしろの丘(トンネルが掘られた山)。道路の手前で下がる
    back = (8.5 + 5.0 * smooth((-18 - z) / 40.0)) * smooth((-10.4 - z) / 5.5)
    back *= 1 - smooth((x - 2.5) / 4.0)
    # 左の丘(畑の向こう)
    left = 7.0 * smooth((-16 - x) / 45.0) * (0.75 + 0.25 * np.sin(z * 0.035 + 0.5))
    # 道路の向こう側(右)も遠くはなだらかに上がる
    right = 4.0 * smooth((x - 30) / 60.0)
    h = h + np.maximum(back, 0) + left + right
    # 入口の前は掘り下げて平ら(石垣=袖の壁の内側)
    dx = np.abs(x - PORTAL_X); inside = (dx < 4.9 + np.maximum(0, z - PORTAL_Z) * 0.75) & (z > PORTAL_Z - 1.05) & (z < PORTAL_Z + 4.5)
    h = np.where(inside, 0.0, h)
    return h * (1 - road_flat) + 0 * road_flat

def axis_samples(lo, hi, center_lo, center_hi):
    """中央は 1m、離れるほど粗い格子"""
    s = [lo]
    while s[-1] < hi:
        x = s[-1]; d = 0 if center_lo <= x <= center_hi else min(abs(x - center_lo), abs(x - center_hi))
        step = 1.0 if d < 1 else (2.0 if d < 30 else (5.0 if d < 90 else 12.0))
        s.append(min(hi, x + step))
    return np.array(s)

# ---------------------------------------------------------------- テクスチャ
def tex_grass():
    S = 512
    n1 = fbm((S, S), 4, 5, 11); n2 = fbm((S, S), 16, 3, 21); n3 = fbm((S, S), 2, 3, 31)
    blade = rng.random((S, S))
    img = np.zeros((S, S, 3))
    g0 = np.array([58, 80, 36.0]); g1 = np.array([98, 120, 56.0]); dry = np.array([140, 132, 84.0])
    k = np.clip(n1 * 1.3 - 0.15, 0, 1)[..., None]
    img = g0 * (1 - k) + g1 * k
    d = np.clip((n3 - 0.55) * 4, 0, 1)[..., None] * 0.45
    img = img * (1 - d) + dry * d
    img *= (0.82 + 0.3 * n2)[..., None]
    img *= (0.88 + 0.24 * blade)[..., None]                                # 草の細かいざらつき
    save_png("grass.png", img)
def tex_dirt():
    S = 512
    n1 = fbm((S, S), 4, 5, 41); n2 = fbm((S, S), 24, 2, 51); peb = rng.random((S, S)) > 0.985
    base = np.array([112, 94, 72.0]); dark = np.array([78, 64, 50.0])
    k = n1[..., None]; img = dark * (1 - k) + base * k
    img *= (0.85 + 0.3 * n2)[..., None]
    pe = np.array(Image.fromarray((peb * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(3))) > 0
    img[pe] = img[pe] * 0.6 + np.array([150, 140, 125.0]) * 0.4
    save_png("dirt.png", img)
def tex_gravel():
    S = 256
    n = rng.random((S, S)); n = np.array(Image.fromarray((n * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.8))) / 255.0
    f = fbm((S, S), 8, 3, 61)
    img = (np.array([120, 116, 108.0]) * (0.55 + 0.7 * n[..., None])) * (0.85 + 0.25 * f[..., None])
    save_png("gravel.png", img)
def tex_road():
    W, H = 512, 1024                                    # 横 = 道幅 7m, 縦 = 14m
    n = rng.random((H, W)); n = np.array(Image.fromarray((n * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.7))) / 255.0
    f = fbm((H, W), 6, 4, 71)
    img = np.array([62, 62, 64.0]) * (0.75 + 0.5 * n[..., None]) * (0.8 + 0.35 * f[..., None])
    # 車の通る所は少し明るく磨かれている
    u = np.arange(W) / W
    for c in (0.25, 0.75):
        wear = np.exp(-((u - c) / 0.08) ** 2) * 0.12
        img *= (1 + wear)[None, :, None]
    white = np.array([225, 222, 210.0])
    def line(u0, u1, v0=0, v1=H, a=0.92):
        x0, x1 = int(u0 * W), int(u1 * W)
        img[v0:v1, x0:x1] = img[v0:v1, x0:x1] * (1 - a) + white * a
    line(0.035, 0.055); line(0.945, 0.965)                          # 外側線
    line(0.493, 0.507, 0, int(H * 6 / 14))                           # 中央の破線(6m 引いて 8m あける)
    img *= (0.9 + 0.1 * f[..., None])
    save_png("road.png", img)
def tex_concrete():
    S = 512
    f = fbm((S, S), 4, 5, 81); g = fbm((S, S), 32, 2, 91)
    img = np.array([150, 146, 138.0]) * (0.75 + 0.35 * f[..., None]) * (0.9 + 0.15 * g[..., None])
    # 雨だれのしみ(縦)
    streak = fbm((S, 64), 8, 3, 95); streak = np.array(Image.fromarray((streak * 255).astype(np.uint8)).resize((S, S))) / 255.0
    sy = np.linspace(0, 1, S)[:, None]
    img *= (1 - 0.35 * np.clip(streak - 0.45, 0, 1) * 2 * (1 - sy * 0.6))[..., None]
    # 目地(横 1.5m ごと)
    for y in range(0, S, S // 4): img[y:y + 3] *= 0.7
    moss = np.clip((fbm((S, S), 6, 3, 99) - 0.62) * 4, 0, 1)[..., None] * sy[..., None] * 0.6
    img = img * (1 - moss) + np.array([70, 88, 44.0]) * moss
    save_png("concrete.png", img)
def tex_rock():
    S = 512
    f = fbm((S, S), 6, 6, 101); c = fbm((S, S), 3, 3, 111)
    img = np.array([118, 108, 96.0]) * (0.55 + 0.7 * f[..., None])
    img = img * (0.85 + 0.25 * c[..., None])
    cr = np.abs(fbm((S, S), 10, 3, 121) - 0.5) < 0.012                   # ひび
    img[cr] *= 0.45
    save_png("rock.png", img)
def tex_dark():
    S = 64; img = np.zeros((S, S, 3)) + 10; save_png("dark.png", img)

def tex_sky():
    W, H = 2048, 1024
    u = (np.arange(W) + 0.5) / W; v = (np.arange(H) + 0.5) / H
    az = (u - 0.5) * 2 * np.pi                                  # 方位(+Z が 0、+X が +90度)
    el = (0.5 - v) * np.pi                                      # 高さ
    AZ, EL = np.meshgrid(az, el)
    d = np.stack([np.cos(EL) * np.sin(AZ), np.sin(EL), np.cos(EL) * np.cos(AZ)], -1)
    cosS = np.clip((d * SUN).sum(-1), -1, 1)
    hz = np.clip(EL / (np.pi / 2), 0, 1)
    zen = np.array([78, 138, 208.0]); hor = np.array([238, 214, 186.0]); mid = np.array([150, 186, 222.0])
    k1 = smooth(hz / 0.35)[..., None]; k2 = smooth((hz - 0.25) / 0.75)[..., None]
    sky = hor * (1 - k1) + mid * k1; sky = sky * (1 - k2) + zen * k2
    # 太陽のまわりの暖かい光
    glow = np.exp((cosS - 1) * 40)[..., None] * np.array([255, 205, 140.0]) * 0.4
    glow2 = np.exp((cosS - 1) * 6.0)[..., None] * np.array([255, 220, 170.0]) * 0.12
    sky = sky + glow + glow2
    sun = smooth((cosS - 0.99955) / 0.0002)[..., None]
    sky = sky * (1 - sun) + np.array([255, 252, 236.0]) * sun
    # 雲(薄く、太陽側は明るい)
    cl = fbm((H, W), 6, 6, 131)
    cl2 = fbm((H, W), 3, 3, 141)
    cloud = np.clip((cl * 0.7 + cl2 * 0.5 - 0.62) * 3.0, 0, 1) * smooth((EL - 0.03) / 0.2) * (1 - smooth((EL - 1.0) / 0.4))
    ccol = np.array([250, 244, 236.0]) * (0.85 + 0.15 * cosS[..., None]) + np.exp((cosS - 1) * 6)[..., None] * np.array([40, 20, 0.0])
    sky = sky * (1 - cloud[..., None] * 0.8) + ccol * cloud[..., None] * 0.8
    # 遠くの山並み(青くかすむ)
    ridge = 0.035 + 0.03 * np.sin(az * 3.0 + 1.0) + 0.02 * np.sin(az * 7.3) + 0.012 * np.sin(az * 17.0 + 2.0)
    ridge2 = 0.018 + 0.016 * np.sin(az * 5.0 + 0.3) + 0.01 * np.sin(az * 13.0)
    R1 = ridge[None, :] > EL; R2 = ridge2[None, :] > EL
    mtn = np.array([128, 150, 172.0]); mtn2 = np.array([110, 132, 150.0])
    sky = np.where(R1[..., None], sky * 0.35 + mtn * 0.65, sky)
    sky = np.where(R2[..., None], sky * 0.3 + mtn2 * 0.7, sky)
    below = EL < -0.005
    sky = np.where(below[..., None], np.array([120, 130, 110.0]), sky)
    save_png("sky.png", sky)

def tex_sky_dusk():
    """冒頭(夕暮れ): 低い夕日・赤い地平線・紫の空(EndingScene.h kDuskSun と同じ向き)"""
    W, H = 2048, 1024
    sunv = np.array([0.50, 0.11, 0.86]); sunv /= np.linalg.norm(sunv)
    u = (np.arange(W) + 0.5) / W; v = (np.arange(H) + 0.5) / H
    AZ, EL = np.meshgrid((u - 0.5) * 2 * np.pi, (0.5 - v) * np.pi)
    d = np.stack([np.cos(EL) * np.sin(AZ), np.sin(EL), np.cos(EL) * np.cos(AZ)], -1)
    cosS = np.clip((d * sunv).sum(-1), -1, 1)
    hz = np.clip(EL / (np.pi / 2), 0, 1)
    side = (cosS + 1) * 0.5                                         # 1 = 夕日の側
    hor = np.array([110, 84, 112.0])[None, None] * (1 - side[..., None] ** 2) + np.array([246, 132, 64.0])[None, None] * side[..., None] ** 2
    mid = np.array([92, 78, 120.0]); zen = np.array([30, 36, 76.0])
    k1 = smooth(hz / 0.22)[..., None]; k2 = smooth((hz - 0.15) / 0.7)[..., None]
    sky = hor * (1 - k1) + mid * k1; sky = sky * (1 - k2) + zen * k2
    sky = sky + np.exp((cosS - 1) * 30)[..., None] * np.array([255, 150, 60.0]) * 0.6
    sun = smooth((cosS - 0.99955) / 0.00025)[..., None]
    sky = sky * (1 - sun) + np.array([255, 196, 120.0]) * sun
    cl = fbm((H, W), 6, 6, 151); cl2 = fbm((H, W), 3, 3, 161)
    cloud = np.clip((cl * 0.7 + cl2 * 0.5 - 0.6) * 3.0, 0, 1) * smooth((EL - 0.02) / 0.15) * (1 - smooth((EL - 0.8) / 0.4))
    ccol = np.array([70, 56, 80.0]) * (1 - side[..., None]) + np.array([235, 120, 80.0]) * side[..., None] ** 1.5
    sky = sky * (1 - cloud[..., None] * 0.75) + ccol * cloud[..., None] * 0.75
    ridge = 0.035 + 0.03 * np.sin(AZ[0] * 3.0 + 1.0) + 0.02 * np.sin(AZ[0] * 7.3) + 0.012 * np.sin(AZ[0] * 17.0 + 2.0)
    R1 = ridge[None, :] > EL
    sky = np.where(R1[..., None], sky * 0.25 + np.array([44, 36, 52.0]) * 0.75, sky)
    sky = np.where((EL < -0.005)[..., None], np.array([40, 34, 36.0]), sky)
    save_png("sky_dusk.png", sky)

# ---------------------------------------------------------------- メッシュ
def mesh_ground():
    xs = axis_samples(-280, 280, -30, 30); zs = axis_samples(-280, 340, -30, 40)
    X, Z = np.meshgrid(xs, zs); Hh = ground_h(X, Z)
    m = Mesh(); idx = np.zeros(X.shape, int)
    e = 0.5
    hx = (ground_h(X + e, Z) - ground_h(X - e, Z)) / (2 * e); hz = (ground_h(X, Z + e) - ground_h(X, Z - e)) / (2 * e)
    for i in range(X.shape[0]):
        for j in range(X.shape[1]):
            n = nrm([-hx[i, j], 1, -hz[i, j]])
            idx[i, j] = m.vert((X[i, j], Hh[i, j], Z[i, j]), n, (X[i, j] / 4.0, Z[i, j] / 4.0))
    # 道の跡(入口から道路へ): 主人公が歩いた土の道
    path = np.array([[PORTAL_X, PORTAL_Z + 1.5], [-3.0, -4.0], [0.0, 0.5], [4.0, 4.5], [7.0, 7.0]])
    def near_path(px, pz):
        best = 1e9
        for a, b in zip(path[:-1], path[1:]):
            ab = b - a; t = np.clip(((px - a[0]) * ab[0] + (pz - a[1]) * ab[1]) / (ab @ ab), 0, 1)
            q = a + ab * t; best = min(best, math.hypot(px - q[0], pz - q[1]))
        return best
    for i in range(X.shape[0] - 1):
        for j in range(X.shape[1] - 1):
            cx = (X[i, j] + X[i, j + 1]) * 0.5; cz = (Z[i, j] + Z[i + 1, j]) * 0.5
            if abs(cx - ROAD_X) < ROAD_HW - 0.3 and -270 < cz < 330: continue         # 道路の下(道路のメッシュで隠れる)
            mat = "grass"
            if abs(cx - ROAD_X) < ROAD_HW + 1.1: mat = "gravel"                      # 路肩
            elif abs(cx - PORTAL_X) < 6.5 and PORTAL_Z - 1.5 < cz < PORTAL_Z + 6.0: mat = "dirt"
            m.quad(idx[i, j], idx[i, j + 1], idx[i + 1, j + 1], idx[i + 1, j], mat)
    with open(f"{OUT}/ground.mtl", "w") as f:
        for nm in ("grass", "dirt", "gravel"):
            f.write(f"newmtl {nm}\nKa 1 1 1\nKd 1 1 1\nKs 0 0 0\nNs 1\nmap_Kd {nm}.png\n\n")
    m.write(f"{OUT}/ground.obj", "ground.mtl", {"grass": "grass", "dirt": "dirt", "gravel": "gravel"})

def mesh_path():
    """入口から道路へ続く、踏みならされた土の道(地形の上に少し浮かせた帯)"""
    pts = np.array([[PORTAL_X, PORTAL_Z + 4.2], [-4.2, -3.6], [-1.6, -0.2], [1.6, 2.6], [4.6, 5.0], [7.2, 6.6]])
    # なめらかに(Catmull-Rom)
    sm = []
    for i in range(len(pts) - 1):
        p0 = pts[max(0, i - 1)]; p1 = pts[i]; p2 = pts[i + 1]; p3 = pts[min(len(pts) - 1, i + 2)]
        for k in range(8):
            u = k / 8
            sm.append(0.5 * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u + (-p0 + 3 * p1 - 3 * p2 + p3) * u ** 3))
    sm.append(pts[-1]); sm = np.array(sm)
    m = Mesh(); acc = 0.0; prev = None
    for i, p in enumerate(sm):
        d = sm[min(i + 1, len(sm) - 1)] - sm[max(i - 1, 0)]; d /= np.linalg.norm(d); nx = np.array([d[1], -d[0]])
        if i: acc += np.linalg.norm(p - sm[i - 1])
        w = 0.75 + 0.2 * math.sin(i * 0.9) + (0.5 if i < 4 else 0.0)
        a = p - nx * w; b = p + nx * w
        va = m.vert((a[0], float(ground_h(a[0], a[1])) + 0.025, a[1]), (0, 1, 0), (0, acc / 2.5))
        vb = m.vert((b[0], float(ground_h(b[0], b[1])) + 0.025, b[1]), (0, 1, 0), (0.6, acc / 2.5))
        if prev: m.quad(prev[0], prev[1], vb, va, "dirt")
        prev = (va, vb)
    mtl("dirtpath", "dirt.png"); m.write(f"{OUT}/path.obj", "dirtpath.mtl", {"dirt": "dirtpath"})

def mesh_road():
    m = Mesh(); y = 0.03
    zs = np.arange(-270, 331, 10.0)
    for k in range(len(zs) - 1):
        z0, z1 = zs[k], zs[k + 1]
        a = m.vert((ROAD_X - ROAD_HW, y, z0), (0, 1, 0), (0, z0 / 14.0)); b = m.vert((ROAD_X + ROAD_HW, y, z0), (0, 1, 0), (1, z0 / 14.0))
        c = m.vert((ROAD_X + ROAD_HW, y, z1), (0, 1, 0), (1, z1 / 14.0)); d = m.vert((ROAD_X - ROAD_HW, y, z1), (0, 1, 0), (0, z1 / 14.0))
        m.quad(a, b, c, d, "road")
    mtl("road", "road.png"); m.write(f"{OUT}/road.obj", "road.mtl", {"road": "road"})

def arch_pts(n=24):
    """入口の穴の輪郭(下の左 → 上の円弧 → 下の右)"""
    w, h = PORTAL_W / 2, PORTAL_H; r = w; sh = h - r
    pts = [(-w, 0.0)]
    for i in range(n + 1):
        a = math.pi - math.pi * i / n
        pts.append((r * math.cos(a), sh + r * math.sin(a)))
    pts.append((w, 0.0))
    return pts

def mesh_portal():
    """坑門(コンクリートの壁に半円の穴)+ 袖の壁 + 上の笠石 + 中の暗いトンネル"""
    m = Mesh(); dark = Mesh()
    W, H, T = 11.0, 6.6, 1.0
    zf = PORTAL_Z; zb = PORTAL_Z - T
    hole = arch_pts()
    # 正面: 穴の輪郭の各点を、外枠の対応する点と結ぶ(リングで埋める)
    def outer_for(p):
        x, y = p
        if y <= 0.01: return (-W / 2 if x < 0 else W / 2, 0.0)
        a = math.atan2(y - (PORTAL_H - PORTAL_W / 2), x)
        # 外枠の長方形へ同じ向きで伸ばす
        cx, cy = 0.0, PORTAL_H - PORTAL_W / 2
        dx, dy = math.cos(a), math.sin(a)
        ts = []
        if dx > 1e-6: ts.append((W / 2 - cx) / dx)
        if dx < -1e-6: ts.append((-W / 2 - cx) / dx)
        if dy > 1e-6: ts.append((H - cy) / dy)
        t = min(ts) if ts else 0
        return (cx + dx * t, cy + dy * t)
    for zz, nz in ((zf, 1.0), (zb, -1.0)):
        ring_in = [m.vert((PORTAL_X + x, y, zz), (0, 0, nz), ((x + W / 2) / 3.0, y / 3.0)) for x, y in hole]
        outs = [outer_for(p) for p in hole]
        ring_out = [m.vert((PORTAL_X + x, y, zz), (0, 0, nz), ((x + W / 2) / 3.0, y / 3.0)) for x, y in outs]
        for k in range(len(hole) - 1): m.quad(ring_in[k], ring_out[k], ring_out[k + 1], ring_in[k + 1], "concrete")
        # 外枠の角: 左の辺 → 上の辺、上の辺 → 右の辺 に変わる所に三角を足す
        cL = m.vert((PORTAL_X - W / 2, H, zz), (0, 0, nz), (0, H / 3.0)); cR = m.vert((PORTAL_X + W / 2, H, zz), (0, 0, nz), (W / 3.0, H / 3.0))
        for k in range(len(outs) - 1):
            p, q = outs[k], outs[k + 1]
            if abs(p[0] + W / 2) < 1e-4 and abs(q[1] - H) < 1e-4 and abs(q[0] + W / 2) > 1e-4: m.tri(ring_out[k], cL, ring_out[k + 1], "concrete")
            if abs(p[1] - H) < 1e-4 and abs(q[0] - W / 2) < 1e-4 and abs(p[0] - W / 2) > 1e-4: m.tri(ring_out[k], cR, ring_out[k + 1], "concrete")
    # 穴の内側(壁の厚みの部分)
    for k in range(len(hole) - 1):
        (xa, ya), (xb, yb) = hole[k], hole[k + 1]
        n = -nrm([-(yb - ya), (xb - xa), 0])
        a = m.vert((PORTAL_X + xa, ya, zf), n, (k * 0.3, 0)); b = m.vert((PORTAL_X + xb, yb, zf), n, ((k + 1) * 0.3, 0))
        c = m.vert((PORTAL_X + xb, yb, zb), n, ((k + 1) * 0.3, 0.33)); d = m.vert((PORTAL_X + xa, ya, zb), n, (k * 0.3, 0.33))
        m.quad(a, b, c, d, "concrete")
    # 上面・側面
    box(m, (PORTAL_X, H + 0.2, zf - T / 2 + 0.1), (W + 0.6, 0.4, T + 0.5), "concrete", 1 / 3.0)   # 笠石
    for sg in (-1, 1):
        box(m, (PORTAL_X + sg * (W / 2 + 0.01), H / 2, zf - T / 2), (0.02, H, T), "concrete", 1 / 3.0)
    # 袖の壁(前へ斜めに開き、先へ行くほど低い)
    for sg in (-1, 1):
        x0 = PORTAL_X + sg * (W / 2 - 0.4); z0 = zf
        L = 5.5; ang = math.radians(25) * sg
        x1 = x0 + math.sin(ang) * L; z1 = z0 + math.cos(ang) * L
        th = 0.6; nx, nz = math.cos(ang), -math.sin(ang)
        for k in range(8):
            u0, u1 = k / 8, (k + 1) / 8
            h0, h1 = 6.2 - 5.3 * u0, 6.2 - 5.3 * u1
            pa = np.array([x0 + (x1 - x0) * u0, z0 + (z1 - z0) * u0]); pb = np.array([x0 + (x1 - x0) * u1, z0 + (z1 - z0) * u1])
            for side in (-1, 1):
                o = np.array([nx, nz]) * th / 2 * side
                a = m.vert((pa[0] + o[0], 0, pa[1] + o[1]), (nx * side, 0, nz * side), (u0 * L / 3, 0))
                b = m.vert((pb[0] + o[0], 0, pb[1] + o[1]), (nx * side, 0, nz * side), (u1 * L / 3, 0))
                c = m.vert((pb[0] + o[0], h1, pb[1] + o[1]), (nx * side, 0, nz * side), (u1 * L / 3, h1 / 3))
                d = m.vert((pa[0] + o[0], h0, pa[1] + o[1]), (nx * side, 0, nz * side), (u0 * L / 3, h0 / 3))
                m.quad(a, b, c, d, "concrete")
            o = np.array([nx, nz]) * th / 2
            a = m.vert((pa[0] - o[0], h0, pa[1] - o[1]), (0, 1, 0), (0, u0)); b = m.vert((pa[0] + o[0], h0, pa[1] + o[1]), (0, 1, 0), (0.2, u0))
            c = m.vert((pb[0] + o[0], h1, pb[1] + o[1]), (0, 1, 0), (0.2, u1)); d = m.vert((pb[0] - o[0], h1, pb[1] - o[1]), (0, 1, 0), (0, u1))
            m.quad(a, b, c, d, "concrete")
    with open(f"{OUT}/portal.mtl", "w") as f:
        f.write("newmtl concrete\nKa 1 1 1\nKd 1 1 1\nKs 0 0 0\nNs 1\nmap_Kd concrete.png\n")
    m.write(f"{OUT}/portal.obj", "portal.mtl", {"concrete": "concrete"})
    # 中の暗いトンネル(穴の奥 7m)
    depth = 7.0
    for k in range(len(hole) - 1):
        (xa, ya), (xb, yb) = hole[k], hole[k + 1]
        n = nrm([-(yb - ya), (xb - xa), 0]) * -1
        a = dark.vert((PORTAL_X + xa, ya, zb + 0.02), n, (0, 0)); b = dark.vert((PORTAL_X + xb, yb, zb + 0.02), n, (1, 0))
        c = dark.vert((PORTAL_X + xb, yb, zb - depth), n, (1, 1)); d = dark.vert((PORTAL_X + xa, ya, zb - depth), n, (0, 1))
        dark.quad(a, b, c, d, "dark")
    w = PORTAL_W / 2
    a = dark.vert((PORTAL_X - w, 0.01, zf), (0, 1, 0), (0, 0)); b = dark.vert((PORTAL_X + w, 0.01, zf), (0, 1, 0), (1, 0))
    c = dark.vert((PORTAL_X + w, 0.01, zb - depth), (0, 1, 0), (1, 1)); d = dark.vert((PORTAL_X - w, 0.01, zb - depth), (0, 1, 0), (0, 1))
    dark.quad(a, b, c, d, "dark")
    # 奥の壁
    pts = [dark.vert((PORTAL_X + x, y, zb - depth), (0, 0, 1), (0, 0)) for x, y in hole]
    for k in range(1, len(pts) - 1): dark.tri(pts[0], pts[k], pts[k + 1], "dark")
    mtl("dark", "dark.png"); dark.write(f"{OUT}/portal_dark.obj", "dark.mtl", {"dark": "dark"})

def mesh_rubble_face():
    """入口をふさぐがれきの面(崩れるにつれて上へ伸ばして使う: 高さ1 で作る)"""
    m = Mesh(); nx, ny = 14, 10
    w = PORTAL_W / 2 + 0.1
    P = np.zeros((ny + 1, nx + 1, 3)); idx = np.zeros((ny + 1, nx + 1), int)
    for i in range(ny + 1):
        for j in range(nx + 1):
            u, v = j / nx, i / ny
            bump = 0.35 * math.sin(u * 17.0 + v * 5.0) * math.sin(v * 11.0 + 1.0) + 0.2 * math.sin(u * 41.0 + v * 23.0)
            z = PORTAL_Z - 0.35 + bump * 0.6 + (1 - v) * 0.6
            P[i, j] = (PORTAL_X - w + 2 * w * u, v, z)
    for i in range(ny + 1):
        for j in range(nx + 1):
            idx[i, j] = m.vert(P[i, j], (0, 0.3, 1.0), (j / nx * 2, i / ny * 2))
    for i in range(ny):
        for j in range(nx): m.quad(idx[i, j], idx[i, j + 1], idx[i + 1, j + 1], idx[i + 1, j], "rock")
    mtl("rock", "rock.png"); m.write(f"{OUT}/rubble_face.obj", "rock.mtl", {"rock": "rock"})

def mesh_rocks():
    """でこぼこの岩(3種)。大きさ 1m 前後、底は y=0"""
    # 正二十面体を細かくして、ゆがめる
    t = (1 + 5 ** 0.5) / 2
    V0 = [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]
    F0 = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8),
          (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    def sub(V, F):
        V = [np.array(v, float) / np.linalg.norm(v) for v in V]; cache = {}
        def mid(a, b):
            k = (min(a, b), max(a, b))
            if k not in cache: V.append(nrm(V[a] + V[b])); cache[k] = len(V) - 1
            return cache[k]
        NF = []
        for a, b, c in F:
            ab, bc, ca = mid(a, b), mid(b, c), mid(c, a); NF += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        return V, NF
    V, F = sub(V0, F0); V, F = sub(V, F)
    for r, (sx, sy, sz, seed) in enumerate([(0.6, 0.42, 0.5, 1), (0.55, 0.5, 0.62, 2), (0.7, 0.35, 0.45, 3)]):
        rr = np.random.default_rng(seed); P = []
        ph = rr.random(6) * 6
        for v in V:
            d = 1 + 0.18 * math.sin(v[0] * 3 + ph[0]) * math.sin(v[1] * 4 + ph[1]) + 0.12 * math.sin(v[2] * 5 + ph[2]) + 0.06 * rr.standard_normal()
            # 平らな面(割れた岩)
            for pl in range(3):
                nn = nrm(rr.standard_normal(3)); dd = v @ nn
                if dd > 0.55: d *= 0.55 / dd + (1 - 0.55 / dd) * 0.15
            P.append(v * d * np.array([sx, sy, sz]))
        P = np.array(P); P[:, 1] -= P[:, 1].min()
        N = np.zeros_like(P)
        for a, b, c in F:
            fn = np.cross(P[b] - P[a], P[c] - P[a]); N[a] += fn; N[b] += fn; N[c] += fn
        m = Mesh()
        ids = [m.vert(P[i], nrm(N[i]) if (N[i] @ (P[i] - P.mean(0))) >= 0 else -nrm(N[i]), (P[i][0] + P[i][2] * 0.5, P[i][1] + P[i][2] * 0.3)) for i in range(len(P))]
        for a, b, c in F: m.tri(ids[a], ids[b], ids[c], "rock")
        m.write(f"{OUT}/rock_{r}.obj", "rock.mtl", {"rock": "rock"})

def mesh_sky(name="sky"):
    m = Mesh(); R = 600.0; nu, nv = 48, 24
    idx = {}
    for i in range(nv + 1):
        el = math.pi / 2 - math.pi * i / nv
        for j in range(nu + 1):
            az = -math.pi + 2 * math.pi * j / nu
            d = np.array([math.cos(el) * math.sin(az), math.sin(el), math.cos(el) * math.cos(az)])
            idx[i, j] = m.vert(d * R, -d, (j / nu, i / nv))
    for i in range(nv):
        for j in range(nu): m.quad(idx[i, j], idx[i, j + 1], idx[i + 1, j + 1], idx[i + 1, j], "sky")
    mtl(name, name + ".png"); m.write(f"{OUT}/{name}.obj", name + ".mtl", {"sky": name})

def lathe(m, prof, segs, mat, y0=0.0):
    """回転体: prof = [(半径, 高さ)...] を Y 軸のまわりに回す"""
    rings = []
    for (r, y) in prof:
        rings.append([m.vert((r * math.sin(2 * math.pi * k / segs), y0 + y, r * math.cos(2 * math.pi * k / segs)), (math.sin(2 * math.pi * k / segs), 0.35, math.cos(2 * math.pi * k / segs)), (k / segs, y)) for k in range(segs + 1)])
    for a, b in zip(rings[:-1], rings[1:]):
        for k in range(segs): m.quad(a[k], a[k + 1], b[k + 1], b[k], mat)

def mesh_trees():
    m = Mesh()
    lathe(m, [(0.16, 0), (0.12, 2.2)], 7, "t")
    m.write(f"{OUT}/tree_trunk.obj")
    m = Mesh()                                                     # 針葉樹(3段の円すい)
    for k, (r, y0, h) in enumerate([(1.7, 1.4, 2.6), (1.35, 2.8, 2.4), (0.95, 4.1, 2.2)]):
        lathe(m, [(0.05, 0), (r, 0.25), (r * 0.92, 0.55), (0.03, h)], 9, "l", y0 - 0.25)
    m.write(f"{OUT}/tree_leaves.obj")
    m = Mesh()                                                     # 丸い木の葉
    lathe(m, [(0.05, 0.0), (1.2, 0.5), (1.6, 1.3), (1.4, 2.1), (0.8, 2.7), (0.05, 3.0)], 10, "b", 1.6)
    m.write(f"{OUT}/tree_round.obj")

def mesh_box():
    m = Mesh(); box(m, (0, 0, 0), (1, 1, 1)); m.write(f"{OUT}/box.obj")

def mesh_car():
    """日本のパトカー風のセダン(長さ 4.7m, 幅 1.75m)。下半分(黒)/ 上半分と屋根(白)/ 窓(暗いガラス)。前は +Z"""
    W = 1.75
    lower = [(-2.35, 0.30), (-2.38, 0.62), (-2.25, 0.86), (-1.20, 0.92), (1.25, 0.92), (2.30, 0.80), (2.38, 0.55), (2.33, 0.30)]
    upper = [(-2.25, 0.86), (-2.30, 1.0), (-1.20, 1.0), (-0.85, 1.42), (0.55, 1.44), (1.05, 1.0), (2.30, 0.98), (2.30, 0.80), (1.25, 0.92), (-1.20, 0.92)]
    def extrude(prof, half, mat, m, inset=0.0):
        prof = [(z, y) for z, y in prof]
        n = len(prof)
        L = [m.vert((-half, y, z), (-1, 0, 0), (z, y)) for z, y in prof]
        Rr = [m.vert((half, y, z), (1, 0, 0), (z, y)) for z, y in prof]
        c = np.mean(prof, 0)
        cl = m.vert((-half, c[1], c[0]), (-1, 0, 0), (0, 0)); cr = m.vert((half, c[1], c[0]), (1, 0, 0), (0, 0))
        for k in range(n):
            m.tri(cl, L[k], L[(k + 1) % n], mat); m.tri(cr, Rr[(k + 1) % n], Rr[k], mat)
            (z0, y0), (z1, y1) = prof[k], prof[(k + 1) % n]
            nn = nrm([0, -(z1 - z0), (y1 - y0)])
            if nn[1] * 0 + (nn @ np.array([0, y0 - c[1], z0 - c[0]])) < 0: nn = -nn
            a = m.vert((-half + inset, y0, z0), nn, (0, 0)); b = m.vert((half - inset, y0, z0), nn, (1, 0))
            cc = m.vert((half - inset, y1, z1), nn, (1, 1)); d = m.vert((-half + inset, y1, z1), nn, (0, 1))
            m.quad(a, b, cc, d, mat)
    m = Mesh(); extrude(lower, W / 2, "m", m); m.write(f"{OUT}/car_lower.obj")
    m = Mesh(); extrude(upper, W / 2 - 0.02, "m", m); m.write(f"{OUT}/car_upper.obj")
    # 窓: 少し外へ出したガラス(横の窓 + 前後)
    m = Mesh()
    win = [(-1.12, 0.99), (-0.82, 1.36), (0.50, 1.38), (0.96, 0.99)]
    extrude(win, W / 2 - 0.0, "m", m)
    m.write(f"{OUT}/car_glass.obj")

def placements():
    """木の位置(C++ に貼る表)"""
    r = np.random.default_rng(77); out = []
    tries = 0
    while len(out) < 170 and tries < 5000:
        tries += 1
        x = r.uniform(-160, 160); z = r.uniform(-120, 260)
        if abs(x - ROAD_X) < 9: continue
        if -14 < x < 9 and -12 < z < 24: continue                     # 画面の手前は空ける
        if abs(x - PORTAL_X) < 9 and -16 < z < 0: continue
        if x > 0 and z > 120 and abs(x - ROAD_X) < 20: continue         # 道の先は見通す
        kind = 0 if r.random() < 0.65 else 1
        s = r.uniform(0.8, 1.5) * (1.3 if abs(x) > 60 else 1.0)
        out.append((round(x, 1), round(float(ground_h(x, z)), 2), round(z, 1), kind, round(s, 2), round(r.uniform(0, 6.28), 2)))
    # 入口の上の丘に何本か
    for x, z in [(-10.5, -14.5), (-3.0, -15.5), (-7.5, -17.0), (-13.0, -12.5), (0.5, -13.0), (-1.0, -19.0)]:
        out.append((x, round(float(ground_h(x, z)), 2), z, 0, round(r.uniform(0.9, 1.3), 2), round(r.uniform(0, 6.28), 2)))
    with open(f"{OUT}/../../../EndingTrees.inl", "w", encoding="utf-8-sig") as f:
        f.write("// make_surface.py が作る: エンディングの木 { x, y, z, 種類(0 針葉樹 / 1 丸い木), 大きさ, 向き }\n")
        for t in out: f.write("{ %.1ff, %.2ff, %.1ff, %d, %.2ff, %.2ff },\n" % t)
    print("trees", len(out))

tex_grass(); tex_dirt(); tex_gravel(); tex_road(); tex_concrete(); tex_rock(); tex_dark(); tex_sky(); tex_sky_dusk()
mesh_ground(); mesh_path(); mesh_road(); mesh_portal(); mesh_rubble_face(); mesh_rocks(); mesh_sky(); mesh_sky("sky_dusk"); mesh_trees(); mesh_box(); mesh_car()
placements()
