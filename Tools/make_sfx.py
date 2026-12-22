"""効果音・BGM の追加分を合成し、既存の音の残響を減らす
使い方: python3 make_sfx.py <元の音フォルダ(加工前のコピー)> <出力フォルダ>
  ・ライト / 地下トンネルBGM / 下水道の音 / 食われるときの叫び / 回想BGM / ボス登場
  ・足音・クモ・捕まった音・BGM の残響(反響)を削る
"""
import sys, numpy as np
from scipy import signal
from scipy.io import wavfile
import pyloudnorm as pyln

SR = 44100
ORIG, OUT = sys.argv[1], sys.argv[2]
rng = np.random.default_rng(11)
METER = pyln.Meter(SR)

# ---------------- 道具 ----------------
def t_(sec): return np.arange(int(sec * SR)) / SR
def st(m, pan=0.0):
    a = (pan + 1) * np.pi / 4
    return np.stack([m * np.cos(a), m * np.sin(a)], 1)
def sos(kind, f, o=2): return signal.butter(o, f, kind, fs=SR, output='sos')
def lp(x, f, o=2): return signal.sosfilt(sos('low', f, o), x, axis=0)
def hp(x, f, o=2): return signal.sosfilt(sos('high', f, o), x, axis=0)
def bp(x, a, b, o=2): return signal.sosfilt(sos('band', [a, b], o), x, axis=0)
def reson(x, f, bw):                     # 共鳴(フォルマント)
    r = np.exp(-np.pi * bw / SR); th = 2 * np.pi * f / SR
    return signal.lfilter([1 - r], [1, -2 * r * np.cos(th), r * r], x, axis=0)
def add(buf, x, at):
    i = int(at * SR); n = min(len(x), len(buf) - i)
    if n > 0: buf[i:i + n] += x[:n]
def noise(n, ch=1): return rng.standard_normal((n, ch) if ch > 1 else n)
def env_ad(n, a, d):                     # 立ち上がり a 秒、減衰の速さ d
    tt = np.arange(n) / SR
    return (1 - np.exp(-tt / max(a, 1e-4))) * np.exp(-tt * d)
def room(x, sec=0.6, wet=0.15, damp=4000, seed=1):     # ごく短い響き(反響は控えめ)
    r = np.random.default_rng(seed); n = int(sec * SR); tt = np.arange(n) / SR
    e = np.exp(-6.9 * tt / sec)
    ir = np.stack([lp(r.standard_normal(n), damp) * e, lp(r.standard_normal(n), damp) * e], 1)
    ir[: int(0.006 * SR)] = 0; ir /= np.sqrt((ir ** 2).sum(0, keepdims=True))
    if x.ndim == 1: x = st(x)
    y = np.stack([signal.fftconvolve(x[:, c], ir[:, c]) for c in range(2)], 1)
    out = np.zeros_like(y); out[: len(x)] = x * (1 - wet) ** 0.5
    return out + y * wet ** 0.5
def loop_xf(x, n, xf=2.0):               # 長さ n のループに(終わりを頭へクロスフェード)
    k = int(xf * SR); y = x[:n].copy(); tail = x[n:n + k]; m = len(tail)
    f = np.linspace(0, 1, m)[:, None] if x.ndim > 1 else np.linspace(0, 1, m)
    y[:m] = y[:m] * np.sin(f * np.pi / 2) + tail * np.cos(f * np.pi / 2)
    return y
def wrap(ev, n):                         # 出来事の残響を頭へ回す
    e = ev[:n].copy(); r = ev[n:2 * n]; e[:len(r)] += r; return e
def fade_out(x, sec):
    k = int(sec * SR); x = x.copy(); x[-k:] *= np.linspace(1, 0, k)[:, None] if x.ndim > 1 else np.linspace(1, 0, k); return x
def fade_in(x, sec):
    k = int(sec * SR); x = x.copy(); x[:k] *= np.linspace(0, 1, k)[:, None] if x.ndim > 1 else np.linspace(0, 1, k); return x
def load(name):
    sr, x = wavfile.read(f"{ORIG}/{name}.wav"); x = x.astype(np.float64) / 32768
    return st(x) if x.ndim == 1 else x
def resample(x, ratio):                  # ratio < 1 で低く・長く
    n = int(len(x) / ratio)
    return signal.resample(x, n, axis=0)

def save(name, x, lufs=None, peak_db=-3.0):
    if x.ndim == 1: x = st(x)
    if lufs is not None and len(x) > SR * 0.5:
        cur = METER.integrated_loudness(x)
        x = x * 10 ** ((lufs - cur) / 20)
    else:
        x = x / (np.abs(x).max() + 1e-12) * 10 ** (peak_db / 20)
    pk = np.abs(x).max()
    if pk > 0.95: x *= 0.95 / pk
    wavfile.write(f"{OUT}/{name}.wav", SR, (np.clip(x, -1, 1) * 32767).astype(np.int16))
    lv = METER.integrated_loudness(x) if len(x) > SR * 0.5 else float('nan')
    print(f"{name:24s} {len(x) / SR:6.2f}s  {lv:6.1f} LUFS  peak {20 * np.log10(np.abs(x).max()):5.1f} dB")

# ================= 残響を減らす(エキスパンダー) =================
def dereverb(x, depth_db=14.0, ratio=2.5, look_sec=0.6, rel=0.05):
    """その場の音量(look_sec の平均)より下がった部分 = 響きの尾 を下げる。アタックは残す"""
    m = np.abs(x).max(1) if x.ndim > 1 else np.abs(x)
    a_at, a_rl = np.exp(-1 / (0.002 * SR)), np.exp(-1 / (rel * SR))
    env = signal.lfilter([1 - a_rl], [1, -a_rl], m)                 # 速い包絡(ゆっくり下がる)
    env = np.maximum(env, signal.lfilter([1 - a_at], [1, -a_at], m))
    k = int(look_sec * SR)
    ref = np.sqrt(np.convolve(m ** 2, np.ones(k) / k, 'same')) * 1.2 + 1e-6    # その場の平均
    over = 20 * np.log10(env / ref + 1e-9)
    red = np.clip(-over, 0, None) * (ratio - 1)
    red = np.minimum(red, depth_db)
    g = 10 ** (-red / 20)
    g = signal.filtfilt([1 - 0.995], [1, -0.995], g)                  # なめらかに
    return x * (g[:, None] if x.ndim > 1 else g)

def tail_cut(x, keep_sec, fade_sec):    # 単発音: 一番大きい所から keep 秒後に短く消す
    m = np.abs(x).max(1); pk = int(np.argmax(m))
    a = pk + int(keep_sec * SR); b = a + int(fade_sec * SR)
    if a >= len(x): return x
    b = min(b, len(x)); y = x[:b].copy()
    y[a:b] *= (np.linspace(1, 0, b - a) ** 2)[:, None]
    return y

def process_existing():
    for i in range(1, 5):                                     # 足音: 床鳴りの尾を短く
        x = load(f"se_step_{i}")
        x = tail_cut(dereverb(x, 18, 3.0, 0.15, 0.02), 0.09, 0.08)
        save(f"se_step_{i}", x, peak_db=-4.0)
    x = load("se_spider_attack"); save("se_spider_attack", tail_cut(dereverb(x, 14, 2.5, 0.5), 1.1, 0.5), lufs=-16)
    x = load("se_boss_attack");   save("se_boss_attack",   tail_cut(dereverb(x, 14, 2.5, 0.5), 0.9, 0.4), lufs=-16)
    x = load("se_enemy_notice");  save("se_enemy_notice",  tail_cut(dereverb(x, 12, 2.0, 0.4), 0.45, 0.2), lufs=-16)
    # クモの足音ループ: 1歩ごとの響きを削る(ループのつなぎ目はそのまま)
    x = load("se_spider_walk"); n = len(x)
    y = dereverb(np.concatenate([x, x, x]), 16, 3.0, 0.25, 0.02)[n:2 * n]
    save("se_spider_walk", y, lufs=-18)
    # ボスの足音: 同じ音を重ねると反響のように聞こえるので、低く重い別の音にする
    b = resample(y, 0.72); nb0 = len(b); b = lp(np.concatenate([b, b, b]), 2600, 4)[nb0:2 * nb0]   # 輪のままこもらせる
    nb = len(b); tt = np.arange(nb) / SR
    thud = np.zeros(nb)                                          # 重い足の「ドス」を4拍
    for k in range(4):
        i = int(k * nb / 4); seg = env_ad(int(0.3 * SR), 0.002, 14) * np.sin(2 * np.pi * 52 * t_(0.3) * (1 + 0.5 * np.exp(-t_(0.3) * 30)))
        add(thud, seg * 0.5, i / SR)
    save("se_boss_walk", b + st(thud), lufs=-17)
    # BGM: 響きの尾を少しだけ下げる(音楽なので控えめ)
    for nm, lu in [("bgm_chase", -17.5), ("bgm_facility", -19.0)]:
        x = load(nm); save(nm, dereverb(x, 7.0, 1.6, 0.8, 0.08), lufs=lu)

# ================= ライト =================
def click(f_body=2300, bright=6000, dur=0.06):
    n = int(dur * SR)
    tick = bp(noise(n), 1500, min(bright, 16000)) * env_ad(n, 0.0002, 220)
    body = np.sin(2 * np.pi * f_body * t_(dur)) * env_ad(n, 0.0003, 120) * 0.5
    return tick + body
def flashlight():
    n = int(0.5 * SR); on = np.zeros(n)
    add(on, click(2100, 7000) * 0.8, 0.0)       # 押し込み
    add(on, click(2900, 9000) * 1.0, 0.035)     # カチッ(はまる)
    tt = t_(0.42); hum = (np.sin(2 * np.pi * 120 * tt) + 0.4 * np.sin(2 * np.pi * 240 * tt) + 0.2 * signal.square(2 * np.pi * 60 * tt))
    hum = lp(hum, 3000) * env_ad(len(tt), 0.02, 9) * 0.05
    flick = np.ones(len(tt)); flick[int(0.03 * SR):int(0.05 * SR)] = 0.2; flick[int(0.08 * SR):int(0.09 * SR)] = 0.4   # 一瞬またたく
    add(on, hum * flick, 0.04)
    save("se_flashlight_on", room(on, 0.25, 0.08), peak_db=-5)
    off = np.zeros(int(0.3 * SR))
    add(off, click(1700, 5000) * 0.9, 0.0); add(off, click(2500, 7000) * 0.7, 0.028)
    save("se_flashlight_off", room(off, 0.25, 0.08), peak_db=-6)
    # 点いている間のかすかなジー音(4秒ループ)
    L = 4.0; tt = t_(L)
    h = 0.6 * np.sin(2 * np.pi * 120 * tt) + 0.25 * np.sin(2 * np.pi * 240 * tt) + 0.12 * np.sin(2 * np.pi * 360 * tt)
    h = h * (1 + 0.15 * np.sin(2 * np.pi * 0.5 * tt)) + 0.05 * hp(noise(len(tt)), 4000)
    for k in range(5):                                            # 接触の小さなジジッ
        i = int(rng.uniform(0.3, L - 0.3) * SR); m = int(0.03 * SR); h[i:i + m] += hp(noise(m), 2500) * 0.6 * np.hanning(m)
    save("se_flashlight_hum", st(h, 0), lufs=-34)

# ================= 地下トンネル BGM (響き少なめ) =================
def bowed(freq, dur, amp=1.0, vib=0.004):   # 弓でこする弦(チェロのような)
    tt = t_(dur); f = freq * (1 + vib * np.sin(2 * np.pi * 5.2 * tt + rng.uniform(0, 6))) * (1 + 0.002 * np.sin(2 * np.pi * 0.3 * tt))
    ph = 2 * np.pi * np.cumsum(f) / SR
    x = sum(np.sin(k * ph) / k ** 1.1 for k in range(1, 16) if k * freq < 9000)
    x = lp(x, 1800) + 0.04 * bp(noise(len(tt)), 1500, 5000)       # 弓のこすれ
    e = np.minimum(1, tt / (dur * 0.35)) * np.minimum(1, (dur - tt) / (dur * 0.35))
    return x * e ** 1.5 * amp
def tunnel_bgm():
    L = 64.0; T = L + 8; n = int(T * SR); bed = np.zeros((n, 2)); ev = np.zeros((n, 2)); tt = t_(T)
    # 低い持続(D1 + A1)、ゆっくり脈打つ
    pulse = 0.6 + 0.4 * np.sin(2 * np.pi * tt / 8.0) ** 2
    for f, a, p in [(36.71, 0.35, 0), (55.0, 0.18, -0.3), (73.42, 0.08, 0.3)]:
        f = round(f * T) / T; bed += st(a * np.sin(2 * np.pi * f * tt) * pulse, p)
    bed += np.stack([lp(noise(n), 260) for _ in range(2)], 1) * 0.06
    # ぶつかり合う弦(半音で重なる): D2-E♭2 / A1-B♭1 / F2-G♭2 ...
    chords = [(0, [(73.42, 0), (77.78, 0.3)]), (16, [(55.0, -0.2), (58.27, 0.2), (110, 0)]),
              (32, [(87.31, 0.2), (92.5, -0.2)]), (48, [(73.42, 0), (77.78, -0.3), (146.8, 0.1)])]
    for at, notes in chords:
        for f, p in notes: add(ev, st(bowed(f, 15.0, 0.16), p), at + rng.uniform(0, 0.8))
    # 高いところで震える弦(遠い)
    for at in (10, 27, 42, 58):
        add(ev, st(bowed(rng.choice([587.3, 622.3, 698.5]), 5.0, 0.03, 0.012), rng.uniform(-0.7, 0.7)), at)
    # 金属をこする音・遠い打撃
    for at in (7.5, 23.0, 39.0, 53.5):
        d = 1.3; x = bp(noise(int(d * SR)), 900, 3500) * np.sin(np.pi * t_(d) / d) ** 2
        x *= 0.5 + 0.5 * np.sin(2 * np.pi * (7 + 4 * t_(d)) * t_(d)); add(ev, st(x * 0.05, rng.uniform(-0.8, 0.8)), at)
    for at in (4.0, 20.0, 36.0, 52.0):
        tk = t_(1.2); x = np.sin(2 * np.pi * 45 * tk * (1 + 0.6 * np.exp(-tk * 18))) * env_ad(len(tk), 0.003, 5)
        add(ev, st(x * 0.35), at)
    y = loop_xf(bed, int(L * SR), 3.0) + wrap(room(ev, 0.9, 0.18, 3000, 4), int(L * SR))
    save("bgm_tunnel", y, lufs=-19.5)

# ================= 環境音ループ =================
def amb_tunnel():
    L = 30.0; T = L + 3; n = int(T * SR); tt = t_(T)
    w = np.stack([lp(hp(noise(n), 90), 420) for _ in range(2)], 1) * (0.7 + 0.3 * np.sin(2 * np.pi * tt / 10.0))[:, None]
    r = np.stack([lp(noise(n), 70) for _ in range(2)], 1) * 2.0
    save("se_amb_tunnel", loop_xf(w + r, int(L * SR), 3.0), lufs=-30)
def amb_facility():
    L = 30.0; T = L + 3; n = int(T * SR); tt = t_(T)
    hum = 0.5 * np.sin(2 * np.pi * 50 * tt) + 0.25 * np.sin(2 * np.pi * 100 * tt) + 0.1 * np.sin(2 * np.pi * 150 * tt)
    vent = np.stack([bp(noise(n), 150, 900) for _ in range(2)], 1) * (0.8 + 0.2 * np.sin(2 * np.pi * tt / 6))[:, None]
    save("se_amb_facility", loop_xf(st(hum * 0.3) + vent * 0.5, int(L * SR), 3.0), lufs=-31)
def water_flow(n, bright=1.0):             # 流れる水: いくつもの帯域がざわざわ揺れる
    out = np.zeros((n, 2))
    for c in range(2):
        for lo, hi, a in [(120, 400, 0.8), (400, 1100, 0.6), (1100, 2600, 0.35 * bright), (2600, 6000, 0.15 * bright)]:
            b = bp(noise(n), lo, hi)
            am = lp(np.abs(noise(n)), 6 + lo / 200) * 3
            out[:, c] += b * (0.4 + am) * a
    return out
def plip(f0=900, dur=0.18):                # 水滴が水面に落ちる「ポチャ」
    tt = t_(dur); f = f0 * (1 + 1.2 * np.exp(-tt * 60))
    x = np.sin(2 * np.pi * np.cumsum(f) / SR) * env_ad(len(tt), 0.001, 30)
    return x + bp(noise(len(tt)), 2000, 8000) * env_ad(len(tt), 0.0005, 120) * 0.3
def amb_sewer():
    L = 30.0; T = L + 3; n = int(T * SR)
    bed = water_flow(n) * 0.5
    bed += np.stack([lp(noise(n), 90) for _ in range(2)], 1) * 1.5        # 管の中の低いうなり
    ev = np.zeros((n, 2))
    for k in range(16):
        add(ev, st(plip(rng.uniform(700, 1500)) * rng.uniform(0.05, 0.15), rng.uniform(-0.9, 0.9)), rng.uniform(0, L))
    y = loop_xf(bed, int(L * SR), 3.0) + wrap(room(ev, 0.7, 0.2, 3500, 8), int(L * SR))
    save("se_amb_sewer", y, lufs=-26)

# ================= 下水道ならではの単発音 =================
def sewer_oneshots():
    for i, f in enumerate([780, 1150]):
        x = np.zeros(int(0.6 * SR)); add(x, plip(f), 0.0); add(x, plip(f * 1.3, 0.1) * 0.3, 0.09)
        save(f"se_sewer_drip_{i + 1}", room(x, 0.5, 0.18, 3000, 20 + i), peak_db=-9)
    # 遠くの鉄管を叩く「カーン」(響きは短め)
    d = 1.8; tt = t_(d); x = np.zeros(len(tt))
    for r, a, dec in [(1, 1, 3.0), (2.32, 0.6, 4.5), (4.25, 0.35, 6), (6.63, 0.2, 9)]:
        x += a * np.sin(2 * np.pi * 310 * r * tt) * np.exp(-tt * dec)
    x = lp(x * (1 - np.exp(-tt * 3000)), 3500)
    x2 = np.zeros(len(tt)); add(x2, x, 0); add(x2, x * 0.4, 0.21)       # 2回ぶつかる
    save("se_sewer_pipe", room(x2, 0.6, 0.15, 3000, 22), peak_db=-10)
    # ゴボゴボ(泡)
    d = 1.6; x = np.zeros(int(d * SR))
    for k in range(14):
        tk = t_(0.07); f = rng.uniform(250, 600) * (1 + 2.5 * tk / 0.07)
        b = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.sin(np.pi * tk / 0.07) ** 2
        add(x, b * rng.uniform(0.3, 1), k * 0.09 + rng.uniform(0, 0.04))
    x = lp(x, 1800) + lp(noise(len(x)), 200) * np.sin(np.pi * t_(d) / d) * 0.6
    save("se_sewer_gurgle", room(x, 0.5, 0.15, 2500, 23), peak_db=-9)
    # ネズミの鳴き声(チチッ)
    x = np.zeros(int(0.9 * SR))
    for k, at in enumerate([0.0, 0.13, 0.5]):
        dk = rng.uniform(0.06, 0.1); tk = t_(dk)
        f = 3600 + 1400 * np.sin(np.pi * tk / dk) + 300 * np.sin(2 * np.pi * 70 * tk)
        s = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.sin(np.pi * tk / dk) ** 1.5
        add(x, s * (0.8 if k < 2 else 0.5), at)
    x += bp(noise(len(x)), 3000, 9000) * 0.02
    save("se_sewer_rat", room(x, 0.4, 0.12, 6000, 24), peak_db=-14)
    # 水の中を歩く足音
    for i in range(1, 5):
        step = load(f"se_step_{i}")
        step = tail_cut(dereverb(step, 18, 3.0, 0.15, 0.02), 0.09, 0.08)
        step = step / np.abs(step).max() * 0.6
        d = 0.42; n = int(d * SR); spl = bp(noise(n), 700, 7000) * env_ad(n, 0.004, 14) * 0.5
        spl += lp(noise(n), 500) * env_ad(n, 0.01, 10) * 0.6
        y = np.zeros((n, 2)); add(y, st(spl), 0.012); add(y, step[:n] * 0.7, 0)
        for k in range(4): add(y, st(plip(rng.uniform(1400, 2600), 0.06) * 0.12, rng.uniform(-0.5, 0.5)), 0.05 + rng.uniform(0, 0.25))
        save(f"se_step_sewer_{i}", y, peak_db=-4.5)
    # クモが水にもぐる / 水から這い出る
    d = 1.4; n = int(d * SR); x = np.zeros((n, 2)); tt = t_(d)
    add(x, st(bp(noise(n), 300, 6000) * env_ad(n, 0.003, 6)), 0)
    add(x, st(np.sin(2 * np.pi * np.cumsum(220 * np.exp(-tt * 3) + 50) / SR) * env_ad(n, 0.01, 5) * 0.8), 0.02)
    for k in range(10): add(x, st(plip(rng.uniform(300, 700), 0.08) * 0.25, rng.uniform(-0.6, 0.6)), 0.15 + k * 0.08)
    save("se_water_dive", room(x, 0.5, 0.12, 3000, 25), lufs=-17)
    d = 2.0; n = int(d * SR); tt = t_(d); x = np.zeros((n, 2))
    sheet = bp(noise(n), 500, 5000) * np.minimum(1, tt / 0.15) * np.exp(-tt * 1.6)
    add(x, st(sheet * 0.7), 0)
    for k in range(18): add(x, st(plip(rng.uniform(600, 1600), 0.12) * 0.2, rng.uniform(-0.7, 0.7)), 0.3 + rng.uniform(0, 1.5))
    save("se_water_emerge", room(x, 0.5, 0.12, 3000, 26), lufs=-19)

# ================= 食われるときの叫び声 =================
def voice(f0, dur, vowels, breath=0.15, rough=0.3, strain=2.5, jit=0.02):
    """フォルマント合成の声。f0 = 時間→高さ の関数。vowels = [(時刻0..1, F1, F2, F3)]"""
    n = int(dur * SR); tt = np.arange(n) / SR; u = tt / dur
    f = f0(u) * (1 + jit * lp(noise(n), 30) * 3) * (1 + 0.015 * np.sin(2 * np.pi * 6.5 * tt))
    ph = 2 * np.pi * np.cumsum(f) / SR
    src = sum(np.sin(k * ph) / k ** 1.0 for k in range(1, 40) if k * 300 < 9000)
    src *= 1 + rough * np.sin(ph / 2)                                  # 声のガラつき(半分の高さの揺れ)
    src += breath * bp(noise(n), 500, 6000) * 4
    # 母音のフォルマントを時間で変える: 区間ごとに作ってクロスフェード
    ts = [v[0] for v in vowels]
    out = np.zeros(n)
    for i, (tv, F1, F2, F3) in enumerate(vowels):
        w = np.interp(u, ts, [1.0 if j == i else 0.0 for j in range(len(vowels))])
        y = reson(src, F1, 110) * 1.0 + reson(src, F2, 140) * 0.6 + reson(src, F3, 200) * 0.35 + reson(src, 3500, 300) * 0.15
        out += y * w
    out = np.tanh(out / (np.abs(out).max() + 1e-9) * strain)            # 声をつぶす(必死さ)
    return hp(out, 120)
A_ = (850, 1250, 2600); O_ = (600, 1000, 2500); U_ = (380, 1100, 2400); E_ = (600, 1800, 2600)
def scream_set():
    # 捕まった瞬間「うわっ」
    d = 0.75; e = np.minimum(1, t_(d) / 0.03) * np.minimum(1, (d - t_(d)) / 0.25) ** 1.5
    x = voice(lambda u: 230 + 170 * np.minimum(1, u * 4) - 60 * np.maximum(0, u - 0.5),
              d, [(0, *U_), (0.25, *A_), (1, *A_)], breath=0.2, rough=0.25, strain=3)
    save("se_scream_catch", st(x * e), lufs=-15)
    # 1回目にかまれたとき: 長い悲鳴
    d = 2.4; tt = t_(d); e = np.minimum(1, tt / 0.06) * np.minimum(1, (d - tt) / 0.7) ** 1.3
    crack = lambda u: np.where((u > 0.42) & (u < 0.47), 1.35, 1.0)    # 声が裏返る
    x = voice(lambda u: (300 + 260 * np.minimum(1, u * 5) - 120 * np.maximum(0, u - 0.6)) * crack(u),
              d, [(0, *A_), (0.6, *A_), (1, *O_)], breath=0.25, rough=0.4, strain=3.5, jit=0.03)
    save("se_scream", st(x * e), lufs=-14)
    # 2・3回目: 弱っていく声
    d = 1.5; tt = t_(d); e = np.minimum(1, tt / 0.05) * np.exp(-tt * 1.2)
    x = voice(lambda u: 260 - 90 * u, d, [(0, *A_), (1, *U_)], breath=0.5, rough=0.5, strain=2.0, jit=0.04)
    save("se_scream_weak", st(x * e), lufs=-17)
    # かみつき: 骨のくだける音 + ぬめり
    d = 1.0; n = int(d * SR); x = np.zeros(n)
    for k in range(9):
        m = int(rng.uniform(0.004, 0.012) * SR); cr = hp(noise(m), 1500) * np.exp(-np.arange(m) / m * 4)
        add(x, cr * rng.uniform(0.4, 1.0), 0.02 + rng.uniform(0, 0.35))
    sq = lp(noise(n), 700) * (0.5 + 0.5 * np.sin(2 * np.pi * 9 * t_(d))) * env_ad(n, 0.03, 3.5)
    th = np.sin(2 * np.pi * 70 * t_(d) * (1 + np.exp(-t_(d) * 20))) * env_ad(n, 0.002, 12)
    save("se_devour", room(st(x * 0.8 + sq * 0.9 + th * 0.8), 0.3, 0.08, 3000, 30), lufs=-15)

# ================= 回想 BGM =================
def koto(freq, dur=3.0, amp=1.0, bend=0.0):   # 琴のような撥弦(カープラス・ストロング)
    n = int(dur * SR); N = int(SR / freq)
    buf = rng.uniform(-1, 1, N); out = np.zeros(n)
    buf = lp(buf, 6000)
    i = 0
    for k in range(n):
        out[k] = buf[i]; j = (i + 1) % N
        buf[i] = 0.996 * 0.5 * (buf[i] + buf[j]); i = j
    if bend:                                                    # 押し手(音を少し上げる)
        tt = np.arange(n) / SR; r = 1 + bend * np.clip((tt - 0.25) / 0.3, 0, 1)
        idx = np.cumsum(r); idx = idx[idx < n - 1]; out = np.interp(idx, np.arange(n), out)
    out = out * (1 - np.exp(-np.arange(len(out)) / SR * 2000))
    return lp(out, 5000) * amp
N_ = {'A2': 110.0, 'D3': 146.83, 'E3': 164.81, 'F3': 174.61, 'A3': 220.0, 'Bb3': 233.08,
      'D4': 293.66, 'E4': 329.63, 'F4': 349.23, 'A4': 440.0, 'Bb4': 466.16, 'D5': 587.33, 'E5': 659.25, 'F5': 698.46}
LUL = [('A4', 0, 1), ('D5', 1, 1), ('E5', 2, 1), ('F5', 3, 1.5), ('E5', 4.5, .5), ('D5', 5, 1),
       ('E5', 6, 1), ('Bb4', 7, 1), ('A4', 8, 3),
       ('D5', 12, 1), ('F5', 13, 1), ('E5', 14, 1), ('D5', 15, 1.5), ('Bb4', 16.5, .5), ('A4', 17, 1),
       ('Bb4', 18, 1), ('E4', 19, 1), ('A4', 20, 4)]
def flashback_bgm():
    L = 96.0; T = L + 10; n = int(T * SR); tt = t_(T); bed = np.zeros((n, 2)); ev = np.zeros((n, 2))
    # 笙のような淡い和音(A D E のかさなり)
    for f, a, p in [(220.0, 0.025, -0.3), (293.66, 0.02, 0.3), (329.63, 0.018, 0), (440.0, 0.012, 0.2), (110.0, 0.05, 0)]:
        f = round(f * T) / T; sw = 0.6 + 0.4 * np.sin(2 * np.pi * tt / 24.0 + p * 3)
        bed += st(np.sin(2 * np.pi * f * tt) * sw * a + 0.3 * a * np.sin(4 * np.pi * f * tt) * sw, p)
    bed += np.stack([lp(noise(n), 400) for _ in range(2)], 1) * 0.015       # 風
    beat = 1.25
    for rep, (at, oct_, amp, pan) in enumerate([(2.0, 1.0, 0.22, 0.1), (34.0, 0.5, 0.25, -0.1), (66.0, 1.0, 0.18, 0.15)]):
        for k, (nm, b, d) in enumerate(LUL):
            f = N_[nm] * oct_
            bend = 0.06 if (rep == 1 and k in (3, 12)) else 0.0
            add(ev, st(koto(f, 3.5, amp * (0.85 + 0.15 * rng.random()), bend), pan + 0.15 * np.sin(k)), at + b * beat)
        # 低い音で区切り
        for k2 in range(4): add(ev, st(koto(N_['A2'] if k2 % 2 == 0 else N_['D3'], 4.0, 0.18), -0.2), at + k2 * 7.5)
    y = loop_xf(bed, int(L * SR), 4.0) + wrap(room(ev, 1.8, 0.28, 3500, 40), int(L * SR))
    save("bgm_flashback", y, lufs=-20)
    # 回想に入る音: 琴の音を逆再生した吸い込み → 一音
    d = 4.0; n = int(d * SR); x = np.zeros((n, 2))
    k1 = room(st(koto(N_['A4'], 2.5, 1.0)), 1.8, 0.5, 4000, 41)[: int(1.8 * SR)][::-1]
    add(x, k1 * np.linspace(0, 1, len(k1))[:, None] ** 2, 0)
    add(x, room(st(koto(N_['D4'], 3.0, 1.0)) + st(koto(N_['A3'], 3.0, 0.6), 0.2), 1.5, 0.3, 4000, 42), 1.8)
    save("se_flashback", fade_out(x, 0.5), lufs=-18)

# ================= ボス登場 =================
def growl(dur, f_lo=55, f_hi=85, form=(500, 900, 2200)):
    n = int(dur * SR); tt = np.arange(n) / SR; u = tt / dur
    f = (f_lo + (f_hi - f_lo) * np.sin(np.pi * np.minimum(1, u * 1.3)) ** 0.5) * (1 + 0.08 * lp(noise(n), 20) * 3)
    ph = 2 * np.pi * np.cumsum(f) / SR
    src = sum(np.sin(k * ph) / k ** 0.8 for k in range(1, 80) if k * f_hi < 8000)
    src *= 1 + 0.8 * np.sin(ph / 2) * (0.5 + 0.5 * lp(noise(n), 15) * 4)      # ゴロゴロ
    src += bp(noise(n), 200, 3000) * 3
    y = reson(src, form[0], 150) + reson(src, form[1], 200) * 0.6 + reson(src, form[2], 300) * 0.3
    y = np.tanh(y / (np.abs(y).max() + 1e-9) * 4)
    return y
def boss_set():
    tn = load("se_enemy_notice")                                              # 頭蓋骨クモの威嚇音を素材に
    # 巣がうごめく
    d = 4.5; n = int(d * SR); tt = t_(d)
    r = np.stack([lp(noise(n), 110, 4) for _ in range(2)], 1) * 6 * (np.sin(np.pi * tt / d) ** 0.7)[:, None]
    ev = np.zeros((n, 2))
    for k in range(6):
        cd = rng.uniform(0.4, 0.9); ct = t_(cd); f = rng.uniform(70, 140) * (1 + 0.2 * np.sin(2 * np.pi * 0.9 * ct))
        c = bp(signal.sawtooth(2 * np.pi * np.cumsum(f) / SR) * (rng.random(len(ct)) < 0.5), 400, 2200) * np.sin(np.pi * ct / cd) ** 2
        add(ev, st(c * 0.25, rng.uniform(-0.9, 0.9)), rng.uniform(0.2, 3.5))
    for k in range(25):
        m = int(0.006 * SR); add(ev, st(hp(noise(m), 2000) * np.hanning(m) * rng.uniform(0.05, 0.2), rng.uniform(-1, 1)), rng.uniform(0.5, 4.2))
    evr = room(ev, 0.5, 0.15, 3000, 50); evr[: len(r)] += r
    save("se_nest_rumble", evr, lufs=-17)
    # 登場の一撃: 重低音が落ちる + 半音でぶつかる金管 + ざわめき
    d = 4.0; n = int(d * SR); tt = t_(d); x = np.zeros((n, 2))
    sub = np.sin(2 * np.pi * np.cumsum(30 + 60 * np.exp(-tt * 2.5)) / SR) * env_ad(n, 0.005, 0.9)
    x += st(sub * 0.9)
    for f, p in [(73.42, -0.3), (77.78, 0.3), (110.0, 0), (155.6, -0.1)]:
        ph = 2 * np.pi * f * tt; s = sum(np.sin(k * ph) / k for k in range(1, 30))
        k_ = np.exp(-tt * 1.5); s = (lp(s, 3000) * k_ + lp(s, 600) * (1 - k_)) * env_ad(n, 0.01, 0.8)   # 明るい → こもる
        x += st(np.tanh(s * 1.5) * 0.18, p)
    sk = load("se_spider_walk"); sk = resample(sk[: int(2.0 * SR)], 1.4)          # 無数の脚のざわめき(速く)
    add(x, sk * np.linspace(0, 1, len(sk))[:, None] * 0.25, 1.2)
    save("se_boss_appear", room(x, 0.8, 0.15, 3000, 51), lufs=-14)
    # 咆哮
    d = 3.2; n = int(d * SR); tt = t_(d); e = np.minimum(1, tt / 0.12) * np.minimum(1, (d - tt) / 1.0) ** 1.4
    g = growl(d) * e
    low = resample(tn, 0.55)[:n]; low = np.pad(low, ((0, max(0, n - len(low))), (0, 0)))
    low = low / (np.abs(low).max() + 1e-9)
    hiss = bp(noise(n), 2500, 9000) * e * 0.15
    x = st(g * 0.8) + low * 0.6 + st(hiss)
    x += st(np.sin(2 * np.pi * 38 * tt) * e * 0.5)
    save("se_boss_roar", room(x, 0.7, 0.15, 3000, 52), lufs=-13)
    # 着地: 重い衝撃 + 破片
    d = 2.2; n = int(d * SR); tt = t_(d); x = np.zeros((n, 2))
    th = np.sin(2 * np.pi * np.cumsum(32 + 50 * np.exp(-tt * 12)) / SR) * env_ad(n, 0.002, 3.5)
    x += st(th + lp(noise(n), 300) * env_ad(n, 0.002, 9) * 1.5)
    for k in range(40):
        m = int(rng.uniform(0.003, 0.01) * SR); add(x, st(bp(noise(m), 1500, 7000) * np.hanning(m) * rng.uniform(0.05, 0.3) * np.exp(-k / 25), rng.uniform(-1, 1)), 0.08 + rng.uniform(0, 1.4))
    save("se_boss_land", room(x, 0.6, 0.12, 3000, 53), lufs=-13)

if __name__ == "__main__":
    which = sys.argv[3:] or ["existing", "light", "tunnel", "amb", "sewer", "scream", "flashback", "boss"]
    if "existing" in which: process_existing()
    if "light" in which: flashlight()
    if "tunnel" in which: tunnel_bgm()
    if "amb" in which: amb_tunnel(); amb_facility()
    if "sewer" in which: amb_sewer(); sewer_oneshots()
    if "scream" in which: scream_set()
    if "flashback" in which: flashback_bgm()
    if "boss" in which: boss_set()
