"""Ninja: Shadow of Darkness's logo (python docs/branding/make_logo.py): The Bozos' clown as a masked ninja, drawn with
BozoEngine's logo tool (BozoEngine/tools/branding/make_logo.py: the clown, the console blue, the boot towers, the
wordmark) plus this game's variant: a black hood with a crimson rim, a cloth mask over the mouth (the nose above it),
a katana slung across the back, a blood-red crescent moon and drifting smoke puffs (the smoke bombs). Generic shapes
only, no game art.

Writes docs/branding/nsod_icon_1024.png, nsod_icon_256.png, nsod_banner.png and the window's icon port/app/nsod.ico
(the usual Windows sizes). BozoEngine's tree: BOZO_ENGINE (default the pinned release in BozoEngine/, else
../BozoEngine beside this repository). The font: Exo 2 (SIL OFL 1.1), BOZO_LOGO_FONT=<Exo2[wght].ttf>.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
ENGINE = os.environ.get('BOZO_ENGINE') or next(
    (p for p in (os.path.join(ROOT, 'BozoEngine'), os.path.join(os.path.dirname(ROOT), 'BozoEngine'))
     if os.path.isdir(os.path.join(p, 'tools', 'branding'))), os.path.join(ROOT, 'BozoEngine'))
sys.path.insert(0, os.path.join(ENGINE, 'tools', 'branding'))
import make_logo as logo  # noqa: E402  (BozoEngine's tool)
from PIL import Image, ImageDraw, ImageFilter  # noqa: E402

SS = logo.SS
# The game's colours: a black hood and mask with a crimson rim, a red moon, a steel blade, grey smoke.
HOOD = (16, 14, 22)
HOOD_RIM = (176, 34, 52)
MASK = (28, 24, 36)
MASK_FOLD = (58, 50, 72)
MOON = (226, 46, 58)
BLADE = (212, 220, 238)
BLADE_EDGE = (120, 130, 160)
HILT = (120, 26, 38)
HILT_WRAP = (36, 30, 44)
GUARD = (196, 168, 92)
SMOKE = (150, 156, 180)


def crescent(canvas, x, y, rr):
    """A blood-red crescent moon: a disc with a smaller disc cut out towards the upper left, glowing."""
    cx, cy, cr = x - rr * 0.42, y - rr * 0.3, rr * 0.86

    def shape(dd):  # drawing replaces pixels: the second disc leaves a transparent bite
        dd.ellipse([x - rr, y - rr, x + rr, y + rr], fill=MOON + (255,))
        dd.ellipse([cx - cr, cy - cr, cx + cr, cy + cr], fill=(0, 0, 0, 0))
    logo.glow_shape(canvas, shape, rr * 0.35, 1.3)


def smoke(canvas, puffs, alpha=150):
    """Soft grey puffs: (x, y, radius) circles, blurred together."""
    layer = Image.new('RGBA', canvas.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    for x, y, rr in puffs:
        d.ellipse([x - rr, y - rr, x + rr, y + rr], fill=SMOKE + (alpha,))
    blur = max(rr for _, _, rr in puffs) * 0.35
    canvas.alpha_composite(layer.filter(ImageFilter.GaussianBlur(blur)))


def katana(canvas, x0, y0, x1, y1, r):
    """A katana from its pommel (x0, y0) to its tip (x1, y1): a wrapped crimson hilt, a gold guard, a slightly curved
    steel blade with a darker back edge."""
    L = math.hypot(x1 - x0, y1 - y0)
    ux, uy = (x1 - x0) / L, (y1 - y0) / L
    nx, ny = -uy, ux
    d = ImageDraw.Draw(canvas)
    hilt = 0.24
    hx, hy = x0 + ux * L * hilt, y0 + uy * L * hilt
    w = r * 0.075
    d.polygon([(x0 + nx * w, y0 + ny * w), (hx + nx * w, hy + ny * w), (hx - nx * w, hy - ny * w),
               (x0 - nx * w, y0 - ny * w)], fill=HILT + (255,))
    for k in range(1, 7):  # the wrap's diamonds
        t = k / 7 * hilt
        px, py = x0 + ux * L * t, y0 + uy * L * t
        d.line([(px + nx * w, py + ny * w), (px - nx * w + ux * w, py - ny * w + uy * w)], fill=HILT_WRAP + (255,),
               width=max(2, int(r * 0.025)))
    gw = r * 0.16
    d.ellipse([hx - gw, hy - gw, hx + gw, hy + gw], fill=GUARD + (255,), outline=(120, 96, 40, 255),
              width=max(2, int(r * 0.02)))
    steps = 30
    back, edge = [], []
    for i in range(steps + 1):
        t = i / steps
        bend = math.sin(t * math.pi) * r * 0.1  # the blade's curve
        px = hx + (x1 - hx) * t + nx * bend
        py = hy + (y1 - hy) * t + ny * bend
        bw = r * 0.06 * (1 - 0.85 * t ** 3)
        back.append((px + nx * bw, py + ny * bw))
        edge.append((px - nx * bw, py - ny * bw))

    def blade(dd):
        dd.polygon(back + edge[::-1], fill=BLADE + (255,))
    logo.glow_shape(canvas, blade, r * 0.05, 0.7)
    ImageDraw.Draw(canvas).line(back, fill=BLADE_EDGE + (255,), width=max(2, int(r * 0.022)))


def ninja_back(canvas, cx, cy, r):
    """Behind the head: the katana across the back (its hilt over the right shoulder), then the hood (a cowl wider than
    the face falling to the shoulders, a crimson rim). Drawn where BozoEngine's clown draws fire hair."""
    katana(canvas, cx + r * 2.05, cy - r * 1.95, cx - r * 1.9, cy + r * 1.95, r)
    layer = Image.new('RGBA', canvas.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    for grow, colour in ((0.07, HOOD_RIM), (0.0, HOOD)):
        d.ellipse([cx - r * (1.2 + grow), cy - r * (1.28 + grow), cx + r * (1.2 + grow), cy + r * (1.14 + grow)],
                  fill=colour + (255,))
        d.polygon([(cx - r * (1.0 + grow), cy + r * 0.5), (cx + r * (1.0 + grow), cy + r * 0.5),
                   (cx + r * (1.7 + grow), cy + r * (1.9 + grow)), (cx - r * (1.7 + grow), cy + r * (1.9 + grow))],
                  fill=colour + (255,))
    canvas.alpha_composite(layer.filter(ImageFilter.GaussianBlur(r * 0.1)))
    canvas.alpha_composite(layer)


def ninja_front(canvas, cx, cy, r):
    """Over the face: the hood's brim across the forehead, then the cloth mask over the mouth and cheeks, up to the
    nose, with two folds and a crimson seam; the nose drawn again on top of the cloth's edge."""
    d = ImageDraw.Draw(canvas)
    box = [cx - r * 1.03, cy - r * 1.03, cx + r * 1.03, cy + r * 1.03]
    d.chord(box, 200, 340, fill=HOOD + (255,))
    d.arc(box, 200, 340, fill=HOOD_RIM + (255,), width=max(2, int(r * 0.045)))
    # The mask: the head's lower part from just under the nose, its top edge dipping in the middle.
    top = cy + r * 0.08
    pts = []
    for i in range(41):
        a = math.radians(i / 40 * 180)
        pts.append((cx + math.cos(a) * r * 1.02, cy + math.sin(a) * r * 1.02))
    edge = []
    for i in range(21):
        t = i / 20
        x = cx + r * 1.0 - 2 * r * 1.0 * t
        edge.append((x, top + r * 0.16 * math.sin(t * math.pi)))
    poly = [(cx + r * 1.02, top)] + pts + [(cx - r * 1.02, top)] + edge[::-1]

    def mask(dd):
        dd.polygon(poly, fill=MASK + (255,))
    logo.glow_shape(canvas, mask, r * 0.04, 0.5)
    d = ImageDraw.Draw(canvas)
    lw = max(2, int(r * 0.03))
    for k, dy in enumerate((0.42, 0.62)):  # folds
        w = r * (0.78 - 0.16 * k)
        d.arc([cx - w, cy + r * dy - r * 0.18, cx + w, cy + r * dy + r * 0.18], 20, 160, fill=MASK_FOLD + (255,), width=lw)
    d.line(edge, fill=HOOD_RIM + (255,), width=max(2, int(r * 0.04)))

    def nose(dd):
        nr = r * 0.19
        dd.ellipse([cx - nr, cy + r * 0.04 - nr, cx + nr, cy + r * 0.04 + nr], fill=logo.CIRCLE + (255,))
    logo.glow_shape(canvas, nose, r * 0.1, 1.4)
    nr = r * 0.19
    ImageDraw.Draw(canvas).ellipse([cx - nr * 0.55, cy + r * 0.04 - nr * 0.62, cx - nr * 0.15, cy + r * 0.04 - nr * 0.22],
                                   fill=(255, 220, 225, 200))


_engine_clown = logo.clown


def ninja_clown(canvas, cx, cy, r, fire=False, **_):
    """BozoEngine's clown with fire=True (no hat, no hair puffs; its fire_hair hook draws ninja_back), then the front."""
    _engine_clown(canvas, cx, cy, r, fire=True)
    ninja_front(canvas, cx, cy, r)


logo.fire_hair = ninja_back
logo.clown = ninja_clown


def icon(px):
    W = px * SS
    bg = logo.background(W, W).convert('RGBA')
    bg.alpha_composite(logo.towers(W * 0.4, W, W, W * 1.02, 9))
    crescent(bg, W * 0.2, W * 0.18, W * 0.1)
    smoke(bg, [(W * 0.12, W * 0.9, W * 0.1), (W * 0.24, W * 0.95, W * 0.08), (W * 0.86, W * 0.93, W * 0.09),
               (W * 0.95, W * 0.84, W * 0.06)])
    ninja_clown(bg, W * 0.5, W * 0.55, W * 0.25)
    bg = logo.scanlines(bg, SS * 3)
    mask = Image.new('L', (W, W), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, W - 1, W - 1], radius=W * 0.18, fill=255)
    bg.putalpha(mask)
    return bg.resize((px, px), Image.LANCZOS)


def banner():
    w, h = 2000, 600
    img = logo.wordmark(w, h, False, title='NINJA: SHADOW OF DARKNESS', subtitle='NATIVE PC PORT  ·  THE BOZOS',
                        fire=True, title_size=0.24)
    # The crescent over the right end of the title band and smoke along the bottom, drawn on the finished banner.
    big = img.resize((w * SS // 2, h * SS // 2), Image.LANCZOS).convert('RGBA')
    bw, bh = big.size
    over = Image.new('RGBA', big.size, (0, 0, 0, 0))
    crescent(over, bw * 0.95, bh * 0.17, bh * 0.1)
    smoke(over, [(bw * x, bh * (0.97 - 0.03 * (k % 2)), bh * (0.07 + 0.03 * (k % 3)))
                 for k, x in enumerate((0.33, 0.4, 0.5, 0.62, 0.7, 0.81, 0.9))], alpha=110)
    over.putalpha(over.getchannel('A').point(lambda v: int(v * 0.9)))
    big.alpha_composite(over)
    return big.resize((w, h), Image.LANCZOS)


if __name__ == '__main__':
    big = icon(1024)
    big.save(os.path.join(HERE, 'nsod_icon_1024.png'))
    icon(256).save(os.path.join(HERE, 'nsod_icon_256.png'))
    app = os.path.join(ROOT, 'port', 'app')
    os.makedirs(app, exist_ok=True)
    big.save(os.path.join(app, 'nsod.ico'), sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128),
                                                  (256, 256)])
    banner().save(os.path.join(HERE, 'nsod_banner.png'))
    print('nsod done ->', HERE)
