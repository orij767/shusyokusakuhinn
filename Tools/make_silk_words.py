"""回想: 壁に「糸で書かれた文字」の絵を作る(白い糸が何本もよれて文字になり、下へ糸が垂れる)
使い方: python3 make_silk_words.py <出力フォルダ(Assets/Texture/flashback)>
  fb_words_jp0.png「かぞくに あいたい」 fb_words_jp1.png「わたしの からだを かえして」 / 英語 fb_words_en0/1.png
"""
import sys, math, numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from skimage.morphology import skeletonize

OUT = sys.argv[1]
FONT_JP = "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"
rng = np.random.default_rng(3)

def smooth_noise(h, w, cell, seed):
    r = np.random.default_rng(seed)
    g = r.standard_normal((h // cell + 3, w // cell + 3))
    img = Image.fromarray(((g - g.min()) / (g.max() - g.min()) * 255).astype(np.uint8)).resize((w + 3 * cell, h + 3 * cell), Image.BICUBIC)
    a = np.asarray(img, float)[:h, :w] / 255.0
    return (a - 0.5) * 2

def silk(text, path, size=150):
    S = 2                                                    # 2倍で描いて縮める(なめらかな細い糸)
    font = ImageFont.truetype(FONT_JP, size * S, index=0)
    tw = int(font.getlength(text)) + 120 * S; th = int(size * S * 1.9)
    mask = Image.new("L", (tw, th), 0); ImageDraw.Draw(mask).text((60 * S, int(size * S * 0.25)), text, font=font, fill=255)
    m = np.asarray(mask) > 128
    sk = skeletonize(m)
    ys, xs = np.nonzero(sk)
    out = np.zeros((th, tw), float)
    # 文字の線にそって、少しずつずれた糸を何本も通す
    for k in range(6):
        nx = smooth_noise(th, tw, 22 * S, 10 + k) * (2.2 + 1.2 * k) * S
        ny = smooth_noise(th, tw, 22 * S, 30 + k) * (2.2 + 1.2 * k) * S
        img = Image.new("L", (tw, th), 0); d = ImageDraw.Draw(img)
        bright = int(255 * (1.0 if k < 2 else 0.75 - 0.08 * k))
        pts = set(zip(xs.tolist(), ys.tolist()))
        for x, y in zip(xs, ys):
            for dx, dy in ((1, 0), (0, 1), (1, 1), (1, -1)):
                if (x + dx, y + dy) in pts:
                    x0 = x + nx[y, x]; y0 = y + ny[y, x]; x1 = x + dx + nx[y + dy, x + dx]; y1 = y + dy + ny[y + dy, x + dx]
                    d.line([(x0, y0), (x1, y1)], fill=bright, width=max(1, int(S * (1.2 if k < 2 else 0.8))))
        out = np.maximum(out, np.asarray(img, float) / 255.0)
    # 下へ垂れる糸(文字の下の端から)。先に小さなしずく
    img = Image.new("L", (tw, th), 0); d = ImageDraw.Draw(img)
    cols = {}
    for x, y in zip(xs, ys): cols[x] = max(cols.get(x, -1), y)
    keys = sorted(cols)
    for x in keys[:: max(1, len(keys) // 28)]:
        if rng.random() < 0.55:
            y0 = cols[x]; L = rng.uniform(0.15, 0.6) * size * S; sway = rng.uniform(-6, 6) * S
            pts = [(x + sway * (t / 10) ** 2, y0 + L * t / 10) for t in range(11)]
            d.line(pts, fill=int(255 * rng.uniform(0.45, 0.8)), width=max(1, int(0.8 * S)))
            ex, ey = pts[-1]; r = rng.uniform(1.2, 2.6) * S
            d.ellipse([ex - r, ey - r * 0.6, ex + r, ey + r * 1.4], fill=200)
    # 文字から文字へ渡る、たるんだ糸
    tops = []
    for x in keys[:: max(1, len(keys) // 10)]:
        yy = ys[xs == x]; tops.append((x, yy.min()))
    for (x0, y0), (x1, y1) in zip(tops[:-1], tops[1:]):
        if rng.random() < 0.6:
            sag = rng.uniform(8, 24) * S
            pts = [(x0 + (x1 - x0) * t / 16, y0 + (y1 - y0) * t / 16 + sag * math.sin(math.pi * t / 16)) for t in range(17)]
            d.line(pts, fill=int(255 * rng.uniform(0.3, 0.6)), width=max(1, int(0.7 * S)))
    out = np.maximum(out, np.asarray(img, float) / 255.0)
    a = Image.fromarray((np.clip(out, 0, 1) * 255).astype(np.uint8))
    glow = a.filter(ImageFilter.GaussianBlur(3 * S))
    alpha = np.clip(np.asarray(a, float) + np.asarray(glow, float) * 0.55, 0, 255)
    rgb = np.zeros((th, tw, 3)) + np.array([236, 240, 248.0])
    im = Image.fromarray(np.dstack([rgb, alpha]).astype(np.uint8), "RGBA")
    bb = im.getbbox(); im = im.crop((max(0, bb[0] - 10), max(0, bb[1] - 10), min(tw, bb[2] + 10), min(th, bb[3] + 10)))
    im = im.resize((im.width // S, im.height // S), Image.LANCZOS)
    im.save(f"{OUT}/{path}"); print(path, im.size)

silk("かぞくに あいたい", "fb_words_jp0.png")
silk("わたしの からだを かえして", "fb_words_jp1.png")
silk("I want my family", "fb_words_en0.png")
silk("give my body back", "fb_words_en1.png")
