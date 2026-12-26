"""Checks the phone screenshots: right colours, lyrics present, and moving after Play."""
import sys
from PIL import Image, ImageChops

d = sys.argv[1]
def load(n): return Image.open(f"{d}/{n}.png").convert("RGB")
def share(im, test):
    px = list(im.resize((im.width // 4, im.height // 4), Image.NEAREST).getdata())
    return sum(map(test, px)) / len(px)
pink = lambda p: p[0] > 130 and p[1] < 110 and 60 < p[2] < 200 and p[0] > p[2]
dark = lambda p: max(p) < 45
bad = 0
def check(name, ok, detail):
    global bad
    print(("ok   " if ok else "FAIL ") + name + "  " + detail); bad += not ok

for n in ("1-open", "2-playing", "3-landscape", "4-back-again"):
    im = load(n); w, h = im.size
    lyrics = im.crop((0, int(h * .2), w, int(h * .75)))
    p, k = share(lyrics, pink), share(im, dark)
    check(n, p > .004 and k > .6, f"size {w}x{h}, pink in lyrics {p:.1%}, dark background {k:.0%}")
a, b = load("1-open"), load("2-playing"); w, h = a.size
box = (0, int(h * .2), w, int(h * .75))
moved = share(ImageChops.difference(a.crop(box), b.crop(box)), lambda p: max(p) > 60)
check("lyrics move after Play", moved > .005, f"{moved:.1%} of the lyric area changed")
land = load("3-landscape"); check("landscape turns", land.width > land.height, str(land.size))
sys.exit(bad > 0)
