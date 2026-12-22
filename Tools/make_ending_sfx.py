"""エンディング(地上)の音を合成する
使い方: python3 make_ending_sfx.py <出力フォルダ(Assets/Audio)>
  se_amb_surface   地上の環境音(風・木の葉・鳥。40秒ループ)
  se_tunnel_collapse トンネルの入口が崩れる
  se_car_door      車のドア
  se_car_drive     エンジンがかかって走り去る
  se_ghost         しずの面影(かすかな光の音)
  -- 冒頭(夕暮れにタクシーで来る) --
  se_amb_dusk      夕暮れの環境音(風・虫の声・遠くのカラス。40秒ループ)
  se_taxi_arrive   タクシーが近づいて止まり、アイドリング(約21秒)
  se_taxi_leave    タクシーが走り去る
"""
import sys, numpy as np
from scipy import signal
from scipy.io import wavfile
import pyloudnorm as pyln

SR = 44100
OUT = sys.argv[1]
rng = np.random.default_rng(23)
METER = pyln.Meter(SR)

def t_(sec): return np.arange(int(sec * SR)) / SR
def st(m, pan=0.0):
    a = (pan + 1) * np.pi / 4
    return np.stack([m * np.cos(a), m * np.sin(a)], 1)
def sos(kind, f, o=2): return signal.butter(o, f, kind, fs=SR, output='sos')
def lp(x, f, o=2): return signal.sosfilt(sos('low', f, o), x, axis=0)
def hp(x, f, o=2): return signal.sosfilt(sos('high', f, o), x, axis=0)
def bp(x, a, b, o=2): return signal.sosfilt(sos('band', [a, b], o), x, axis=0)
def noise(n): return rng.standard_normal(n)
def add(buf, x, at):
    i = int(at * SR); n = min(len(x), len(buf) - i)
    if n > 0: buf[i:i + n] += x[:n]
def env_ad(n, a, d):
    tt = np.arange(n) / SR
    return (1 - np.exp(-tt / max(a, 1e-4))) * np.exp(-tt * d)
def room(x, sec=0.5, wet=0.12, damp=4000, seed=1):
    r = np.random.default_rng(seed); n = int(sec * SR); tt = np.arange(n) / SR
    e = np.exp(-6.9 * tt / sec)
    ir = np.stack([lp(r.standard_normal(n), damp) * e, lp(r.standard_normal(n), damp) * e], 1)
    ir[: int(0.01 * SR)] = 0; ir /= np.sqrt((ir ** 2).sum(0, keepdims=True))
    if x.ndim == 1: x = st(x)
    y = np.stack([signal.fftconvolve(x[:, c], ir[:, c]) for c in range(2)], 1)
    out = np.zeros_like(y); out[: len(x)] = x * (1 - wet) ** 0.5
    return out + y * wet ** 0.5
def save(name, x, lufs=None, peak_db=-3.0):
    if x.ndim == 1: x = st(x)
    if lufs is not None and len(x) > SR * 0.5:
        x = x * 10 ** ((lufs - METER.integrated_loudness(x)) / 20)
    else:
        x = x / (np.abs(x).max() + 1e-12) * 10 ** (peak_db / 20)
    pk = np.abs(x).max()
    if pk > 0.95: x *= 0.95 / pk
    wavfile.write(f"{OUT}/{name}.wav", SR, (np.clip(x, -1, 1) * 32767).astype(np.int16))
    print(f"{name:20s} {len(x) / SR:6.2f}s  peak {20 * np.log10(np.abs(x).max()):5.1f} dB")

# ---------------- 鳥 ----------------
def chirp(f0, f1, dur, amp=1.0, vib=0.0):
    tt = t_(dur); f = f0 + (f1 - f0) * (tt / dur) + vib * np.sin(2 * np.pi * 40 * tt)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.sin(np.pi * tt / dur) ** 1.5 * amp
def sparrow():                                   # チュンチュン
    x = np.zeros(int(0.7 * SR))
    for k in range(rng.integers(2, 4)):
        add(x, chirp(rng.uniform(4200, 5200), rng.uniform(3200, 3800), 0.07) + 0.3 * chirp(8400, 6800, 0.07), k * 0.16 + rng.uniform(0, 0.03))
    return x
def uguisu():                                    # ホーーホケキョ
    x = np.zeros(int(2.4 * SR))
    tt = t_(1.0); f = 1250 + 30 * np.sin(2 * np.pi * 5 * tt)
    ho = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.minimum(1, tt / 0.15) * np.minimum(1, (1.0 - tt) / 0.1)
    ho = ho * (0.6 + 0.4 * np.minimum(1, tt / 0.6))
    add(x, ho * 0.8, 0.0)
    add(x, chirp(1900, 2300, 0.13) * 0.7, 1.25)                     # ホ
    add(x, chirp(3000, 2200, 0.09) * 0.8, 1.45)                     # ケ
    add(x, chirp(2600, 3600, 0.35, 1.0, 120) * 0.9, 1.6)            # キョ
    return x
def crow():                                      # 遠くのカラス
    x = np.zeros(int(1.6 * SR))
    for k in range(2):
        d = 0.38; tt = t_(d); f = 620 - 120 * tt / d
        ph = 2 * np.pi * np.cumsum(f) / SR
        s = signal.sawtooth(ph) + 0.5 * signal.sawtooth(ph * 2.01)
        s = bp(s, 700, 2600) * np.sin(np.pi * tt / d) ** 0.7
        s += bp(noise(len(tt)), 900, 3000) * 0.25 * np.sin(np.pi * tt / d)
        add(x, s, k * 0.55)
    return lp(x, 3000)

def amb_surface():
    L = 40.0; T = L + 4; n = int(T * SR); tt = t_(T)
    gust = 0.55 + 0.45 * np.sin(2 * np.pi * tt / 13.0) * np.sin(2 * np.pi * tt / 5.3 + 1.0)
    wind = np.stack([lp(hp(noise(n), 60), 700) for _ in range(2)], 1) * (0.25 + 0.35 * gust)[:, None]
    leaves = np.stack([bp(noise(n), 2200, 7000) for _ in range(2)], 1) * (0.03 + 0.12 * np.clip(gust - 0.4, 0, 1))[:, None]
    bed = wind + leaves
    k = int(4 * SR); y = bed[: int(L * SR)].copy(); tail = bed[int(L * SR): int(L * SR) + k]
    f = np.linspace(0, 1, k)[:, None]; y[:k] = y[:k] * np.sin(f * np.pi / 2) + tail * np.cos(f * np.pi / 2)
    ev = np.zeros((int(L * SR) + 3 * SR, 2))
    for at in np.arange(1.0, L, 2.3) + rng.uniform(-0.8, 0.8, len(np.arange(1.0, L, 2.3))):
        add(ev, st(sparrow() * rng.uniform(0.04, 0.12), rng.uniform(-0.9, 0.9)), at)
    add(ev, st(uguisu() * 0.10, -0.6), 6.0); add(ev, st(uguisu() * 0.07, 0.7), 27.0)
    add(ev, st(crow() * 0.05, 0.85), 17.5)
    ev = room(ev, 0.9, 0.2, 5000, 3)
    e = ev[: int(L * SR)].copy(); r = ev[int(L * SR):]; e[: len(r)] += r
    save("se_amb_surface", y + e, lufs=-27)

# ---------------- 崩落 ----------------
def collapse():
    d = 5.0; n = int(d * SR); tt = t_(d); x = np.zeros((n, 2))
    env = np.minimum(1, tt / 0.25) * np.exp(-np.maximum(0, tt - 1.6) * 1.1)
    rum = np.stack([lp(noise(n), 110, 4) for _ in range(2)], 1) * 7.0 * env[:, None]
    x += rum
    for k in range(26):                                              # 岩がぶつかる
        at = 0.05 + rng.uniform(0, 2.6) ** 1.3 / 1.6
        m = int(0.35 * SR); tk = t_(0.35)
        thud = np.sin(2 * np.pi * rng.uniform(45, 90) * tk) * env_ad(m, 0.002, 18) * rng.uniform(0.4, 1.0)
        crack = bp(noise(m), 600, 4000) * env_ad(m, 0.0005, 40) * rng.uniform(0.1, 0.5)
        add(x, st(thud + crack, rng.uniform(-0.5, 0.5)), at)
    for k in range(60):                                              # 小石がころがる
        at = 1.4 + rng.uniform(0, 3.0); m = int(0.02 * SR)
        add(x, st(bp(noise(m), 1500, 6000) * np.hanning(m) * rng.uniform(0.02, 0.1) * np.exp(-(at - 1.4) * 0.6), rng.uniform(-0.8, 0.8)), at)
    save("se_tunnel_collapse", room(x, 1.2, 0.18, 2500, 5), lufs=-13)

# ---------------- 車 ----------------
def car_door():
    d = 0.6; n = int(d * SR); x = np.zeros(n)
    add(x, np.sin(2 * np.pi * 95 * t_(0.3)) * env_ad(int(0.3 * SR), 0.002, 22), 0.015)        # ドン
    add(x, lp(noise(int(0.3 * SR)), 900) * env_ad(int(0.3 * SR), 0.001, 30) * 0.8, 0.01)
    add(x, bp(noise(int(0.02 * SR)), 2500, 8000) * np.hanning(int(0.02 * SR)) * 0.6, 0.0)       # ガチャ
    add(x, bp(noise(int(0.015 * SR)), 2000, 6000) * np.hanning(int(0.015 * SR)) * 0.4, 0.05)
    save("se_car_door", room(x, 0.35, 0.1, 4000, 7), peak_db=-4)

def car_drive():
    d = 22.0; n = int(d * SR); tt = t_(d)
    # 回転数(rpm): セル 0-0.9 / アイドル 800 / 1.2-4.5 加速 / シフト / 7 秒以降は巡航
    rpm = np.where(tt < 0.9, 0, 800.0)
    acc = (tt >= 1.2)
    rpm = np.where(acc & (tt < 4.5), 800 + 2000 * np.clip((tt - 1.2) / 3.3, 0, 1) ** 0.8, rpm)
    rpm = np.where(acc & (tt >= 4.5) & (tt < 7.0), 1700 + 900 * np.clip((tt - 4.5) / 2.5, 0, 1), rpm)
    rpm = np.where(tt >= 7.0, 2400 - 300 * np.clip((tt - 7) / 4, 0, 1), rpm)
    rpm = lp(rpm, 3)
    fire = rpm / 60.0 * 2                                            # 4気筒: 1回転で2回の爆発
    ph = 2 * np.pi * np.cumsum(fire) / SR
    eng = sum(np.sin(k * ph + k) / k ** 0.9 for k in range(1, 14))
    eng = lp(eng * (1 + 0.3 * np.sin(ph * 0.5)), 1400) + 0.3 * bp(noise(n), 100, 600) * (rpm / 2500)
    load = 0.5 + 0.5 * np.clip((tt - 1.2) / 1.0, 0, 1) * (tt < 7.5) + 0.25 * (tt >= 7.5)
    eng = eng * load * (tt >= 0.9)
    crank = (tt < 0.95) * bp(noise(n), 200, 2500) * (0.5 + 0.5 * np.sin(2 * np.pi * 13 * tt)) * 0.6
    crank += (tt < 0.95) * np.sin(2 * np.pi * 180 * tt) * 0.15
    speed = np.clip((tt - 1.2) * 1.2, 0, 7)
    tyre = bp(noise(n), 250, 1800) * (speed / 7) * 0.5
    x = eng + crank + tyre
    # 遠ざかる: 7 秒あたりから小さく・こもる
    far = np.clip((tt - 6.0) / 14.0, 0, 1)
    gain = 1 / (1 + 8 * far ** 1.5)
    xd = lp(x, 900)
    x = (x * (1 - far) + xd * far) * gain * np.minimum(1, (d - tt) / 2.0)
    pan = -0.2 + 0.5 * far
    save("se_car_drive", st(x, 0) * 0.6 + st(x, pan) * 0.4, lufs=-18)

# ---------------- しずの面影 ----------------
def ghost():
    d = 6.0; n = int(d * SR); tt = t_(d); x = np.zeros((n, 2))
    sh = np.zeros(n)
    for f in (1760.0, 1764.5, 2637.0, 2643.0, 3520.0):                # かすかなきらめき
        sh += np.sin(2 * np.pi * f * tt + rng.uniform(0, 6)) * (1 + 0.5 * np.sin(2 * np.pi * rng.uniform(3, 7) * tt))
    sh *= np.sin(np.pi * np.clip(tt / d, 0, 1)) ** 2 * 0.05
    x += st(sh, 0)
    # オルゴールの1音(子守唄の最初の音 A)
    for at, f, a in [(1.0, 880.0, 0.5), (2.4, 1174.7, 0.35)]:
        tk = t_(4.0); tone = sum(aa * np.sin(2 * np.pi * f * r * tk) * np.exp(-dd * tk) for r, aa, dd in [(1, 1, 1.4), (2.76, 0.3, 4), (5.4, 0.12, 7)])
        add(x, st(tone * (1 - np.exp(-tk * 900)) * a, 0.1), at)
    # 風がふっと吹く
    w = bp(noise(n), 300, 2500) * np.sin(np.pi * np.clip((tt - 0.5) / 3.5, 0, 1)) ** 2 * 0.25
    x += st(w, -0.3)
    save("se_ghost", room(x, 2.0, 0.35, 5000, 9), lufs=-22)

# ---------------- 冒頭 ----------------
def engine(tt, rpm, load):
    fire = rpm / 60.0 * 2
    ph = 2 * np.pi * np.cumsum(fire) / SR
    e = sum(np.sin(k * ph + k) / k ** 0.9 for k in range(1, 14))
    return (lp(e * (1 + 0.3 * np.sin(ph * 0.5)), 1400) + 0.3 * bp(noise(len(tt)), 100, 600) * (rpm / 2500)) * load

def cricket():                                   # コオロギ: リリリ…
    d = 0.5; x = np.zeros(int(d * SR)); f = rng.uniform(4200, 4800)
    for k in range(rng.integers(3, 7)):
        tk = t_(0.03); add(x, np.sin(2 * np.pi * f * tk) * np.sin(np.pi * tk / 0.03) ** 2, k * 0.045)
    return x

def amb_dusk():
    L = 40.0; T = L + 4; n = int(T * SR); tt = t_(T)
    gust = 0.6 + 0.4 * np.sin(2 * np.pi * tt / 11.0) * np.sin(2 * np.pi * tt / 4.7 + 0.4)
    wind = np.stack([lp(hp(noise(n), 50), 500) for _ in range(2)], 1) * (0.25 + 0.3 * gust)[:, None]
    bed = wind
    k = int(4 * SR); y = bed[: int(L * SR)].copy(); tail = bed[int(L * SR): int(L * SR) + k]
    f = np.linspace(0, 1, k)[:, None]; y[:k] = y[:k] * np.sin(f * np.pi / 2) + tail * np.cos(f * np.pi / 2)
    ev = np.zeros((int(L * SR) + 3 * SR, 2))
    for c in range(6):                                              # 草むらのあちこちで虫が鳴く
        pan = rng.uniform(-0.9, 0.9); vol = rng.uniform(0.02, 0.06); at = rng.uniform(0, 1.0)
        while at < L:
            add(ev, st(cricket() * vol, pan), at); at += rng.uniform(0.6, 1.4)
    add(ev, st(crow() * 0.045, -0.8), 9.0); add(ev, st(crow() * 0.03, 0.6), 29.0)
    ev = room(ev, 0.9, 0.2, 5000, 13)
    e = ev[: int(L * SR)].copy(); r = ev[int(L * SR):]; e[: len(r)] += r
    save("se_amb_dusk", y + e, lufs=-28)

def taxi_arrive():
    d = 21.6; n = int(d * SR); tt = t_(d)
    v = np.where(tt < 8.0, 1.75 * (8.0 - tt), 0.0)                  # EndingScene.h TaxiZ と同じ減速
    z = np.where(tt < 8.0, 5.0 - 0.5 * 1.75 * (8.0 - tt) ** 2, 5.0)
    dist = np.sqrt(6.3 ** 2 + (12.0 - z) ** 2)                      # カメラ(3, 12)からの距離
    rpm = lp(np.where(tt < 8.0, 800 + 70 * v, 760.0), 2)
    x = engine(tt, rpm, 0.55 + 0.03 * v) + bp(noise(n), 250, 1800) * (v / 14.0) * 0.6
    sq = bp(noise(n), 2500, 4000) * np.clip((tt - 6.8) / 0.6, 0, 1) * np.clip((8.05 - tt) / 0.3, 0, 1) * 0.12   # ブレーキの鳴き
    x = x + sq
    gain = 9.0 / dist
    far = np.clip((dist - 9) / 50, 0, 1)
    x = (x * (1 - far) + lp(x, 900) * far) * gain * np.minimum(1, (d - tt) / 0.3) * np.minimum(1, tt / 0.5)
    save("se_taxi_arrive", st(x, 0.3) * 0.6 + st(x, 0) * 0.4, lufs=-20)

def taxi_leave():
    d = 11.0; n = int(d * SR); tt = t_(d)
    rpm = lp(760 + 1700 * np.clip(tt / 3.0, 0, 1) ** 0.8 - 500 * np.clip((tt - 3.0) / 1.0, 0, 1) + 300 * np.clip((tt - 4.0) / 3.0, 0, 1), 3)
    x = engine(tt, rpm, 0.6 + 0.3 * np.clip(tt / 1.0, 0, 1) * (tt < 5)) + bp(noise(n), 250, 1800) * np.clip(tt * 1.6 / 11, 0, 1) * 0.5
    far = np.clip(tt / 9.0, 0, 1)
    x = (x * (1 - far) + lp(x, 800) * far) / (1 + 10 * far ** 1.6) * np.minimum(1, (d - tt) / 1.5) * np.minimum(1, tt / 0.15)
    save("se_taxi_leave", st(x, 0.2), lufs=-20)

amb_surface(); collapse(); car_door(); car_drive(); ghost()
amb_dusk(); taxi_arrive(); taxi_leave()
