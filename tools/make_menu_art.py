#!/usr/bin/env python3
"""Makes the pictures behind the launcher and the F1 menu (launcher/art).

Nothing here comes from the game. The gold-rimmed panel, the orange bars and the two lines at the
foot are drawn here, after what the game's own menus look like. The picture behind the launcher is
the project's own artwork (cabelas_big_game_hunter_artwork_and_icons). The letters are drawn when
the program runs (launcher/gameart.h).

Only needed to change them: python tools/make_menu_art.py
Needs numpy and Pillow.
"""
import os
import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'launcher', 'art')
ART = os.path.join(ROOT, 'cabelas_big_game_hunter_artwork_and_icons')
W, H = 1920, 1080
CX, CY, R = 1010, 450, 410          # the panel: a half circle at the left, open to the right
DARK = np.array([13, 19, 9], float)
ORANGE, YELLOW, GOLD = (np.array(c, float) for c in ((232, 88, 14), (246, 206, 40), (232, 170, 22)))


def smooth(a, lo, hi):
    t = np.clip((a - lo) / (hi - lo), 0, 1); return t * t * (3 - 2 * t)


def grid(w, h):
    y, x = np.mgrid[0:h, 0:w].astype(float); return x + 0.5, y + 0.5


def over(rgb, a, ink, b):
    """ink at strength b over a picture with its own alpha (straight colours)."""
    b = np.clip(b, 0, 1); out = b + a * (1 - b)
    rgb = (ink * b[..., None] + rgb * (a * (1 - b))[..., None]) / np.maximum(out, 1e-6)[..., None]
    return rgb, out


def save(rgb, a, name):
    p = np.dstack([np.clip(rgb, 0, 255), np.clip(a, 0, 1) * 255]).round().astype(np.uint8)
    Image.fromarray(p).save(os.path.join(OUT, name), optimize=True)


def page(inside, outside):
    """The panel, the shade behind the sections and the lines at the foot, over nothing."""
    x, y = grid(W, H)
    d = R - np.hypot(np.maximum(CX - x, 0), y - CY)          # how far inside the panel
    rgb, a = np.zeros((H, W, 3)) + DARK, np.full((H, W), float(outside))
    side = smooth(x, 120, 420) * (1 - smooth(x, 560, 760)) * smooth(y, 200, 330) * (1 - smooth(y, 690, 800)) * 0.62
    foot = smooth(y, 850, 960) * 0.80
    rgb, a = over(rgb, a, DARK, side); rgb, a = over(rgb, a, DARK, foot)
    rgb, a = over(rgb, a, DARK, smooth(d, -1, 1) * inside)
    glow = np.where(d > 0, np.exp(-np.maximum(d, 0) / 13.0) * 0.95, 0) * smooth(d, -1, 1)
    rgb, a = over(rgb, a, GOLD, glow)
    rgb, a = over(rgb, a, np.array([22, 44, 12], float), smooth(d, -5, -3.5) * (1 - smooth(d, -1, 0.5)))
    t = np.clip(x / W, 0, 1)[..., None]
    for at, thick, start in ((893, 1.6, 420), (906, 2.6, 0)):
        line = np.clip(thick / 2 + 0.7 - np.abs(y - at), 0, 1) * smooth(x, start, start + 260)
        rgb, a = over(rgb, a, ORANGE * (1 - t) + YELLOW * t, line)
    return rgb, a


def backdrop():
    """The banner, 1080 high from its left. Its title would show below the panel: dusk and more of the trees there."""
    art = np.asarray(Image.open(os.path.join(ART, '01_github_banner.png')).convert('RGB').crop((0, 0, 1536, 682)), float).copy()
    x, y = grid(1536, 682)
    dusk = np.dstack([np.interp(y, (400, 500, 600, 682), c) for c in ((20, 58, 168, 60), (23, 36, 72, 28), (24, 28, 26, 16))])
    dusk *= 1 + 0.05 * np.random.default_rng(4).normal(size=(682, 1536, 1))
    m = (smooth(x, 336, 384) * smooth(y, 380, 450))[..., None]
    art = art * (1 - m) + dusk * m
    strip = art[548:682, 0:330].copy(); m = smooth(grid(330, 134)[1], 0, 40)[..., None]
    for n, at in enumerate(range(330, 1536, 330)):
        part = strip[:, ::-1] if n % 2 == 0 else strip
        w = min(330, 1536 - at); to = art[548:682, at:at + w]
        art[548:682, at:at + w] = to * (1 - m[:, :w]) + part[:, :w] * m[:, :w]
    big = Image.fromarray(np.clip(art, 0, 255).astype(np.uint8)).resize((round(1536 * H / 682), H), Image.LANCZOS).crop((0, 0, W, H))
    soft = np.asarray(big.filter(ImageFilter.GaussianBlur(38)), float); big = np.asarray(big, float)
    x, y = grid(W, H); d = R - np.hypot(np.maximum(CX - x, 0), y - CY)
    s = smooth(d, 0, 30)[..., None]
    return big * (1 - s) + soft * s


def main():
    os.makedirs(OUT, exist_ok=True)
    # The launcher's page, with the game's name at the upper left.
    back = backdrop(); rgb, a = page(0.80, 0.06)
    pic = back * (1 - a[..., None]) + rgb * a[..., None]
    logo = Image.open(os.path.join(ART, '04_game_logo.png')).convert('RGB').crop((4, 4, 588, 238)).resize((474, 190), Image.LANCZOS)
    ink = np.asarray(logo, float); w, h = logo.size; lx, ly = 66, 52
    x, y = grid(W, H)
    shade = np.exp(-(((x - lx - w / 2) / (w * 0.50)) ** 4 + ((y - ly - h / 2) / (h * 0.56)) ** 4)) * 0.72
    pic = pic * (1 - shade[..., None]) + DARK * shade[..., None]
    part = pic[ly:ly + h, lx:lx + w]
    ink = np.clip(ink - 14, 0, 255) * 255 / 241
    pic[ly:ly + h, lx:lx + w] = 255 - (255 - part) * (255 - ink) / 255
    Image.fromarray(np.clip(pic, 0, 255).astype(np.uint8)).save(os.path.join(OUT, 'page.jpg'), quality=90)

    # Over the running game for the F1 menu.
    save(*page(0.84, 0.10), 'menu.png')

    # A pop-up's box: the same dark green with a gold rim.
    w, h = 512, 384; x, y = grid(w, h); r = 34
    qx, qy = np.abs(x - w / 2) - (w / 2 - 8 - r), np.abs(y - h / 2) - (h / 2 - 8 - r)
    d = r - np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) - np.minimum(np.maximum(qx, qy), 0)
    rgb, a = np.zeros((h, w, 3)) + DARK, smooth(d, -1, 1) * 0.97
    rgb, a = over(rgb, a, GOLD, np.where(d > 0, np.exp(-np.maximum(d, 0) / 5.0) * 0.9, 0) * smooth(d, -1, 1))
    save(rgb, a, 'box.png')

    # The chosen line's bar: orange, turning yellow and fading out to the right, with a line under it.
    w, h = 512, 48; x, y = grid(w, h); t = x / w
    ink = ORANGE * (1 - t)[..., None] + YELLOW * t[..., None]
    a = np.clip(1 - t, 0, 1) ** 0.8 * 0.92 * (1 - smooth(y, h - 7, h - 6))
    a = np.maximum(a, smooth(y, h - 4.2, h - 3.4) * (1 - 0.35 * t))
    save(ink, a, 'stroke.png')
    # A button's plate. White: coloured when drawn.
    a = (0.80 + 0.20 * (1 - y / h)) * smooth(np.minimum(np.minimum(x, w - x), np.minimum(y, h - y)), 0, 1.5)
    save(np.zeros((h, w, 3)) + 255, a, 'bar.png')


main()
