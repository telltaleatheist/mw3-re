"""The launcher's drawn pictures (assets/launcher/README.md): the emblem, the gear's cog, UPDATE's arrow, UPDATE ALL's
tick and the banner's fade, each drawn here with Pillow from plain shapes. Nothing generated, nothing traced.

    python3 -I tools/package/launcher_drawn.py [--check]

Writes them to assets/launcher; --check only says whether the files there are what this draws (exit 1 if not).
Each is drawn at four times its size and scaled down (Lanczos), so its edges are smooth.
"""
import io
import math
import pathlib
import sys

from PIL import Image, ImageDraw

OUT = pathlib.Path(__file__).resolve().parent.parent.parent / 'assets' / 'launcher'
SS = 4  # supersampling
WHITE = (255, 255, 255, 255)
AMBER = (245, 180, 69, 255)
STEEL = (58, 66, 77, 255)
RIM = (138, 148, 160, 255)
DARK = (18, 22, 27, 255)


def canvas(w, h):
    im = Image.new('RGBA', (w * SS, h * SS), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def done(im, w, h):
    return im.resize((w, h), Image.LANCZOS)


def hexagon(cx, cy, r):
    return [(cx + r * math.cos(math.radians(60 * i - 90)), cy + r * math.sin(math.radians(60 * i - 90))) for i in range(6)]


def emblem():
    """A pointed-top hexagon: a light steel rim, a dark steel face, an amber chevron pointing down under an amber bar."""
    n = 256
    im, d = canvas(n, n)
    c, r = n * SS / 2, n * SS / 2 - 2 * SS
    d.polygon(hexagon(c, c, r), fill=RIM)
    d.polygon(hexagon(c, c, r - 14 * SS), fill=DARK)
    d.polygon(hexagon(c, c, r - 22 * SS), fill=STEEL)
    u = SS
    d.rectangle([c - 62 * u, c - 58 * u, c + 62 * u, c - 38 * u], fill=AMBER)
    d.polygon([(c - 70 * u, c - 22 * u), (c - 40 * u, c - 22 * u), (c, c + 22 * u), (c + 40 * u, c - 22 * u),
               (c + 70 * u, c - 22 * u), (c, c + 70 * u)], fill=AMBER)
    return done(im, n, n)


def cog():
    """Eight square teeth round a ring, a hole in the middle; white (the stylesheet tints it)."""
    n = 168
    im, d = canvas(n, n)
    c = n * SS / 2
    outer, body, hole, half = 80 * SS, 60 * SS, 26 * SS, 15 * SS
    for i in range(8):
        a = math.radians(45 * i)
        ca, sa = math.cos(a), math.sin(a)
        pts = [(body - 6 * SS, -half), (outer, -half * 0.8), (outer, half * 0.8), (body - 6 * SS, half)]
        d.polygon([(c + x * ca - y * sa, c + x * sa + y * ca) for x, y in pts], fill=WHITE)
    d.ellipse([c - body, c - body, c + body, c + body], fill=WHITE)
    d.ellipse([c - hole, c - hole, c + hole, c + hole], fill=(0, 0, 0, 0))
    return done(im, n, n)


def download():
    """An arrow down into an open tray; white."""
    w, h = 136, 112
    im, d = canvas(w, h)
    u = SS
    d.rectangle([56 * u, 0, 80 * u, 50 * u], fill=WHITE)
    d.polygon([(30 * u, 42 * u), (106 * u, 42 * u), (68 * u, 80 * u)], fill=WHITE)
    d.rectangle([0, 72 * u, 14 * u, 112 * u], fill=WHITE)
    d.rectangle([122 * u, 72 * u, 136 * u, 112 * u], fill=WHITE)
    d.rectangle([0, 98 * u, 136 * u, 112 * u], fill=WHITE)
    return done(im, w, h)


def check():
    """Two thick rounded strokes; white."""
    w, h = 130, 110
    im, d = canvas(w, h)
    u, t = SS, 22 * SS
    a, b, e = (12 * u, 58 * u), (48 * u, 94 * u), (118 * u, 16 * u)
    d.line([a, b, e], fill=WHITE, width=t, joint='curve')
    for x, y in (a, b, e):
        d.ellipse([x - t / 2, y - t / 2, x + t / 2, y + t / 2], fill=WHITE)
    return done(im, w, h)


def fade():
    """White, its alpha rising left to right; the stylesheet tints it (the banner's picture fading into its words)."""
    im = Image.new('RGBA', (256, 1))
    im.putdata([(255, 255, 255, x) for x in range(256)])
    return im


def png(im):
    out = io.BytesIO()
    im.save(out, 'PNG', optimize=True)
    return out.getvalue()


def main():
    check_only = sys.argv[1:] == ['--check']
    if sys.argv[1:] and not check_only:
        sys.exit(__doc__)
    bad = 0
    for name, draw in (('emblem.png', emblem), ('cog.png', cog), ('download.png', download), ('check.png', check),
                       ('fade.png', fade)):
        data, f = png(draw()), OUT / name
        same = f.is_file() and f.read_bytes() == data
        if check_only:
            bad += not same
            print(f'launcher_drawn: {name} {"as drawn" if same else "NOT as drawn"}')
        elif not same:
            f.write_bytes(data)
            print(f'launcher_drawn: assets/launcher/{name} written ({len(data)} bytes)')
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
