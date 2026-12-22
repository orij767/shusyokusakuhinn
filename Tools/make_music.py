"""タイトルBGM / エンディングBGM / クリアSE を合成する(コンセプト: 見えない恐怖)
使い方: python3 make_music.py <Audio フォルダ> <出力フォルダ>
"""
import sys, numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 44100
AUD, OUT = sys.argv[1], sys.argv[2]
rng = np.random.default_rng(7)

def t_(sec): return np.arange(int(sec * SR)) / SR
def st(m, pan=0.0):                      # モノ → ステレオ(pan -1..1, 等パワー)
    a = (pan + 1) * np.pi / 4
    return np.stack([m * np.cos(a), m * np.sin(a)], 1)
def lp(x, f, o=2): return signal.sosfilt(signal.butter(o, f, 'low', fs=SR, output='sos'), x, axis=0)
def hp(x, f, o=2): return signal.sosfilt(signal.butter(o, f, 'high', fs=SR, output='sos'), x, axis=0)
def bp(x, a, b, o=2): return signal.sosfilt(signal.butter(o, [a, b], 'band', fs=SR, output='sos'), x, axis=0)
def add(buf, x, at):
    i = int(at * SR); n = min(len(x), len(buf) - i)
    if n > 0: buf[i:i + n] += x[:n]

def reverb(x, sec=4.0, damp=3000, wet=0.5, seed=1):
    r = np.random.default_rng(seed); n = int(sec * SR); tt = np.arange(n) / SR
    env = np.exp(-6.9 * tt / sec)
    ir = np.stack([lp(r.standard_normal(n), damp) * env, lp(r.standard_normal(n), damp) * env], 1)
    ir[: int(0.012 * SR)] = 0                              # 少し遅れて返ってくる(広い空間)
    ir /= np.sqrt((ir ** 2).sum(0, keepdims=True))
    y = np.stack([signal.fftconvolve(x[:, c], ir[:, c]) for c in range(2)], 1)
    out = np.zeros_like(y); out[: len(x)] = x * (1 - wet) ** 0.5
    return out + y * wet ** 0.5

def loopify(bed, ev, n, xf=3.0):         # 長さ n のループに。
    k = int(xf * SR); y = bed[:n].copy()        # 持続音: 終わりを頭へクロスフェード
    tail = bed[n:n + k]; m = len(tail)
    f = np.linspace(0, 1, m)[:, None]
    y[:m] = y[:m] * np.sin(f * np.pi / 2) + tail * np.cos(f * np.pi / 2)
    e = ev[:n].copy(); r = ev[n:2 * n]          # 出来事: はみ出た残響を頭へ足す(輪にする)
    e[:len(r)] += r
    return y + e

def loudnorm(x, lufs):                    # ここでは山をそろえるだけ。音量は後で ffmpeg の測定で合わせる
    return x / np.abs(x).max() * 0.5

def save(name, x):
    wavfile.write(f"{OUT}/{name}.wav", SR, (np.clip(x, -1, 1) * 32767).astype(np.int16))
    print(name, f"{len(x) / SR:.1f}s")

# ---------------- 部品 ----------------
def tine(freq, dur=3.5, vel=1.0, detune=0.0):     # オルゴールの歯(少し狂った音程)
    tt = t_(dur); f = freq * (1 + detune)
    parts = [(1, 1.0, 1.6), (2.76, 0.35, 4.0), (5.40, 0.16, 7.0), (8.93, 0.07, 11.0)]
    x = sum(a * np.sin(2 * np.pi * f * r * tt + rng.uniform(0, 6)) * np.exp(-d * tt) for r, a, d in parts)
    x *= 1 - np.exp(-tt * 900)                 # 打鍵のプチ音を消す
    x += 0.002 * rng.standard_normal(len(tt)) * np.exp(-tt * 60)   # 機械の小さなカチ
    return x * vel

def drip(pitch=1600):                       # 水滴
    tt = t_(0.25); f = pitch * (1 + 1.5 * np.exp(-tt * 40))
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-tt * 28) * (1 - np.exp(-tt * 1500)) * 0.5

def thump(f0=52, dur=0.7):                  # 低い鼓動
    tt = t_(dur); f = f0 * (1 + 0.8 * np.exp(-tt * 25))
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-tt * 7) * (1 - np.exp(-tt * 300))

def breath(dur=2.2, inhale=True):           # すぐそばの息づかい
    n = int(dur * SR); x = bp(rng.standard_normal(n), 700, 2600)
    tt = np.arange(n) / n
    env = np.sin(np.pi * tt) ** 2 * (tt if inhale else (1 - tt)) ** 0.3
    return x * env * 0.35

def creak(dur=1.6, f0=95):                  # 遠くの金属のきしみ
    tt = t_(dur); f = f0 * (1 + 0.15 * np.sin(2 * np.pi * 0.7 * tt)) * (1 + 0.1 * tt)
    ph = 2 * np.pi * np.cumsum(f) / SR
    x = signal.sawtooth(ph) * (0.5 + 0.5 * (rng.random(len(tt)) < 0.4 + 0.3 * np.sin(ph * 0.05)))
    return bp(x, 300, 1800) * np.sin(np.pi * tt / dur) ** 1.5 * 0.25

sr0, walk = wavfile.read(f"{AUD}/se_spider_walk.wav")
walk = walk.astype(np.float64).mean(1) / 32768
def skitter(dur=1.6, pan_from=-0.9, pan_to=0.4, far=True):   # 見えない所を這う音
    s = int(rng.uniform(0, len(walk) / SR - dur - 0.1) * SR)
    x = walk[s:s + int(dur * SR)].copy()
    tt = np.linspace(0, 1, len(x)); x *= np.sin(np.pi * tt) ** 0.8
    if far: x = lp(x, 2200)
    pans = pan_from + (pan_to - pan_from) * tt
    a = (pans + 1) * np.pi / 4
    return np.stack([x * np.cos(a), x * np.sin(a)], 1)

def drone(sec, base, ratios, amps, lfo_sec):     # ゆっくり揺れる持続音(ループ長で割り切れる周波数)
    tt = t_(sec); out = np.zeros((len(tt), 2))
    for i, (r, a) in enumerate(zip(ratios, amps)):
        f = round(base * r * sec) / sec
        wob = 0.5 + 0.5 * np.sin(2 * np.pi * tt / lfo_sec + i * 1.7)
        m = a * np.sin(2 * np.pi * f * tt) * (0.4 + 0.6 * wob)
        out += st(m, 0.6 * np.sin(i * 2.1))
    return out

# 主旋律(しずの子守唄): 都節音階 A B♭ D E F
N = {'A3': 220.0, 'D4': 293.66, 'E4': 329.63, 'F4': 349.23, 'A4': 440.0, 'Bb4': 466.16,
     'D5': 587.33, 'E5': 659.25, 'F5': 698.46, 'A5': 880.0}
LULLABY = [('A4', 0, 1), ('D5', 1, 1), ('E5', 2, 1), ('F5', 3, 1.5), ('E5', 4.5, .5), ('D5', 5, 1),
           ('E5', 6, 1), ('Bb4', 7, 1), ('A4', 8, 3),
           ('D5', 12, 1), ('F5', 13, 1), ('E5', 14, 1), ('D5', 15, 1.5), ('Bb4', 16.5, .5), ('A4', 17, 1),
           ('Bb4', 18, 1), ('E4', 19, 1), ('A4', 20, 4)]

def lullaby(buf, at, beat, vel=1.0, detune=0.0, drop_from=None, pan=0.15, oct_=1.0):
    for k, (n, b, d) in enumerate(LULLABY):
        if drop_from is not None and k >= drop_from: break      # 途中で止まる(誰かがゼンマイに触れた)
        tm = at + b * beat * (1 + (0.04 * k * detune * 10 if detune else 0))   # 狂うほど遅れる
        x = tine(N[n] * oct_, 4.0, vel * (0.85 + 0.15 * rng.random()), detune * (1 + k * 0.4))
        add(buf, st(x, pan + 0.1 * np.sin(k)), tm)

# ================= タイトル BGM (60 秒ループ) =================
def title():
    L = 60.0; T = L + 12; n = int(T * SR); buf = np.zeros((n, 2))
    # 地の底のうなり + 耳鳴りのような高音(短2度でぶつかる)
    buf += drone(T, 41.0, [1, 1.06, 1.5, 2.02], [0.30, 0.22, 0.10, 0.06], 20.0)
    hi = drone(T, 1760, [1, 1.0595], [0.010, 0.008], 15.0)
    buf += hi * (0.5 + 0.5 * np.sin(2 * np.pi * t_(T) / 30.0))[:, None]
    # トンネルの風(遠い)
    wind = np.stack([lp(hp(rng.standard_normal(n), 120), 520) for _ in range(2)], 1)
    buf += wind * (0.10 + 0.07 * np.sin(2 * np.pi * t_(T) / 12.0))[:, None]
    fx = np.zeros_like(buf)
    for tm, p in [(3.1, 1500), (9.7, 1350), (16.2, 1700), (27.5, 1420), (33.0, 1600), (44.4, 1300), (55.0, 1550)]:
        add(fx, st(drip(p) * 0.25, rng.uniform(-0.8, 0.8)), tm)
    add(fx, st(creak(1.8) * 0.6, -0.6), 11.0)
    add(fx, skitter(1.9, -0.95, -0.2) * 0.30, 19.0)          # 左の暗がりを何かが這う
    # 遠くでオルゴール(子守唄の出だしだけ、途中で止まる)
    lullaby(fx, 24.0, 0.62, vel=0.10, detune=0.004, drop_from=6, pan=0.35)
    add(fx, st(thump(48) * 0.45, 0), 36.0); add(fx, st(thump(46) * 0.35, 0), 36.42)   # 鼓動
    add(fx, st(creak(1.4, 80) * 0.4, 0.7), 41.0)
    add(fx, skitter(1.5, 0.9, 0.5) * 0.22, 47.5)             # 右後ろ
    ev = reverb(fx, 5.0, 2500, 0.55, 3)[:n]
    add(ev, st(breath(2.4) * 0.45, -0.85), 52.0)              # 耳元(左)の息。残響なし = すぐそこ
    y = loopify(buf, ev, int(L * SR), 4.0)
    return loudnorm(y, -21.0)

# ================= エンディング BGM (64 秒ループ) =================
def ending():
    L = 64.0; T = L + 12; n = int(T * SR); buf = np.zeros((n, 2))
    # 夜明けの持続音(D と A、暗すぎない)
    buf += drone(T, 73.42, [1, 1.5, 2, 3, 4.0], [0.16, 0.10, 0.07, 0.03, 0.015], 16.0)
    pad = drone(T, 293.66, [1, 1.189, 1.498], [0.02, 0.012, 0.016], 32.0)    # Dm の和音(遠く)
    buf += pad
    buf += np.stack([lp(rng.standard_normal(n), 300) for _ in range(2)], 1) * 0.04   # 地上の風
    mel = np.zeros_like(buf)
    lullaby(mel, 1.5, 1.05, vel=0.22, pan=0.0)                # 子守唄を全部
    lullaby(mel, 28.0, 1.05, vel=0.18, pan=-0.1, oct_=0.5)     # 1オクターブ下でもう一度
    # 3回目は狂い始めて、途中で止まる
    lullaby(mel, 47.5, 1.05, vel=0.12, detune=0.006, drop_from=9, pan=0.25)
    fx = np.zeros_like(buf)
    add(fx, skitter(1.4, -0.7, -0.9) * 0.13, 58.0)            # 終わったはずなのに……
    add(fx, st(thump(50) * 0.25, 0), 60.5); add(fx, st(thump(48) * 0.18, 0), 60.92)
    ev = reverb(mel, 6.0, 3500, 0.55, 5)[:n] + reverb(fx, 4.0, 2200, 0.6, 6)[:n]
    y = loopify(buf, ev, int(L * SR), 4.0)
    return loudnorm(y, -20.0)

# ================= エンディング開始の音 (地上へ出た) =================
def se_game_clear():
    T = 9.0; n = int(T * SR); buf = np.zeros((n, 2)); tt = t_(T)
    # 逆再生のようにふくらむ風 → ふっと抜ける
    sw = np.stack([rng.standard_normal(n) for _ in range(2)], 1)
    cut = 200 + 3800 * np.clip(tt / 2.6, 0, 1) ** 2
    sw = np.stack([lp(sw[:, c], 2500) for c in range(2)], 1)
    env = np.where(tt < 2.6, (tt / 2.6) ** 3, np.exp(-(tt - 2.6) * 6))
    buf += sw * env[:, None] * 0.35
    rise = np.sin(2 * np.pi * np.cumsum(110 + 110 * np.clip(tt / 2.6, 0, 1)) / SR) * env * 0.15
    buf += st(rise, 0)
    hit = np.zeros_like(buf)
    for f, a in [(73.42, 0.5), (146.8, 0.25), (220.0, 0.18), (293.7, 0.12), (440, 0.06)]:   # 低い鐘
        x = np.zeros(n); k = int(2.6 * SR); tk = tt[: n - k]
        x[k:] = a * np.sin(2 * np.pi * f * tk) * np.exp(-tk * (0.5 + f / 400)) * (1 - np.exp(-tk * 200))
        hit += st(x, 0)
    buf += reverb(hit, 5.0, 3000, 0.5, 9)[:n]
    return loudnorm(buf, -17.0)

# ================= 「ゲームクリア」の文字が出る音 =================
def se_clear_title():
    T = 8.0; n = int(T * SR); buf = np.zeros((n, 2)); tt = t_(T)
    x = np.zeros(n)
    for f, a, d in [(55, 0.55, 0.6), (110.3, 0.3, 0.9), (164.5, 0.16, 1.2), (277.5, 0.10, 1.8), (523, 0.05, 2.5)]:
        x += a * np.sin(2 * np.pi * f * tt) * np.exp(-tt * d)
    x *= 1 - np.exp(-tt * 300)
    buf += st(x, 0)
    fx = np.zeros_like(buf)
    add(fx, st(tine(N['A5'], 4.0, 0.12, 0.0), 0.2), 0.05)
    add(fx, skitter(0.9, -0.95, -0.95) * 0.10, 4.6)              # 遠く左で、かすかに
    buf = reverb(buf + fx, 5.5, 2600, 0.45, 11)[:n]
    buf *= np.minimum(1, (T - tt) / 1.0)[:, None]
    return loudnorm(buf, -18.0)

save("bgm_title", title())
save("bgm_ending", ending())
save("se_game_clear", se_game_clear())
save("se_clear_title", se_clear_title())
