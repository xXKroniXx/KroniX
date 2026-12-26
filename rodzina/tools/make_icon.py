"""Ikona gry: fedora na bordowym tle ze złotym wachlarzem. Zapisuje res/kronix.ico (Windows) i res/kronix.icns (Mac).
Użycie: python3 tools/make_icon.py [podgląd.png]   (wymaga Pillow)"""
import math, sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter

N = 2048
GOLD, GOLD_D, CREAM = (226, 184, 104), (150, 108, 48), (244, 226, 186)


def grad(top, bot, w=N, h=N):
    g = Image.new("RGB", (1, h))
    for y in range(h):
        t = y / (h - 1)
        g.putpixel((0, y), tuple(int(a + (b - a) * t) for a, b in zip(top, bot)))
    return g.resize((w, h))


def curve(pts, n=40):
    """Catmull-Rom przez punkty."""
    out = []
    for i in range(1, len(pts) - 2):
        a, b, c, d = pts[i - 1:i + 3]
        for k in range(n):
            t = k / n
            out.append(tuple(0.5 * (2 * b[j] + (c[j] - a[j]) * t + (2 * a[j] - 5 * b[j] + 4 * c[j] - d[j]) * t * t + (3 * b[j] - a[j] - 3 * c[j] + d[j]) * t ** 3) for j in (0, 1)))
    return [(x * N, y * N) for x, y in out]


def mask(draw_fn):
    m = Image.new("L", (N, N), 0)
    draw_fn(ImageDraw.Draw(m))
    return m


def paste(img, col, m):
    img.paste(col if isinstance(col, Image.Image) else Image.new("RGB", (N, N), col), (0, 0), m)


def icon():
    e, r = int(N * 0.098), int(N * 0.18)
    body = mask(lambda d: d.rounded_rectangle((e, e, N - e, N - e), r, fill=255))
    img = grad((126, 30, 38), (28, 8, 12))
    # wachlarz promieni zza kapelusza
    cx, cy = N * 0.5, N * 0.665
    rays = Image.new("L", (N, N), 0)
    d = ImageDraw.Draw(rays)
    for i in range(15):
        a = math.pi * (1 + (i + 0.5) / 15)
        w = math.pi / 15 * 0.27
        d.polygon([(cx, cy)] + [(cx + math.cos(a + s * w) * N, cy + math.sin(a + s * w) * N) for s in (-1, 1)], fill=118)
    fade = Image.radial_gradient("L").resize((int(N * 1.5), int(N * 1.5))).crop((0, 0, int(N * 1.5), int(N * 1.5)))
    full = Image.new("L", (N, N), 255)
    full.paste(fade, (int(cx - N * 0.75), int(cy - N * 0.75)))
    rays = ImageChops.multiply(rays, ImageChops.invert(full).point(lambda v: min(255, int(v * 1.5))))
    paste(img, GOLD, rays)
    # podwójna złota ramka
    for off, wd in ((0.030, 0.008), (0.046, 0.0035)):
        o, q = int(N * off), int(N * wd)
        paste(img, grad(CREAM, GOLD_D), mask(lambda d: d.rounded_rectangle((e + o, e + o, N - e - o, N - e - o), r - o, outline=255, width=q)))
    # kapelusz: rondo, główka z wgnieceniem, opaska
    brim = curve([(0.10, 0.60), (0.150, 0.628), (0.235, 0.592), (0.34, 0.600), (0.50, 0.618), (0.66, 0.600), (0.765, 0.592), (0.850, 0.628), (0.815, 0.688), (0.69, 0.735), (0.50, 0.752), (0.31, 0.735), (0.185, 0.688), (0.150, 0.628), (0.235, 0.592)])
    crown = curve([(0.29, 0.70), (0.298, 0.640), (0.312, 0.52), (0.335, 0.405), (0.385, 0.338), (0.445, 0.332), (0.50, 0.362), (0.555, 0.332), (0.615, 0.338), (0.665, 0.405), (0.688, 0.52), (0.702, 0.640), (0.60, 0.668), (0.50, 0.676), (0.40, 0.668), (0.298, 0.640), (0.312, 0.52)])
    band = curve([(0.29, 0.66), (0.2985, 0.640), (0.3065, 0.555), (0.40, 0.584), (0.50, 0.592), (0.60, 0.584), (0.6935, 0.555), (0.7015, 0.640), (0.60, 0.668), (0.50, 0.676), (0.40, 0.668), (0.2985, 0.640), (0.3065, 0.555)])
    mb, mc, mo = (mask(lambda d, p=p: d.polygon(p, fill=255)) for p in (brim, crown, band))
    hat = ImageChops.lighter(mb, mc)
    sh = Image.new("L", (N, N), 0)
    sh.paste(hat, (0, int(N * 0.03)))
    paste(img, (6, 2, 3), sh.filter(ImageFilter.GaussianBlur(N * 0.028)).point(lambda v: int(v * 0.8)))
    paste(img, grad((74, 70, 76), (20, 18, 22), N, N), mb)
    paste(img, grad((96, 92, 98), (22, 20, 24)), mc)
    # światło z lewej i cień z prawej na główce
    side = Image.new("L", (N, 1))
    for x in range(N):
        side.putpixel((x, 0), int(255 * max(0, min(1, (x / N - 0.46) / 0.24)) * 0.62))
    paste(img, (4, 3, 5), ImageChops.multiply(mc, side.resize((N, N))))
    dent = mask(lambda d: d.polygon(curve([(0.40, 0.30), (0.432, 0.345), (0.478, 0.402), (0.50, 0.50), (0.522, 0.402), (0.568, 0.345), (0.60, 0.30), (0.50, 0.37), (0.432, 0.345), (0.478, 0.402)]), fill=255)).filter(ImageFilter.GaussianBlur(N * 0.012))
    paste(img, (6, 5, 8), ImageChops.multiply(dent, mc).point(lambda v: int(v * 0.75)))
    bg = Image.new("RGB", (N, 1))
    for x in range(N):
        t = (x / N - 0.30) / 0.40
        k = 0.45 + 0.75 * math.exp(-((t - 0.30) / 0.20) ** 2) - 0.12 * max(0, t - 0.6)
        bg.putpixel((x, 0), tuple(min(255, int(c * k)) for c in (236, 186, 96)))
    paste(img, bg.resize((N, N)), mo)
    # jasna krawędź ronda i główki
    for m, k in ((mb, 0.0045), (mc, 0.004)):
        o = Image.new("L", (N, N), 0)
        o.paste(m, (int(N * k * 0.5), int(N * k)))
        edge = ImageChops.subtract(m, o)
        if m is mb:
            edge = ImageChops.subtract(edge, mc)
        paste(img, (206, 176, 128), edge.point(lambda v: int(v * 0.75)))
    out = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    drop = Image.new("L", (N, N), 0)
    drop.paste(body, (0, int(N * 0.010)))
    out.putalpha(drop.filter(ImageFilter.GaussianBlur(N * 0.010)).point(lambda v: int(v * 0.45)))
    rgba = img.convert("RGBA")
    rgba.putalpha(body)
    return Image.alpha_composite(out, rgba)


im = icon()
small = im.crop((int(N * 0.085),) * 2 + (int(N * 0.915),) * 2)  # Windows: bez marginesu, który dodaje Mac
im.resize((1024, 1024), Image.LANCZOS).save("res/kronix.icns", sizes=[(s, s) for s in (16, 32, 64, 128, 256, 512, 1024)])
small.resize((256, 256), Image.LANCZOS).save("res/kronix.ico", sizes=[(s, s) for s in (16, 24, 32, 48, 64, 128, 256)])
if len(sys.argv) > 1:
    im.resize((512, 512), Image.LANCZOS).save(sys.argv[1])
