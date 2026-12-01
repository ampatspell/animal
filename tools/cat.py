# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow", "numpy"]
# ///
"""A cute chibi tabby cat in Game Boy pixel-art style: 1-bit, 64 x 64 frames, lightly dithered, animated.

  uv run tools/cat.py                      # writes tools/reference/cat-sheet.png
                                           #   and src/game/cat/base/cat_frames.{h,cpp} (the frames for the firmware)
  uv run tools/cat.py --preview p.png      # + labelled 3x preview of the sheet
  uv run tools/cat.py --gif anim.gif       # + every state animating side by side
  uv run tools/cat.py --scale 8            # nearest-neighbour upscale the sheet

Sheet: one row per state (STATES order), FRAMES (5) frames per row, 64 x 64 each.

Each frame is built from vector parts (ellipses, strokes, polygons) drawn 4x supersampled into a part-id map and
sampled down by majority. Every part has a group: the outer contour and the edges where a part overlaps a part of
another group get a 1 px black line. Fills are ordered (Bayer 4x4) dither levels, 0..16 black pixels per 16.
`with cat.moved(...)` shifts/squashes everything added inside it (bounces, shivers, squash and stretch).
Face details, drops, Z's and such are pixel stamps drawn last; `line()` (whiskers, rain, motion lines) only draws
over the background.
"""

import argparse
import contextlib
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

CELL = 64
S = 4  # supersampling
FRAMES = 5
FLOOR = 61  # ground-shadow line; also the origin for squash and stretch
WHITE, LIGHT, MID, DARK, BLACK = 0, 3, 6, 10, 16
SHADOW = 4
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])


def rnd(v):
    return int(math.floor(v + 0.5))


def mirror(rows):
    return [r[::-1] for r in rows]


# --- pixel stamps: '#' black, '.' white, anything else transparent ----------------------------------------------

EYES = {
    "open": ["  ###  ", " ##### ", "#..####", "#..####", "#######", "#####.#", " ##### ", "  ###  "],
    "happy": ["  ###  ", " #   # ", "#     #"],
    "closed": ["#     #", " #   # ", "  ###  "],
    "blink": ["       ", "#######", " #   # "],
    "lidded": ["#######", " #.### ", "  ###  "],
    "squeeze": ["##     ", "  ##   ", "    ###", "  ##   ", "##     "],  # '>' (left eye; mirrored right)
}
NOSE = ["  ###  ", "   #   "]
MOUTHS = {  # 7 wide, top row (the nose) goes just under the eyes
    "cat": NOSE + ["#  #  #", " ## ## "],
    "smile": NOSE + [" #...# ", "  ###  "],
    "munch": NOSE + ["  ###  ", " #...# ", "  ###  "],
    "wail": NOSE + ["  ###  ", " #...# ", " #...# ", "  ###  "],
    "yawn": NOSE + [" ##### ", "#.....#", "#.....#", " #...# ", "  ###  "],
    "frown": NOSE + ["       ", "  ###  ", " #   # "],
    "flat": NOSE + ["       ", "  ###  "],
    "tongue": NOSE + ["#  #  #", " ##.## ", "  #.#  ", "   #   "],
    "pant": NOSE + ["#  #  #", " ##.## ", "  #.#  ", "  #.#  ", "   #   "],
    "chatter": NOSE + ["       ", " # # # ", "# # # #"],
    "chatter2": NOSE + ["       ", "# # # #", " # # # "],
    "strain": NOSE + [" ##### ", " #.#.# ", " ##### "],
}
BROWS = {"sad": ["   ##", "###  "], "cross": ["##   ", "  ###"]}  # left brow; mirrored for the right
CHEST = ["# # #", " # # "]
TOES = ["# #"]
HEART = [" ## ## ", "#..#..#", "#.....#", " #...# ", "  #.#  ", "   #   "]
SPARKLE = ["  #  ", "  #  ", "## ##", "  #  ", "  #  "]
TWINKLE = [" # ", "# #", " # "]
ZEDS = [["####", "  # ", " #  ", "####"],
        ["#####", "   # ", "  #  ", " #   ", "#####"],
        ["######", "    # ", "   #  ", "  #   ", " #    ", "######"]]
DROP = ["  #  ", " #.# ", "#...#", "#...#", " ### "]
DROP_SMALL = [" # ", "#.#", " # "]
SPLASH = ["#  #  #", " #   # "]
SNOW = ["# # #", " ### ", "##.##", " ### ", "# # #"]
SNOW_SMALL = ["# #", " # ", "# #"]
SHIVER = [" #", "# ", "# ", "# ", " #"]
SQUIGGLE = ["# ", " #", " #", "# ", "# ", " #"]
FISH = [" ### #", "#.#.##", " ### #"]
FLY = ["# #", " # "]
NOTE = ["  ## ", "  # #", "  #  ", "###  ", "###  "]
PURR = ["##  ##", "  ##  "]


# --- shapes (lists of polygons in pixel coordinates) -----------------------------------------------------------


def ell_pt(cx, cy, rx, ry, t, k=1.0, angle=0.0):
    a, t = math.radians(angle), math.radians(t)
    x, y = k * rx * math.cos(t), k * ry * math.sin(t)
    return (cx + x * math.cos(a) - y * math.sin(a), cy + x * math.sin(a) + y * math.cos(a))


def ellipse(cx, cy, rx, ry, angle=0.0, n=64):
    return [[ell_pt(cx, cy, rx, ry, 360 * i / n, 1.0, angle) for i in range(n)]]


def poly(*pts):
    return [list(pts)]


def shrink(pts, k):
    gx, gy = sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)
    return [(gx + (x - gx) * k, gy + (y - gy) * k) for x, y in pts]


def catmull(pts, steps=8):
    if len(pts) < 3:
        return list(pts)
    p = [pts[0]] + list(pts) + [pts[-1]]
    out = []
    for i in range(1, len(p) - 2):
        p0, p1, p2, p3 = p[i - 1], p[i], p[i + 1], p[i + 2]
        for s in range(steps):
            t = s / steps
            out.append(tuple(
                0.5 * (2 * p1[k] + (-p0[k] + p2[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t * t
                       + (-p0[k] + 3 * p1[k] - 3 * p2[k] + p3[k]) * t ** 3)
                for k in range(2)))
    out.append(pts[-1])
    return out


def stroke(path, r, caps=True):
    """A thick line along path, radius r. caps=False: straight segments only, no round ends or joints (for short
    bands across a thicker stroke, like the tail's rings)."""
    polys = []
    for (x1, y1), (x2, y2) in zip(path, path[1:]):
        length = math.hypot(x2 - x1, y2 - y1) or 1
        nx, ny = -(y2 - y1) / length * r, (x2 - x1) / length * r
        polys.append([(x1 + nx, y1 + ny), (x2 + nx, y2 + ny), (x2 - nx, y2 - ny), (x1 - nx, y1 - ny)])
    if caps:
        for x, y in path:
            polys += ellipse(x, y, r, r, n=28)
    return polys


# --- the cat ---------------------------------------------------------------------------------------------------


class Cat:
    def __init__(self):
        self.parts = []  # (polys, group, shade)
        self.overlays = []  # (polys, level, groups)
        self.stamps = []  # (x, y, rows) top-left
        self.bg_lines = []  # (x1, y1, x2, y2), drawn on background only
        self.shadow = (32, FLOOR, 22, 2)  # dithered ground shadow (cx, cy, rx, ry); not moved
        self.xf = []

    @contextlib.contextmanager
    def moved(self, dx=0.0, dy=0.0, sx=1.0, sy=1.0, ox=32.0, oy=FLOOR):
        """Scale by (sx, sy) around (ox, oy), then shift by (dx, dy), everything added inside the block."""
        self.xf.append((dx, dy, sx, sy, ox, oy))
        try:
            yield
        finally:
            self.xf.pop()

    def T(self, x, y):
        for dx, dy, sx, sy, ox, oy in reversed(self.xf):
            x, y = ox + (x - ox) * sx + dx, oy + (y - oy) * sy + dy
        return x, y

    def _polys(self, polys):
        return [[self.T(x, y) for x, y in p] for p in polys]

    def part(self, polys, group, shade=WHITE):
        self.parts.append((self._polys(polys), group, shade))

    def shade(self, polys, level, *groups):
        self.overlays.append((self._polys(polys), level, set(groups)))

    def stamp(self, x, y, rows, top=False):
        """Centre a stamp on (x, y); with top=True, (x, y) is the middle of its top row."""
        x, y = self.T(x, y)
        self.stamps.append((rnd(x) - len(rows[0]) // 2, rnd(y) if top else rnd(y) - len(rows) // 2, rows))

    def line(self, x1, y1, x2, y2):
        (x1, y1), (x2, y2) = self.T(x1, y1), self.T(x2, y2)
        self.bg_lines.append((rnd(x1), rnd(y1), rnd(x2), rnd(y2)))

    def tail(self, pts, r=2.7, tip=0.15, rings=(0.4, 0.6)):
        """White tail with thin black rings (at fractions of its length) and a black tip."""
        path = catmull(pts)
        n = len(path)
        self.part(stroke(path, r), "tail")
        for a in rings:
            i = int(n * a)
            self.part(stroke(path[i:i + 2], r, caps=False), "tail", BLACK)
        k = int(n * (1 - tip))
        self.part(stroke(path[k:], r), "tail", BLACK)

    def limb(self, x1, y1, x2, y2, group, shade=WHITE, r=3.0, paw=1.5):
        """A leg from (x1, y1) to a round paw at (x2, y2)."""
        self.part(stroke([(x1, y1), (x2, y2)], r) + ellipse(x2, y2, r + paw * 0.6, r + paw * 0.2), group, shade)

    def stripes(self, cx, cy, rx, ry, ts, group, angle=0.0, depth=0.25, half=6):
        """Tabby stripes: black wedges from the edge of an ellipse inwards, at angles ts (degrees, 0 = right)."""
        for t in ts:
            self.part(poly(ell_pt(cx, cy, rx, ry, t - half, 1.0, angle), ell_pt(cx, cy, rx, ry, t + half, 1.0, angle),
                           ell_pt(cx, cy, rx, ry, t, 1 - depth, angle)), group, BLACK)


def head(c, hx=32, hy=27, eyes="open", mouth="cat", ears="up", brows=None, blush=MID, whiskers=True, twitch=0):
    """Big round front-facing head centred on (hx, hy). eyes: a key of EYES, or a (left, right) pair."""
    if ears == "up":
        left = [(hx - 17.5, hy - 6), (hx - 16, hy - 24), (hx - 3, hy - 14)]
    else:  # airplane ears: pointing out to the sides
        left = [(hx - 18.5, hy - 5.5), (hx - 27, hy - 16), (hx - 9.5, hy - 13.2)]
    right = [(2 * hx - x, y) for x, y in left]
    left[1] = (left[1][0] - twitch, left[1][1] + twitch)
    for ear in (left, right):
        c.part(poly(*ear), "head")
    c.part(ellipse(hx, hy, 20, 15), "head")
    c.part(poly((hx - 18, hy + 2), (hx - 23, hy + 8), (hx - 15, hy + 10)), "head")
    c.part(poly((hx + 18, hy + 2), (hx + 23, hy + 8), (hx + 15, hy + 10)), "head")
    for ear in (left, right):
        c.part(poly(*shrink(ear, 0.5)), "ear_in", MID)
    # tabby: three stripes on the forehead, two on each cheek
    c.part(poly((hx - 1, hy - 14.5), (hx + 1, hy - 14.5), (hx, hy - 9)), "head", BLACK)
    c.part(poly((hx - 6, hy - 13), (hx - 4, hy - 13.5), (hx - 4, hy - 10)), "head", BLACK)
    c.part(poly((hx + 6, hy - 13), (hx + 4, hy - 13.5), (hx + 4, hy - 10)), "head", BLACK)
    c.stripes(hx, hy, 20, 15, (186, 199, -6, -19), "head", depth=0.2, half=4)
    c.shade(ellipse(hx + 26, hy + 3, 10, 20), LIGHT, "head")
    if blush:
        c.shade(ellipse(hx - 12, hy + 8.5, 3.5, 1.8), blush, "head")
        c.shade(ellipse(hx + 12, hy + 8.5, 3.5, 1.8), blush, "head")

    left_eye, right_eye = (eyes, eyes) if isinstance(eyes, str) else eyes
    c.stamp(hx - 8, hy + 2, EYES[left_eye])
    c.stamp(hx + 8, hy + 2, mirror(EYES[right_eye]) if right_eye == "squeeze" else EYES[right_eye])
    if brows:
        c.stamp(hx - 9, hy - 4, BROWS[brows])
        c.stamp(hx + 9, hy - 4, mirror(BROWS[brows]))
    c.stamp(hx, hy + 6, MOUTHS[mouth], top=True)
    if whiskers:
        for s in (-1, 1):
            c.line(hx + s * 17, hy + 4, hx + s * 27, hy + 2)
            c.line(hx + s * 17, hy + 6, hx + s * 27, hy + 7)


def sit(c, breathe=0.0, feet=(True, True), legs=True, chest=True):
    """Sitting body under a head at about (32, 27). breathe > 0 swells the chest, < 0 slumps. chest=False leaves out
    the chest fur (a stamp, so it would show through anything put in front)."""
    by, bry = 48.5 - breathe, 11.5 + breathe
    if feet[0]:
        c.part(ellipse(20.5, 57.5, 5.5, 3), "foot_l")
    if feet[1]:
        c.part(ellipse(43.5, 57.5, 5.5, 3), "foot_r")
    c.part(ellipse(32, by, 13.5, bry), "body")
    c.stripes(32, by, 13.5, bry, (160, 183, 20, -3), "body", depth=0.22)
    c.shade(ellipse(48, 50, 9, 14), LIGHT, "body", "foot_r", "leg_r")
    c.shade(ellipse(32, 62, 18, 4), LIGHT, "body", "foot_l", "foot_r")
    if chest:
        c.stamp(32, by - 3, CHEST)
    if legs:
        c.limb(27, 53, 27, 57.5, "leg_l", r=3.0, paw=1.3)
        c.limb(37, 53, 37, 57.5, "leg_r", r=3.0, paw=1.3)
        c.stamp(27, 59, TOES)
        c.stamp(37, 59, TOES)


def tail_curl(s=0.0):
    """Tail curling up on the right of a sitting cat; s sways the tip (px)."""
    return [(42, 56), (51, 56.5), (56.5, 52), (57 + s * 0.5, 44), (55 + s, 41)]


def tail_flat(lift=0.0):
    return [(42, 58), (50, 59), (58, 58.5 - lift)]


# --- states: each takes the frame number 0..FRAMES-1 ------------------------------------------------------------


def idle(f):
    c = Cat()
    c.tail(tail_curl([0, 1, 2, 1, 0][f]))
    sit(c, breathe=[0, 0.5, 1, 0.5, 0][f])
    head(c, hy=26 if f == 2 else 27, eyes="blink" if f == 3 else "open", twitch=2 if f == 4 else 0)
    return c


def happy(f):
    c = Cat()
    hop = [0, -1, -2, -1, 0][f]
    k = [0.92, 0.98, 1.0, 0.98, 0.92][f]
    c.shadow = (32, FLOOR, [22, 19, 16, 19, 22][f], 2)
    with c.moved(dy=hop, sy=k, sx=2 - k):
        c.tail([(42, 55), (51, 52), (55, 44), (55 + [-1, 0, 1, 0, -1][f], 36), (57 + 2 * [-1, 0, 1, 0, -1][f], 32)])
        sit(c)
        head(c, eyes="happy", mouth="smile" if f != 2 else "munch", blush=DARK)
    c.stamp(7, 17 - 2 * f, HEART)
    c.stamp(57, 22 - 2 * ((f + 2) % 5), HEART)
    c.stamp(*[(5, 44), (59, 46)][f % 2], SPARKLE if f % 2 == 0 else TWINKLE)
    return c


def sad(f):
    c = Cat()
    c.tail(tail_flat([0, 0, 1.5, 0, 0][f]), tip=0.25)
    sit(c, breathe=-1 - [0, 0, 0.5, 0.5, 0][f])
    hy = 29 + [0, 0, 1, 1, 0][f]
    head(c, hy=hy, ears="down", brows="sad", mouth="frown", blush=0)
    tx, ty = [(-9, 7), (-10, 9), (-10, 12), (-11, 15), (-11, 18)][f]
    c.stamp(32 + tx, hy + ty, DROP_SMALL)
    return c


def crying(f):
    c = Cat()
    c.tail(tail_flat(), tip=0.25)
    with c.moved(dx=[0, 1, 0, -1, 0][f]):
        sit(c)
        head(c, eyes="squeeze", mouth="wail" if f % 2 == 0 else "munch", ears="down", brows="sad")
        end = [44, 41, 45, 42, 44][f]
        for s in (-1, 1):
            c.part(stroke(catmull([(32 + s * 8, 32), (32 + s * 10, 37), (32 + s * 10.5, end)]), 1.3), "tears")
    path = [(11, 22), (8, 18), (5, 17), (3, 21), (2, 27)]
    for s, phase in ((-1, 0), (1, 2)):
        x, y = path[(f + phase) % 5]
        c.stamp(32 + s * (32 - x), y, DROP if (f + phase) % 5 < 3 else DROP_SMALL)
    return c


def loaf(c, lift=0.0, breathe=0.0):
    """Lying body (a loaf) for a head at about (32, 40), tail out to the right; lift raises the tail tip, breathe > 0
    raises the back. Add the head, then loaf_paws."""
    c.shadow = (32, FLOOR, 28, 2)
    c.tail([(50, 58), (57, 58.5), (61, 56 - lift)], tip=0.3)
    c.part(ellipse(32, 53 - breathe, 22, 8 + breathe), "body")
    c.stripes(32, 53 - breathe, 22, 8 + breathe, (200, 216, 324, 340), "body", depth=0.35, half=4)
    c.shade(ellipse(32, 62, 24, 4), LIGHT, "body")
    c.shade(ellipse(54, 54, 8, 10), LIGHT, "body")


def loaf_paws(c):
    """Front paws out to the sides of a loaf."""
    c.part(ellipse(17, 57.5, 5, 3), "paw_l")
    c.part(ellipse(47, 57.5, 5, 3), "paw_r")
    c.stamp(16, 59, TOES)
    c.stamp(48, 59, TOES)


def bored(f):
    c = Cat()
    loaf(c, [0, 1, 2.5, 1, 0][f])
    yawn = f == 3
    head(c, hy=40, eyes="squeeze" if yawn else "lidded", mouth="yawn" if yawn else "flat", blush=0)
    loaf_paws(c)
    dots = ["#", "# #", "# # #", "", "# # #"][f]
    if dots:
        c.stamp(52 - (5 - len(dots)) // 2, 9, [dots])
    return c


def purring(f):
    c = Cat()
    with c.moved(dx=[0, 1, 0, 1, 0][f]):  # the purr gently shakes it
        loaf(c, [0, 1, 2, 1, 0][f])
        head(c, hy=40, eyes="happy", blush=DARK, twitch=1.5 if f == 2 else 0)
        loaf_paws(c)
    wiggle = f % 2  # rumbling purr lines on the left
    c.stamp(6 + wiggle, 25, PURR)
    c.stamp(6 - wiggle, 29, PURR)
    c.stamp(6 + wiggle, 33, PURR)
    for phase in (0.0, 2.5):  # notes drift up on the right
        p = ((f + phase) % FRAMES) / FRAMES
        c.stamp(57 + (1 if p > 0.5 else 0), 34 - 28 * p, NOTE)
    return c


def sleeping(f):
    """Bored's loaf, asleep: closed eyes, a slow breath, Z's drifting up."""
    c = Cat()
    loaf(c, breathe=[0, 0.5, 1, 0.5, 0][f])
    head(c, hy=39 if f == 2 else 40, eyes="closed", mouth="cat", blush=0)
    loaf_paws(c)
    for phase in (0.0, 0.5):
        p = (f / FRAMES + phase) % 1.0
        c.stamp(53 + 7 * p, 26 - 23 * p, ZEDS[min(int(p * 3), 2)])
    return c


def bowl(c, contents, icon):
    """Bowl on the floor in front of a sitting cat: a heap of food (contents "food") or empty (None)."""
    if contents == "food":
        c.part(ellipse(32, 51, 14, 4.5), "food", MID)
    c.part(poly((13, 51.5), (51, 51.5), (45, 61), (19, 61)), "bowl")
    if contents == "food":
        c.part(ellipse(32, 52, 19.5, 2.2), "bowl")
    else:  # an open rim, so the empty inside shows
        c.part(ellipse(32, 51.5, 19.5, 3.2), "bowl")
        c.part(ellipse(32, 52, 16, 2), "inside")
    c.shade(poly((40, 51), (51, 51), (45, 61), (38, 61)), LIGHT, "bowl")
    c.stamp(32, 57, icon)


def glass(c, x, level=None):
    """Drinking glass on the floor in front of a sitting cat, centred on x: water up to y = level (48 is almost full),
    or empty (None). Hide the chest fur behind it (sit(..., chest=False))."""
    top, bottom, base = 45, 60, 57.5  # rim, floor, top of the thick glass bottom

    def half(y):  # the glass's half-width at y: tapers towards the bottom
        return 8 - 2.5 * (y - top) / (bottom - top)

    c.part(poly((x - 8, top), (x + 8, top), (x + 5.5, bottom), (x - 5.5, bottom)) + ellipse(x, bottom, 5.5, 1.2),
           "glass")
    c.part(poly((x - half(base), base), (x + half(base), base), (x + 5.5, bottom), (x - 5.5, bottom))
           + ellipse(x, bottom, 5.5, 1.2), "base", LIGHT)
    if level is not None:
        w0, w1 = half(level) - 1.5, half(base) - 1.5
        c.part(poly((x - w0, level), (x + w0, level), (x + w1, base), (x - w1, base)), "water", MID)
        c.part(ellipse(x, level, w0, 1.3), "surface")
        c.stamp(x - w0 + 1.5, (level + base) / 2 + 0.5, [".", ".", ".", "."])  # shine on the water
    else:
        c.stamp(x - half(50) + 2.5, 51, ["#", "#", " ", "#"])  # shine on the empty glass
    c.part(ellipse(x, top, 8, 2), "rim")


def thought(c, f, icon):
    """Thought bubble in the top-right corner (for a cat moved 5 px left): a dot, a second dot, then the bubble with
    icon in it from frame 2."""
    c.part(ellipse(51.5, 23.5, 1.3, 1.3), "dot1")
    if f >= 1:
        c.part(ellipse(54, 18.5, 2, 2), "dot2")
    if f >= 2:
        c.part(ellipse(56, 8.5, 7, 6.2), "bubble")
        c.stamp(56 + (1 if f == 3 else 0), 8.5, icon)


def hungry(f):
    c = Cat()
    c.shadow = (27, FLOOR, 22, 2)
    with c.moved(dx=-5):
        c.tail(tail_flat([0, 1.5, 0, 1.5, 0][f]), tip=0.25)
        sit(c, legs=False)
        head(c, brows="sad", mouth=["cat", "munch", "cat", "tongue", "munch"][f])
        bowl(c, None, FISH)
    thought(c, f, FISH)
    if f % 2:  # tummy rumbles
        c.stamp(9, 45, SHIVER)
        c.stamp(6, 45, SHIVER)
        c.stamp(44, 44, mirror(SHIVER))
        c.stamp(47, 44, mirror(SHIVER))
    return c


def eating(f):
    c = Cat()
    c.tail(tail_curl([0, 1, 1, 0, -1][f]))
    sit(c, legs=False)
    head(c, hy=29 + [0, 2, 3, 2, 0][f], eyes="happy", mouth=["smile", "munch", "cat", "munch", "smile"][f])
    bowl(c, "food", FISH)
    crumbs = [[], [(15, 46)], [(12, 42), (50, 45)], [(10, 39), (53, 41), (48, 40)], [(55, 38)]][f]
    for x, y in crumbs:
        c.stamp(x, y, ["#"])
    return c


def thirsty(f):
    c = Cat()
    c.shadow = (27, FLOOR, 22, 2)
    with c.moved(dx=-5):
        c.tail(tail_flat(), tip=0.25)
        sit(c, breathe=-1, legs=False, chest=False)
        head(c, hy=28, eyes="lidded", brows="sad", mouth="pant" if f % 2 else "tongue", blush=0)
        glass(c, 32)
    thought(c, f, DROP)
    return c


def drinking(f):
    c = Cat()
    c.tail(tail_curl([0, 1, 1, 0, -1][f]))
    sit(c, legs=False, chest=False)
    lap = f % 2  # laps on odd frames: head dips, tongue out
    head(c, hy=31 + lap, eyes="closed", mouth="tongue" if lap else "cat")
    glass(c, 32, level=48 + 0.4 * f)  # the water goes down a little as it drinks
    return c


def poop_pile(c, k, dx=0.0, dy=-3.0):
    """Swirly poop; k scales it, (dx, dy) moves it (the default puts it on the litter in the box)."""
    with c.moved(dx=dx, dy=dy, sx=k, sy=k, ox=51, oy=52):
        c.part(ellipse(51, 50, 6.5, 2.8), "poop1", LIGHT)
        c.part(ellipse(51, 46.8, 5, 2.5), "poop2", LIGHT)
        c.part(ellipse(51, 43.8, 3.4, 2.1), "poop3", LIGHT)
        c.part(poly((49.5, 42.5), (52.5, 42.5), (53.5, 39)), "poop3", LIGHT)


def pooping(f):
    c = Cat()
    c.shadow = (32, FLOOR, 30, 2)
    straining = f < 3
    with c.moved(dx=[0, 1, -1, 0, 0][f]):
        c.part(ellipse(26, 46, 13.5, 9), "body")
        c.stripes(26, 46, 13.5, 9, (160, 185, 15, -10), "body", depth=0.25)
        if straining:
            head(c, hx=26, hy=26, eyes="squeeze", mouth="strain", brows="cross", blush=DARK if f == 2 else MID)
        else:
            head(c, hx=26, hy=26, eyes="happy", mouth="cat")
    if f >= 3:
        poop_pile(c, 0.75 if f == 3 else 1.0)
    c.part(poly((3, 52), (61, 52), (61, 61), (3, 61)), "box")
    c.shade(poly((3, 54), (61, 54), (61, 61), (3, 61)), LIGHT, "box")
    c.part(poly((1, 50), (63, 50), (63, 54), (1, 54)), "rim")
    with c.moved(dx=[0, 1, -1, 0, 0][f]):
        c.part(ellipse(20, 50, 4, 2.5), "paw_l")
        c.part(ellipse(32, 50, 4, 2.5), "paw_r")
    for x, y in ((9, 49), (41, 49), (44, 48), (59, 49)):
        c.stamp(x, y, ["#"])
    if straining:
        c.stamp(47, 13 + 2 * f, DROP)
        if f:
            c.line(4, 12, 1, 10)
            c.line(3, 17, 0, 17)
            c.line(4, 22, 1, 24)
    else:
        lift = 2 * (f - 3)
        c.stamp(56, 36 - lift, SQUIGGLE)
        c.stamp(61, 33 - lift, mirror(SQUIGGLE))
    return c


def pooped(f):
    """The poop is still lying there, waiting to be cleaned up: stink, flies and one unamused cat."""
    c = Cat()
    c.shadow = (31, FLOOR, 29, 2)
    c.tail([(15, 58), (9, 59), (3, 57.5 - [0, 1.5, 0, 1.5, 0][f])], tip=0.3)
    with c.moved(dx=-4):
        sit(c, breathe=-1)
        head(c, eyes="lidded", brows="cross", mouth="chatter" if f % 2 == 0 else "chatter2", ears="down", blush=0)
        c.stamp(45, 21, DROP_SMALL)
    poop_pile(c, 1.0, dx=3, dy=7.5)
    for k, x in enumerate((53, 57, 61)):  # stink rising
        step = (f + k) % 3
        c.stamp(x, 42 - 2 * step, SQUIGGLE if (f + k) % 2 == 0 else mirror(SQUIGGLE))
    for phase in (0, 2.5):  # two flies buzzing round
        t = 2 * math.pi * (f + phase) / FRAMES
        c.stamp(55 + 8 * math.cos(t), 47 + 3.5 * math.sin(t), FLY)
    return c


def jumping(f):
    c = Cat()
    if f in (0, 4):  # crouch before, squash on landing
        k = 0.9 if f == 0 else 0.86
        c.shadow = (32, FLOOR, 23, 2)
        with c.moved(sy=k, sx=2 - k):
            c.tail(tail_curl())
            sit(c)
            if f == 0:
                head(c, mouth="cat")
            else:
                head(c, eyes="happy", mouth="smile")
        if f == 4:
            c.part(ellipse(7, 58, 2.6, 2), "dust_l")
            c.part(ellipse(57, 58, 2.6, 2), "dust_r")
        return c
    hy, bcy, bry, legs, arms, tail, shadow = {
        1: (26, 45, 10.5, ((28, 51, 27.5, 58), (36, 51, 36.5, 58)), ((24, 40, 19, 49), (40, 40, 45, 49)),
            [(30, 52), (26, 57), (20, 58), (16, 56)], 19),
        2: (24, 42, 8.5, ((28, 46, 27, 51), (36, 46, 37, 51)), ((26, 40, 13, 36), (38, 40, 51, 36)),
            [(30, 48), (25, 53), (19, 54), (15, 51)], 12),
        3: (25, 43.5, 9.5, ((28, 48, 27, 55), (36, 48, 37, 55)), ((25, 41, 14, 46), (39, 41, 50, 46)),
            [(30, 50), (25, 55), (19, 57), (15, 55)], 15),
    }[f]
    c.shadow = (32, FLOOR, shadow, 1.8)
    c.tail(tail)
    c.limb(*arms[0], "arm_l", r=2.6)
    c.limb(*arms[1], "arm_r", r=2.6)
    c.part(ellipse(32, bcy, 10.5, bry), "body")
    c.stripes(32, bcy, 10.5, bry, (165, 190, 15, -10), "body", depth=0.22)
    c.shade(ellipse(44, bcy + 2, 6, 10), LIGHT, "body")
    c.limb(*legs[0], "leg_l", r=2.6)
    c.limb(*legs[1], "leg_r", r=2.6)
    head(c, hy=hy, eyes="open" if f == 1 else "happy", mouth="cat" if f == 1 else "smile")
    if f == 2:
        for x in (24, 32, 40):
            c.line(x, 56, x, 58)
    return c


RAIN = [(4, 4), (12, 14), (58, 4), (52, 18), (3, 28), (60, 30), (8, 46), (58, 46), (28, 2), (40, 0), (20, 8),
        (46, 8)]


def wet(f):
    c = Cat()
    c.part(ellipse(32, 60, 28 + [0, 0.5, 1, 0.5, 0][f], 3), "puddle", LIGHT)
    sit(c, breathe=-1)
    c.tail([(42, 58), (50, 59.5), (57, 58)], tip=0.3)
    for x, y, s in ((19.5, 49, -1), (44.5, 49, 1), (19, 54, -1), (45, 54, 1)):
        c.part(poly((x, y - 1.5), (x + s * 3.5, y + 1), (x, y + 2)), "body")
    head(c, hy=28, ears="down", brows="sad", mouth="frown", blush=0, twitch=1.5 if f == 2 else 0)
    for s in (-1, 1):
        c.part(poly((32 + s * 19, 33), (32 + s * 24, 37), (32 + s * 16, 37)), "head")
    for x, y in RAIN:
        y = (y + 5 * f) % 56
        c.line(x, y, x - 1, y + 3)
    for x, phase in ((5, 0), (59, 2)):
        step = (f + phase) % 5
        if step < 4:
            c.stamp(x, 16 + 9 * step, DROP_SMALL)
        else:
            c.stamp(x, 57, SPLASH)
    return c


def hot(f):
    c = Cat()
    c.tail(tail_flat([0, 0.5, 1, 0.5, 0][f]), tip=0.25)
    sit(c, breathe=[0, 0.5, 0, 0.5, 0][f])
    head(c, eyes="lidded", mouth="pant" if f % 2 else "tongue", blush=DARK)
    c.part(ellipse(6, 7, 4, 4), "sun", LIGHT)
    for deg in range(0, 360, 45):
        t = math.radians(deg + (22.5 if f % 2 else 0))
        c.line(6 + math.cos(t) * 6, 7 + math.sin(t) * 6, 6 + math.cos(t) * 8, 7 + math.sin(t) * 8)
    x, y = [(46, 12), (49, 15), (51, 19), (52, 23), (53, 28)][f]
    c.stamp(x, y, DROP if f < 3 else DROP_SMALL)
    wave = SQUIGGLE if f % 2 == 0 else mirror(SQUIGGLE)
    for x, y in ((5, 47 - f % 2), (9, 46 + f % 2), (60, 31 - f % 2)):
        c.stamp(x, y, wave)
    return c


SNOWFLAKES = [  # x, start y, stamp, top, bottom: falls 3 px a frame, wrapping within top..bottom (clear of the cat)
    (12, 2, SNOW, 0, 9), (32, 6, SNOW_SMALL, 0, 11), (52, 0, SNOW, 0, 9),
    (3, 18, SNOW_SMALL, 18, 46), (61, 30, SNOW_SMALL, 18, 46),
]


def cold(f):
    c = Cat()
    with c.moved(dx=[-1, 1, -1, 1, 0][f]):
        sit(c, breathe=-1.5)
        c.tail([(44, 58), (34, 60), (22, 59.5)], tip=0.15)
        c.part(stroke(catmull([(19, 43), (25, 46.5), (32, 47.5), (39, 46.5), (45, 43)]), 2.6), "scarf", MID)
        c.part(stroke([(39, 47), (42, 53), (41, 56)], 2.4), "scarf_end", MID)
        c.stripes(41.5, 51.5, 3, 5, (0, 180), "scarf_end", depth=0.9, half=20)
        head(c, hy=29, eyes="squeeze", mouth="chatter" if f % 2 == 0 else "chatter2", ears="down", brows="sad")
    for x, y, rows, top, bottom in SNOWFLAKES:
        c.stamp(x, top + (y - top + 3 * f) % (bottom - top + 1), rows)
    if f % 2 == 0:
        c.stamp(10, 50, SHIVER)
        c.stamp(54, 50, mirror(SHIVER))
    else:
        c.stamp(13, 50, SHIVER)
        c.stamp(51, 50, mirror(SHIVER))
    return c


def sleepy(f):
    """cold without the scarf and the snowflakes: drowsy and a bit shivery, about to drop off."""
    c = Cat()
    with c.moved(dx=[-1, 1, -1, 1, 0][f]):
        sit(c, breathe=-1.5)
        c.tail([(44, 58), (34, 60), (22, 59.5)], tip=0.15)
        head(c, hy=29, eyes="squeeze", mouth="chatter" if f % 2 == 0 else "chatter2", ears="down", brows="sad")
    if f % 2 == 0:
        c.stamp(10, 50, SHIVER)
        c.stamp(54, 50, mirror(SHIVER))
    else:
        c.stamp(13, 50, SHIVER)
        c.stamp(51, 50, mirror(SHIVER))
    return c


STATES = [
    ("idle", idle), ("happy", happy), ("purring", purring), ("sad", sad), ("crying", crying), ("bored", bored),
    ("sleeping", sleeping), ("hungry", hungry), ("eating", eating), ("thirsty", thirsty), ("drinking", drinking),
    ("pooping", pooping), ("pooped", pooped), ("jumping", jumping), ("wet", wet), ("hot", hot), ("cold", cold),
    ("sleepy", sleepy),
]


# --- rendering -------------------------------------------------------------------------------------------------


def downsample(img):
    """Majority label per S x S block; empty unless at least half the samples are labelled."""
    a = np.array(img).reshape(CELL, S, CELL, S).transpose(0, 2, 1, 3).reshape(CELL, CELL, S * S)
    labels = np.unique(a)
    labels = labels[labels != 0]
    if len(labels) == 0:
        return np.zeros((CELL, CELL), int)
    counts = np.stack([(a == k).sum(-1) for k in labels], -1)
    return np.where(counts.sum(-1) >= S * S // 2, labels[counts.argmax(-1)], 0)


def draw_layer(items):
    img = Image.new("I", (CELL * S, CELL * S), 0)
    d = ImageDraw.Draw(img)
    for i, polys in enumerate(items, 1):
        for p in polys:
            d.polygon([(x * S, y * S) for x, y in p], fill=i)
    return downsample(img)


def bresenham(x1, y1, x2, y2):
    dx, dy = abs(x2 - x1), -abs(y2 - y1)
    sx, sy = (1 if x1 < x2 else -1), (1 if y1 < y2 else -1)
    err = dx + dy
    while True:
        yield x1, y1
        if (x1, y1) == (x2, y2):
            return
        e2 = 2 * err
        if e2 >= dy:
            err += dy
            x1 += sx
        if e2 <= dx:
            err += dx
            y1 += sy


def render(c):
    """Returns a CELL x CELL bool array, True = black."""
    ids = draw_layer([p for p, _, _ in c.parts])  # part i+1; higher = in front
    groups = [None] + [g for _, g, _ in c.parts]
    shades = [0] + [s for _, _, s in c.parts]
    ov_ids = draw_layer([p for p, _, _ in c.overlays])

    black = np.zeros((CELL, CELL), bool)
    sx, sy, srx, sry = c.shadow
    for y in range(CELL):
        for x in range(CELL):
            i = ids[y, x]
            if not i:
                inside = ((x + 0.5 - sx) / srx) ** 2 + ((y + 0.5 - sy) / sry) ** 2 <= 1
                black[y, x] = inside and BAYER[y % 4, x % 4] < SHADOW
                continue
            outline = False
            for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                j = ids[ny, nx] if 0 <= nx < CELL and 0 <= ny < CELL else 0
                if j == 0 or (groups[j] != groups[i] and j < i):
                    outline = True
                    break
            level = shades[i]
            o = ov_ids[y, x]
            if o:
                _, olevel, ogroups = c.overlays[o - 1]
                if groups[i] in ogroups:
                    level = max(level, olevel)
            black[y, x] = outline or BAYER[y % 4, x % 4] < level

    for x1, y1, x2, y2 in c.bg_lines:
        for x, y in bresenham(x1, y1, x2, y2):
            if 0 <= x < CELL and 0 <= y < CELL and ids[y, x] == 0:
                black[y, x] = True
    for tx, ty, rows in c.stamps:
        for dy, row in enumerate(rows):
            for dx, ch in enumerate(row):
                x, y = tx + dx, ty + dy
                if 0 <= x < CELL and 0 <= y < CELL and ch in "#.":
                    black[y, x] = ch == "#"
    return black


def to_image(black, scale=1):
    img = Image.fromarray(~black).convert("1")
    if scale > 1:
        img = img.resize((img.width * scale, img.height * scale), Image.NEAREST)
    return img


def build_sheet():
    """Rows = STATES, columns = frames."""
    sheet = np.zeros((len(STATES) * CELL, FRAMES * CELL), bool)
    for r, (_, fn) in enumerate(STATES):
        for f in range(FRAMES):
            sheet[r * CELL:(r + 1) * CELL, f * CELL:(f + 1) * CELL] = render(fn(f))
    return sheet


def cell(sheet, r, f):
    return sheet[r * CELL:(r + 1) * CELL, f * CELL:(f + 1) * CELL]


def preview(sheet, path, scale=3):
    label_w, gap = 70, 4
    size = CELL * scale
    img = Image.new("RGB", (label_w + FRAMES * (size + gap), len(STATES) * (size + gap)), (235, 235, 235))
    d = ImageDraw.Draw(img)
    font = ImageFont.load_default()
    for r, (name, _) in enumerate(STATES):
        y = r * (size + gap)
        d.text((6, y + size // 2 - 6), name, fill=(0, 0, 0), font=font)
        for f in range(FRAMES):
            img.paste(to_image(cell(sheet, r, f), scale).convert("RGB"), (label_w + f * (size + gap), y))
    img.save(path)


def gif(sheet, path, scale=3, columns=6, ms=220):
    label_h, gap = 14, 4
    size = CELL * scale
    rows = math.ceil(len(STATES) / columns)
    font = ImageFont.load_default()
    frames = []
    for f in range(FRAMES):
        img = Image.new("L", (columns * (size + gap), rows * (size + label_h + gap)), 235)
        d = ImageDraw.Draw(img)
        for n, (name, _) in enumerate(STATES):
            r, col = divmod(n, columns)
            x, y = col * (size + gap), r * (size + label_h + gap)
            d.text((x + 3, y + 1), name, fill=0, font=font)
            img.paste(to_image(cell(sheet, n, f), scale).convert("L"), (x, y + label_h))
        frames.append(img)
    frames[0].save(path, save_all=True, append_images=frames[1:], duration=ms, loop=0)


# --- C code for the firmware -----------------------------------------------------------------------------------

GENERATED = "// Generated by tools/cat.py. Do not edit; change the script and rerun it."
CLANG_FORMAT_OFF = "// clang-format off"  # keep the generated layout; the format script runs over all of src/


def code_header():
    return "\n".join([
        GENERATED,
        CLANG_FORMAT_OFF,
        "#pragma once",
        "",
        "#include <stdint.h>",
        "",
        "// The cat: CAT_FRAME_COUNT frames per animation, 1-bit, rows MSB-first,",
        "// CAT_FRAME_STRIDE bytes each, 1 = black (M5GFX drawBitmap layout).",
        f"#define CAT_FRAME_WIDTH {CELL}",
        f"#define CAT_FRAME_HEIGHT {CELL}",
        f"#define CAT_FRAME_COUNT {FRAMES}",
        f"#define CAT_FRAME_STRIDE {CELL // 8}",
        f"#define CAT_FRAME_BYTES {CELL * CELL // 8}",
        "",
        "typedef enum {",
        *[f"  CAT_ANIMATION_{name.upper()}," for name, _ in STATES],
        "  CAT_ANIMATION_COUNT,",
        "} CatAnimation;",
        "",
        "extern const char *const cat_animation_names[CAT_ANIMATION_COUNT];",
        "extern const uint8_t cat_frames[CAT_ANIMATION_COUNT][CAT_FRAME_COUNT][CAT_FRAME_BYTES];",
        "",
    ])


def code_source(sheet):
    lines = [
        GENERATED,
        CLANG_FORMAT_OFF,
        '#include "cat_frames.h"',
        "",
        "const char *const cat_animation_names[CAT_ANIMATION_COUNT] = {",
        *[f'  "{name}",' for name, _ in STATES],
        "};",
        "",
        "const uint8_t cat_frames[CAT_ANIMATION_COUNT][CAT_FRAME_COUNT][CAT_FRAME_BYTES] = {",
    ]
    for r, (name, _) in enumerate(STATES):
        lines.append(f"  {{ // {name}")
        for f in range(FRAMES):
            data = np.packbits(cell(sheet, r, f), axis=1).tobytes()  # MSB-first, 1 = black
            lines.append("    {")
            for k in range(0, len(data), 16):
                lines.append("      " + ", ".join(f"0x{b:02x}" for b in data[k:k + 16]) + ",")
            lines.append("    },")
        lines.append("  },")
    lines += ["};", ""]
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ref = Path(__file__).parent / "reference"
    ap.add_argument("--sheet", default=str(ref / "cat-sheet.png"), help="every state, every frame")
    ap.add_argument("--code", default=str(Path(__file__).resolve().parent.parent / "src" / "game" / "cat" / "base" / "cat_frames"),
                    help="C output path without extension (.h + .cpp)")
    ap.add_argument("--scale", type=int, default=1, help="nearest-neighbour upscale factor for the sheet")
    ap.add_argument("--preview", help="also write a labelled 3x preview of the sheet here")
    ap.add_argument("--gif", help="also write an animated GIF of every state here")
    args = ap.parse_args()
    sheet = build_sheet()
    to_image(sheet, args.scale).save(args.sheet)
    code = Path(args.code)
    code.with_suffix(".h").write_text(code_header())
    code.with_suffix(".cpp").write_text(code_source(sheet))
    print(f"wrote {args.sheet} and {code}.{{h,cpp}} ({len(STATES)} states x {FRAMES} frames, {CELL} px cells)")
    if args.preview:
        preview(sheet, args.preview)
        print(f"wrote {args.preview}")
    if args.gif:
        gif(sheet, args.gif)
        print(f"wrote {args.gif}")


if __name__ == "__main__":
    main()
