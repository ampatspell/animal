# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow"]
# ///
"""Cat animations for the CoreInk, rendered as 1-bit frames at display resolution.

  uv run tools/cat_frames.py                                  # writes src/cat_frames.h + src/cat_frames.cpp
  uv run tools/cat_frames.py --preview out.png                # also writes a contact sheet of every frame
  uv run tools/cat_frames.py --preview out.png --only sad,wet # render + preview just these (writes no code)

The cat's poses come from the sprite sheet tools/reference/cat-sheet.png (12 x 8 cells of 32 x 32: walk cycles
front/side/back, sitting front/side/back, lying, curled up). Each pose is upscaled with EPX (a pixel-art smoothing
scaler) to 8x, then sampled down to S x the sheet: smooth outlines, the sheet's grey shading as ordered (Bayer)
dither, thinner inner lines and a guaranteed closed outer contour. Faces get expressions drawn over the detected
eyes. Props (hearts, Z's, rain...) are smooth vector shapes drawn 4x supersampled, then thresholded.
"""

import argparse
import contextlib
import functools
import math
import pathlib
from dataclasses import dataclass

from PIL import Image, ImageDraw, ImageFont

W = H = 160  # frame size, display px
S = 5  # display px per sheet px
FLOOR = 150  # the cat's lowest pixel row
CX = W // 2
FRAME_COUNT = 4
SS = 4  # supersampling for props
STROKE = 2.2  # prop line width, display px
ROOT = pathlib.Path(__file__).resolve().parent.parent

# --- the sheet ---------------------------------------------------------------------------------------------------

SHEET = ROOT / "tools" / "reference" / "cat-sheet.png"
CELL = 32
BG, FUR, LIGHT, MID, DARK, LINE, EYE, GLINT, EAR, EAR_DARK = range(10)
COLOURS = {
    (120, 195, 128): BG,
    (219, 230, 235): FUR,
    (255, 255, 255): FUR,
    (163, 171, 175): LIGHT,
    (124, 131, 131): MID,
    (80, 76, 76): DARK,
    (48, 52, 48): LINE,
    (0, 0, 0): LINE,
    (52, 76, 120): EYE,
    (100, 167, 219): GLINT,
    (211, 60, 56): EAR,
    (147, 36, 0): EAR_DARK,
}
# Fur shading as dither level out of 16 (0 white, 16 black).
SHADE = {FUR: 0, LIGHT: 0, MID: 4, DARK: 8, EAR: 5, EAR_DARK: 10}
LINE_THIN = 1  # inner lines lose this many px on each fur side
CONTOUR = 2  # the outer contour is at least this thick

BAYER = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))


def dither_ink(level, x, y):
    return level > BAYER[y % 4][x % 4]


@functools.cache
def _sheet():
    return Image.open(SHEET).convert("RGB")


def _source(row, col, hflip, vflip, rot=0):
    """Cell as a class grid cropped to the cat. Dark fur on the silhouette counts as outline; the inner layer of a
    double-thick outline counts as dark fur (at 5x it would otherwise be a heavy black wedge)."""
    im = _sheet()
    g = [[COLOURS[im.getpixel((col * CELL + x, row * CELL + y))] for x in range(CELL)] for y in range(CELL)]
    if hflip:
        g = [r[::-1] for r in g]
    if vflip:
        g = g[::-1]
    for _ in range(rot % 4):  # quarter turns clockwise
        g = [list(r) for r in zip(*g[::-1])]
    out = [r[:] for r in g]
    for y in range(CELL):
        for x in range(CELL):
            if g[y][x] == DARK:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    nx, ny = x + dx, y + dy
                    if not (0 <= nx < CELL and 0 <= ny < CELL) or g[ny][nx] == BG:
                        out[y][x] = LINE
                        break

    def touches(grid, x, y, classes):
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = x + dx, y + dy
            c = grid[ny][nx] if 0 <= nx < CELL and 0 <= ny < CELL else BG
            if c in classes:
                return True
        return False

    contour = {(x, y) for y in range(CELL) for x in range(CELL) if out[y][x] == LINE and touches(out, x, y, (BG,))}
    fur = tuple(SHADE)
    second = []
    for y in range(CELL):
        for x in range(CELL):
            if out[y][x] == LINE and (x, y) not in contour and touches(out, x, y, fur):
                if any((x + dx, y + dy) in contour for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    second.append((x, y))
    second_set = set(second)
    deep = {(x, y) for y in range(CELL) for x in range(CELL)
            if out[y][x] == LINE and (x, y) not in contour and (x, y) not in second_set}
    for x, y in second:  # keep layers that lead into an inner line (e.g. between the paws)
        if not any((x + dx, y + dy) in deep for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
            out[y][x] = DARK
    pts = [(x, y) for y in range(CELL) for x in range(CELL) if out[y][x] != BG]
    x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts)
    y0, y1 = min(p[1] for p in pts), max(p[1] for p in pts)
    return [r[x0 : x1 + 1] for r in out[y0 : y1 + 1]]


def _epx(g):
    """Scale2x/EPX: doubles a pixel-art grid, rounding off staircase corners."""
    h, w = len(g), len(g[0])
    out = [[0] * (2 * w) for _ in range(2 * h)]
    for y in range(h):
        for x in range(w):
            p = g[y][x]
            a = g[y - 1][x] if y > 0 else p
            b = g[y][x + 1] if x < w - 1 else p
            c = g[y][x - 1] if x > 0 else p
            d = g[y + 1][x] if y < h - 1 else p
            o1 = a if c == a and c != d and a != b else p
            o2 = b if a == b and a != c and b != d else p
            o3 = c if d == c and d != b and c != a else p
            o4 = d if b == d and b != a and d != c else p
            out[2 * y][2 * x], out[2 * y][2 * x + 1] = o1, o2
            out[2 * y + 1][2 * x], out[2 * y + 1][2 * x + 1] = o3, o4
    return out


def _layer(hi, fn, size):
    """Coverage (0..255 per display px) of fn over the 8x grid, area-averaged down to size."""
    h, w = len(hi), len(hi[0])
    img = Image.new("L", (w, h))
    img.putdata([fn(c) for r in hi for c in r])
    return list(img.resize(size, Image.BOX).tobytes())  # one byte per pixel in mode L


def _grow(mask, w, h):
    out = [[False] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            if mask[y][x]:
                for yy in range(max(0, y - 1), min(h, y + 2)):
                    for xx in range(max(0, x - 1), min(w, x + 2)):
                        out[yy][xx] = True
    return out


def _shrink(mask, w, h):
    outside = _grow([[not v for v in r] for r in mask], w, h)
    return [[mask[y][x] and not outside[y][x] and 0 < x < w - 1 and 0 < y < h - 1 for x in range(w)]
            for y in range(h)]


@dataclass
class Pose:
    w: int
    h: int
    img: Image.Image  # L: 0 black, 255 white
    mask: Image.Image  # L: 255 where the cat is
    eyes: list  # [(cx, cy, w, h)] display px, pose-local, left to right
    eye_px: list  # [(x, y)] display px covered by eyes, pose-local
    facing: str  # where the nose points: "front", "left" or "right"


@functools.cache
def pose(row, col, hflip=False, vflip=False, facing="front", rot=0):
    g = _source(row, col, hflip, vflip, rot)
    sh, sw = len(g), len(g[0])
    pad = [[BG] * (sw + 2)] + [[BG] + r + [BG] for r in g] + [[BG] * (sw + 2)]
    for _ in range(3):
        pad = _epx(pad)
    hi = [r[8:-8] for r in pad[8:-8]]
    w, h = sw * S, sh * S
    size = (w, h)
    body = _layer(hi, lambda c: 255 if c != BG else 0, size)
    line = _layer(hi, lambda c: 255 if c == LINE else 0, size)
    eye = _layer(hi, lambda c: 255 if c == EYE else 0, size)
    glint = _layer(hi, lambda c: 255 if c == GLINT else 0, size)
    fur = _layer(hi, lambda c: 255 if c in SHADE else 0, size)
    shade = _layer(hi, lambda c: SHADE.get(c, 0) * 15, size)

    def at(m, x, y):
        return m[y * w + x]

    B = [[at(body, x, y) >= 128 for x in range(w)] for y in range(h)]
    L = [[B[y][x] and at(line, x, y) >= 128 for x in range(w)] for y in range(h)]
    E = [[B[y][x] and at(eye, x, y) >= 90 for x in range(w)] for y in range(h)]
    G = [[at(glint, x, y) >= 128 for x in range(w)] for y in range(h)]
    for _ in range(LINE_THIN):  # thin lines from the fur side only, so the silhouette keeps its edge
        F = [[B[y][x] and not L[y][x] and not E[y][x] for x in range(w)] for y in range(h)]
        Fg = _grow(F, w, h)
        L = [[L[y][x] and not Fg[y][x] for x in range(w)] for y in range(h)]
    inner = B
    for _ in range(CONTOUR):
        inner = _shrink(inner, w, h)
    img = Image.new("L", size, 255)
    mask = Image.new("L", size, 0)
    ip, mp = img.load(), mask.load()
    for y in range(h):
        for x in range(w):
            if not B[y][x]:
                continue
            mp[x, y] = 255
            black = L[y][x] or not inner[y][x] or (E[y][x] and not G[y][x])
            if not black and not E[y][x]:
                fv = at(fur, x, y)
                level = round(at(shade, x, y) * 255 / (15 * fv)) if fv else 0
                black = dither_ink(level, x, y)
            ip[x, y] = 0 if black else 255

    # eyes: 8-connected clusters of eye pixels in the source grid
    seen, eyes = set(), []
    for y in range(sh):
        for x in range(sw):
            if g[y][x] in (EYE, GLINT) and (x, y) not in seen:
                stack, comp = [(x, y)], []
                seen.add((x, y))
                while stack:
                    qx, qy = stack.pop()
                    comp.append((qx, qy))
                    for dx in (-1, 0, 1):
                        for dy in (-1, 0, 1):
                            q = (qx + dx, qy + dy)
                            if 0 <= q[0] < sw and 0 <= q[1] < sh and q not in seen and g[q[1]][q[0]] in (EYE, GLINT):
                                seen.add(q)
                                stack.append(q)
                xs, ys = [p[0] for p in comp], [p[1] for p in comp]
                eyes.append(((min(xs) + max(xs) + 1) / 2 * S, (min(ys) + max(ys) + 1) / 2 * S,
                             (max(xs) - min(xs) + 1) * S, (max(ys) - min(ys) + 1) * S))
    eyes.sort()
    eye_px = [(x, y) for y in range(h) for x in range(w) if at(eye, x, y) + at(glint, x, y) >= 60]
    return Pose(w, h, img, mask, eyes, eye_px, facing)


# Poses (row, col, hflip, vflip, facing) — see the sheet.
SIT_FRONT = [(4, 4), (4, 6), (4, 7), (4, 8)]
SIT_LEFT = (4, 3, False, False, "left")  # sitting 3/4, facing left
CROUCH_LEFT = (5, 4, False, False, "left")  # leaning down, nose forward
SIT_AWAY = (5, 3)  # 3/4 from behind
SIT_BACK = [(5, 6), (5, 7), (5, 8)]  # from behind
CURLED_ASLEEP = [(5, 0, False, False, "left"), (5, 1, False, False, "left"), (5, 2, False, False, "left")]
CURLED_AWAKE = [(6, 0, False, False, "left"), (6, 1, False, False, "left"), (6, 2, False, False, "left")]
LOAF_FRONT = [(7, 0), (7, 1), (7, 2)]
LYING = [(4, 0), (4, 1), (4, 2)]
WALK_RIGHT = [(2, 0, False, False, "right"), (2, 1, False, False, "right"), (2, 2, False, False, "right")]
WALK_BACK = [(3, 0), (3, 1), (3, 2)]


# Loaf and curled-up cells whose head runs straight into the tucked paws: they get a clean head (see Frame.head).
CLEAN_HEAD_CELLS = {(7, 0), (7, 1), (7, 2), (5, 0), (5, 1), (5, 2), (6, 0), (6, 1), (6, 2)}
# Head proportions measured on the sitting front head (r4c4), in sheet px: 12 wide (6 either side of the face's
# centre), chin 3.6 below the eye line, nose 1.5 below it. A 3/4 head reaches 1.5 further on the back side.
HEAD_HALF_W = 6.0
HEAD_CHIN = 3.6
HEAD_NOSE = 1.5
HEAD_BACK = 1.5
HEAD_LINE = 3.2  # chin outline weight, display px (matches the sprite's contour)


# --- geometry ----------------------------------------------------------------------------------------------------


def ellipse(cx, cy, rx, ry, n=48):
    return [(cx + rx * math.cos(2 * math.pi * i / n), cy + ry * math.sin(2 * math.pi * i / n)) for i in range(n)]


def arc(cx, cy, rx, ry, start, end, n=16):
    """Angles in degrees, 0 = right, 90 = down."""
    return [(cx + rx * math.cos(math.radians(start + (end - start) * i / n)),
             cy + ry * math.sin(math.radians(start + (end - start) * i / n))) for i in range(n + 1)]


def rotate(pts, cx, cy, deg):
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    return [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for x, y in pts]


# --- frame -------------------------------------------------------------------------------------------------------


@functools.cache
def _dither_pattern(level):
    small = Image.new("L", (W, H), 255)
    p = small.load()
    for y in range(H):
        for x in range(W):
            if dither_ink(level, x, y):
                p[x, y] = 0
    return small.resize((W * SS, H * SS), Image.NEAREST)


@dataclass
class Placed:
    x: int
    y: int
    pose: Pose
    eye_override: list = None  # eye positions borrowed from a same-silhouette pose

    def eyes(self):
        src = self.eye_override if self.eye_override is not None else self.pose.eyes
        return [(self.x + cx, self.y + cy, w, h) for cx, cy, w, h in src]


def _pose(spec):
    return pose(*spec) if len(spec) > 2 else pose(*spec, facing="front")


class Frame:
    def __init__(self):
        self.img = Image.new("L", (W * SS, H * SS), 255)
        self.d = ImageDraw.Draw(self.img)

    def _p(self, pts):
        return [(x * SS, y * SS) for x, y in pts]

    # vector drawing, in display px
    def stroke(self, pts, w=STROKE, color=0):
        pts = self._p(pts)
        r = w * SS / 2
        for a, b in zip(pts, pts[1:]):
            self.d.line([a, b], fill=color, width=max(1, round(w * SS)))
        for x, y in pts:
            self.d.ellipse([x - r, y - r, x + r, y + r], fill=color)

    def fill(self, pts, color=255):
        self.d.polygon(self._p(pts), fill=color)

    def shape(self, pts, w=STROKE, fill=255):
        """Closed shape with a black outline; fill is 0/255 or ("dither", level)."""
        if isinstance(fill, tuple):
            self.dither(pts, fill[1])
        else:
            self.fill(pts, fill)
        if w:
            self.stroke(pts + [pts[0]], w)

    def dither(self, pts, level):
        mask = Image.new("L", self.img.size, 0)
        ImageDraw.Draw(mask).polygon(self._p(pts), fill=255)
        self.img.paste(_dither_pattern(level), (0, 0), mask)

    def dot(self, x, y, r, color=0):
        self.fill(ellipse(x, y, r, r, 24), color)

    # the cat
    def put(self, spec, cx=CX, dx=0, dy=0, shadow=True, round_eyes=True, eyes_from=None):
        """Draws a sheet pose standing on FLOOR, centred on cx; dy < 0 lifts it (the shadow stays down).
        round_eyes redraws the sheet's square eyes as round ones with a highlight. eyes_from: a pose with the same
        silhouette to take eye positions from (the sheet's closed eyes are too faint to detect)."""
        p = _pose(spec)
        x = round(cx - p.w / 2) + dx
        y = FLOOR - p.h + 1 + dy
        if shadow:
            rx = max(8, p.w * 0.42 + dy * 0.9)
            self.shape(ellipse(cx + dx, FLOOR + 1, rx, 3.8, 40), 0, ("dither", 8))
        big = (p.w * SS, p.h * SS)
        self.img.paste(p.img.resize(big, Image.NEAREST), (x * SS, y * SS), p.mask.resize(big, Image.NEAREST))
        placed = Placed(x, y, p, _pose(eyes_from).eyes if eyes_from else None)
        if tuple(spec[:2]) in CLEAN_HEAD_CELLS and not any(spec[2:4]) and (len(spec) < 6 or spec[5] % 4 == 0):
            self.head(placed)
        if round_eyes:
            self.erase_eyes(placed)
            for i, (ecx, ecy, ew, eh) in enumerate(placed.eyes()):
                s = _inner(placed, i)
                self.fill(ellipse(ecx, ecy, ew * 0.5, eh * 0.55, 24), 0)
                self.dot(ecx - s * ew * 0.12 - 0.5, ecy - eh * 0.2, max(1.2, ew * 0.14), 255)
        return placed

    def paste_image(self, img, mask, x, y):
        """Pastes a display-resolution image (e.g. from cat_image) with its silhouette mask at (x, y)."""
        big = (img.width * SS, img.height * SS)
        self.img.paste(img.resize(big, Image.NEAREST), (x * SS, y * SS), mask.resize(big, Image.NEAREST))

    def head(self, placed):
        """Redraws the lower half of a loaf/curled head so it no longer melts into the tucked paws: clears below the
        eye line, draws two tucked paws, then closes the head with a rounded chin sized like the sitting head."""
        fp = face_points(placed)
        if not fp:
            return
        facing, mid, eye_y, cx = fp["facing"], fp["mid"], fp["eye_y"], fp["cx"]
        half = HEAD_HALF_W * S
        floor = placed.y + placed.pose.h
        rx, ry = half - HEAD_LINE / 2, HEAD_CHIN * S - HEAD_LINE / 2
        left = cx - half - (1.6 * S if facing <= 0 else 0.4 * S)  # cheek tufts stick out on the face side
        right = cx + half + (1.0 * S if facing >= 0 else 0.4 * S)
        self.fill([(left, eye_y), (right, eye_y), (right, floor), (left, floor)], 255)
        if facing <= 0:  # the face-side cheek tuft just above the eye line, outside the head outline
            self.fill([(left, eye_y - 2 * S), (cx - half, eye_y - 2 * S), (cx - half, eye_y), (left, eye_y)], 255)
        # tucked front paws, resting on the floor under the chin
        paw_w, paw_h = 4.4 * S, 2.7 * S
        offsets = (-2.6, 2.6) if facing == 0 else (1.6 * -facing, -2.8 * -facing)  # far paw first
        paw_right = cx + max(offsets) * S + paw_w / 2
        for off in offsets:
            px = cx + off * S
            pts = [(px - paw_w / 2, floor)] + arc(px, floor - paw_h + paw_w / 2 * 0.6, paw_w / 2, paw_w / 2 * 0.6,
                                                    180, 360, 12) + [(px + paw_w / 2, floor)]
            self.shape(pts, 2.4, 255)
            for k in (-1, 1):
                self.stroke([(px + k * paw_w * 0.17, floor - 1), (px + k * paw_w * 0.17, floor - 4)], 1.4)
        # join the right-hand paw to the body's bottom edge (cleared above)
        if right > paw_right:
            self.stroke([(paw_right - 2, floor - 1), (right + 1, floor - 1)], 2.2)
        # rounded chin over the paws' tops
        chin = arc(cx, eye_y, rx, ry, 0, 180, 24)
        self.fill(chin, 255)
        self.stroke(chin, HEAD_LINE)
        nx, ny = fp["nose"]
        self.stroke([(nx - 3, ny), (nx + 3, ny)], 2.6)

    def erase_eyes(self, placed, upper_only=False):
        for ecx, ecy, ew, eh in placed.eyes():  # round eyes may reach a little past the sheet's eye pixels
            pts = ellipse(ecx, ecy, ew * 0.56, eh * 0.62, 24)
            if upper_only:
                pts = [(x, min(y, ecy)) for x, y in pts]
            self.fill(pts, 255)
        for ex, ey in placed.pose.eye_px:
            if upper_only:
                near = [c for c in placed.pose.eyes if abs(c[0] - ex) <= c[2] and abs(c[1] - ey) <= c[3]]
                if near and ey >= near[0][1]:
                    continue
            X, Y = (placed.x + ex) * SS, (placed.y + ey) * SS
            self.d.rectangle([X, Y, X + SS - 1, Y + SS - 1], fill=255)

    def bitmap(self):
        small = self.img.resize((W, H), Image.BOX)
        return small.point(lambda v: 0 if v < 128 else 255).convert("1")


@functools.cache
def cat_image(spec):
    """A pose rendered on its own (clean head, round eyes) and cropped: (image, silhouette mask), display px."""
    tmp = Frame()
    tmp.put(spec, shadow=False)
    img = tmp.img.resize((W, H), Image.BOX).point(lambda v: 0 if v < 128 else 255)
    pad = Image.new("L", (W + 2, H + 2), 255)
    pad.paste(img, (1, 1))
    ImageDraw.floodfill(pad, (0, 0), 128)  # everything reachable from outside through white is background
    mask = pad.crop((1, 1, W + 1, H + 1)).point(lambda v: 0 if v == 128 else 255)
    box = mask.getbbox()
    return img.crop(box), mask.crop(box)


# --- faces (drawn over the detected eyes) --------------------------------------------------------------------------


def face_points(placed):
    """Face anchors from the eyes and the head proportions (display px): head centre, eye line, nose, mouth, chin."""
    eyes = placed.eyes()
    if not eyes:
        return None
    facing = {"left": -1, "right": 1}.get(placed.pose.facing, 0)
    mid = sum(e[0] for e in eyes) / len(eyes)
    eye_y = sum(e[1] for e in eyes) / len(eyes)
    if len(eyes) == 1:  # side view: the nose is further out on the facing side
        nose = (mid + facing * 1.6 * S, eye_y + HEAD_NOSE * S)
    else:
        nose = (mid + facing * 1.0 * S, eye_y + HEAD_NOSE * S)
    return {
        "facing": facing,
        "mid": mid,
        "eye_y": eye_y,
        "cx": mid - facing * HEAD_BACK * S,
        "nose": nose,
        "mouth": (nose[0], nose[1] + 2.4),  # top of the mouth, just under the nose
        "chin": eye_y + HEAD_CHIN * S,
    }



def _inner(placed, i):
    """+1 if the nose is to the right of eye i, -1 if to the left."""
    if placed.pose.facing == "left":
        return -1
    if placed.pose.facing == "right":
        return 1
    return 1 if i == 0 and len(placed.eyes()) > 1 else -1


def eyes_happy(f, placed, weight=2.4):
    """^ ^ (purring); a lighter weight for sleeping."""
    f.erase_eyes(placed)
    for cx, cy, w, h in placed.eyes():
        f.stroke(arc(cx, cy + h * 0.3, w * 0.5, h * 0.5, 200, 340), weight)


SLEEP_EYES = 1.6  # line weight of the closed ^ ^ eyes while dozing or asleep


def eyes_closed(f, placed):
    """Sleepy downward curves."""
    f.erase_eyes(placed)
    for cx, cy, w, h in placed.eyes():
        f.stroke(arc(cx, cy - h * 0.2, w * 0.5, h * 0.45, 20, 160), 2.4)


def eyes_squeezed(f, placed):
    """> <"""
    f.erase_eyes(placed)
    for i, (cx, cy, w, h) in enumerate(placed.eyes()):
        s = _inner(placed, i)
        f.stroke([(cx - s * w * 0.45, cy - h * 0.45), (cx + s * w * 0.4, cy), (cx - s * w * 0.45, cy + h * 0.45)], 2.4)


def eyes_lidded(f, placed, slant=0.0):
    """Heavy lids: the top half of each eye hidden under a lid line. slant > 0 lifts the inner end (sad)."""
    f.erase_eyes(placed, upper_only=True)
    for i, (cx, cy, w, h) in enumerate(placed.eyes()):
        s = _inner(placed, i)
        f.stroke([(cx - s * w * 0.7, cy + slant * h * 0.35), (cx + s * w * 0.65, cy - slant * h * 0.35)], 2.2)


def brows(f, placed, kind="worried"):
    for i, (cx, cy, w, h) in enumerate(placed.eyes()):
        s = _inner(placed, i)
        top = cy - h * 0.95
        if kind == "worried":
            f.stroke([(cx - s * w * 0.55, top + 1.5), (cx + s * w * 0.45, top - 2.5)], 2.0)
        else:
            f.stroke([(cx - s * w * 0.55, top - 2.5), (cx + s * w * 0.45, top + 1.5)], 2.0)


def mouth_open(f, placed, r=3.5, ry=None):
    """Open mouth (wail, yawn) hanging just below the nose."""
    mx, my = face_points(placed)["mouth"]
    ry = ry or r
    f.shape(ellipse(mx, my + ry, r, ry, 24), 1.6, 0)


def tears(f, placed, t, amount=2):
    """Tear streaks from the outer corners and drops falling; t in [0, 1) animates the fall."""
    for i, (cx, cy, w, h) in enumerate(placed.eyes()):
        s = -_inner(placed, i)  # outer side
        x0, y0 = cx + s * w * 0.45, cy + h * 0.4
        f.stroke([(x0, y0), (x0 + s * 1.5, y0 + 5), (x0 + s * 2.5, y0 + 9)], 2.0)
        for k in range(amount):
            tt = (t + k / amount) % 1.0
            drop(f, x0 + s * (4 + tt * 10), y0 + 13 + tt * 30, 3.2)


# --- props -------------------------------------------------------------------------------------------------------


def heart(f, cx, cy, s):
    pts = []
    for i in range(48):
        t = 2 * math.pi * i / 48
        x = 16 * math.sin(t) ** 3
        y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        pts.append((cx + x * s / 32, cy - y * s / 32))
    f.fill(pts, 0)
    f.dot(cx - s * 0.2, cy - s * 0.12, s * 0.09, 255)


def drop(f, x, y, s=3.0):
    """Water drop, round bottom centred at (x, y), point up."""
    pts = arc(x, y, s, s, -30, 210, 14) + [(x, y - s * 2.3)]
    f.shape(pts, 1.5, 255)


def z_letter(f, x, y, s, w=2.4):
    f.stroke([(x, y), (x + s, y), (x, y + s), (x + s, y + s)], w)


def cloud(f, cx, cy, s=1.0, level=4):
    pts = []
    for a0, a1, ox, oy, r in [(150, 290, -11, 2, 7), (200, 340, -2, -3, 9), (230, 380, 9, 0, 7.5), (300, 450, 13, 5, 5)]:
        pts += arc(cx + ox * s, cy + oy * s, r * s, r * s, a0, a1, 10)
    pts += [(cx + 14 * s, cy + 9 * s), (cx - 15 * s, cy + 9 * s), (cx - 17 * s, cy + 5 * s)]
    f.shape(pts, 2.0, ("dither", level))


def rain_lines(f, xs, y0, y1, t, length=6):
    for i, x in enumerate(xs):
        y = y0 + ((t + i * 0.37) % 1.0) * (y1 - y0)
        f.stroke([(x, y), (x - 2, y + length)], 1.5)


def snowflake(f, x, y, r=4.5):
    for a in (90, 150, 210):
        dx, dy = r * math.cos(math.radians(a)), r * math.sin(math.radians(a))
        f.stroke([(x - dx, y - dy), (x + dx, y + dy)], 1.4)
    f.dot(x, y, 1.2)


def sun(f, x, y, r, phase):
    f.shape(ellipse(x, y, r, r, 32), 2.0, 255)
    for k in range(8):
        a = math.radians(phase + k * 45)
        f.stroke([(x + (r + 3.5) * math.cos(a), y + (r + 3.5) * math.sin(a)),
                  (x + (r + 8) * math.cos(a), y + (r + 8) * math.sin(a))], 2.0)


def heat_wave(f, x, y, t):
    f.stroke([(x + 2.2 * math.sin(k / 3.0 + t * math.tau), y - k) for k in range(16)], 1.6)


def bubble(f, x, y, r):
    f.shape(ellipse(x, y, r, r, 32), 1.6, 255)
    if r > 4:
        f.stroke(arc(x, y, r * 0.6, r * 0.6, 200, 250, 6), 1.3)


def vibration(f, x, y, count, facing):
    """Nested arcs; facing -1 bulges left, +1 right."""
    for k in range(count):
        r = 4 + k * 4
        a0, a1 = (145, 215) if facing < 0 else (-35, 35)
        f.stroke(arc(x - facing * 4, y, r, r * 1.3, a0, a1, 8), 1.8)


def ticks(f, x, y, deg, n=2, length=5.0, gap=4.0):
    ux, uy = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    px, py = -uy, ux
    for k in range(n):
        o = (k - (n - 1) / 2) * gap
        x0, y0 = x + px * o, y + py * o
        f.stroke([(x0, y0), (x0 + ux * length, y0 + uy * length)], 1.8)


def note(f, x, y):
    f.fill(rotate(ellipse(x, y, 3.6, 2.6, 20), x, y, -20), 0)
    f.stroke([(x + 3.2, y - 1), (x + 3.2, y - 13)], 1.8)
    f.stroke([(x + 3.2, y - 13), (x + 7.5, y - 9.5)], 1.8)


def question(f, x, y, s=1.0):
    f.stroke(arc(x, y, 4.5 * s, 4.5 * s, 190, 400, 12) + [(x, y + 7 * s)], 2.4)
    f.dot(x, y + 12 * s, 1.6 * s)


def bowl(f, x, y, tilt=0):
    """Empty food bowl, bottom centre at (x, y)."""
    f.shape(rotate([(x - 17, y - 11), (x + 17, y - 11), (x + 12, y), (x - 12, y)], x, y, tilt), 2.2, ("dither", 5))
    f.shape(rotate(ellipse(x, y - 11, 17, 3.6, 40), x, y, tilt), 2.2, 255)
    f.shape(rotate(ellipse(x, y - 10.5, 12, 2.0, 32), x, y, tilt), 1.2, 255)


def fish(f, x, y, flap=0):
    f.shape(ellipse(x, y, 8, 4.5, 28), 1.6, 255)
    f.shape([(x + 6.5, y), (x + 13, y - 5 + flap), (x + 13, y + 5 + flap)], 1.6, 255)
    f.dot(x - 4, y - 1, 1.1)


def thought(f, x, y, rx=17, ry=12, tail=None):
    """Thought bubble centred at (x, y); tail = the point its little circles trail towards."""
    pts = []
    for k in range(9):
        a0 = 360 * k / 9
        bx, by = x + rx * math.cos(math.radians(a0)), y + ry * math.sin(math.radians(a0))
        pts += arc(bx, by, 4.5, 4.5, a0 - 80, a0 + 80, 6)
    f.fill(pts, 255)
    f.stroke(pts + [pts[0]], 1.8)
    f.fill(ellipse(x, y, rx, ry, 40), 255)
    if tail:
        tx, ty = tail
        for k, r in ((0.45, 3.0), (0.78, 2.0)):
            f.shape(ellipse(x + (tx - x) * k, y + ry + (ty - y - ry) * k, r, r, 16), 1.5, 255)


def speed_lines(f, lines, shift):
    for x, y, length in lines:
        f.stroke([(x + shift, y), (x + shift + length, y)], 1.8)


def puff(f, x, y, r):
    f.shape(ellipse(x, y, r, r * 0.8, 20), 1.5, 255)


LITTER_W, LITTER_H = 52, 20  # litter box half width and front height, display px


def litter_back(f, x, y, w=LITTER_W):
    """Back rim and litter surface of a litter box (half width w) whose front bottom centre is at (x, y); draw it
    before the cat."""
    top = y - LITTER_H
    f.shape([(x - w + 4, top - 9), (x + w - 4, top - 9), (x + w, top), (x - w, top)], 2.2, ("dither", 3))


def litter_front(f, x, y, w=LITTER_W):
    """Front panel of the litter box, drawn over the cat's paws (and anything sitting in the litter)."""
    top = y - LITTER_H
    f.shape([(x - w, top), (x + w, top), (x + w - 3, y), (x - w + 3, y)], 2.2, ("dither", 6))
    f.stroke([(x - w + 6, top + 4), (x + w - 6, top + 4)], 1.4)


def fly(f, x, y, flap):
    """Buzzing fly: black body, two wings up (flap 0) or spread (flap 1)."""
    for side in (-1, 1):
        wx, wy = x + side * (2.2 + flap * 1.2), y - 3.0 + flap * 1.2
        f.shape(rotate(ellipse(wx, wy, 2.0, 3.0, 16), wx, wy, side * (25 + flap * 35)), 1.1, 255)
    f.dot(x, y, 2.0)


def poop(f, x, y, s=1.0):
    """Soft-serve swirl sitting on (x, y): three stacked, shrinking rolls and a tip."""
    for k, (rx, ry) in enumerate(((9, 3.6), (6.8, 3.2), (4.4, 2.8))):
        f.shape(ellipse(x, y - (3 + k * 5) * s, rx * s, ry * s, 24), 1.6, ("dither", 10))
    f.shape([(x - 2 * s, y - 16 * s), (x + 2.5 * s, y - 16.5 * s), (x + 0.5 * s, y - 21 * s)], 1.6, ("dither", 10))


def stink(f, x, y, t):
    """Wavy stink line rising from (x, y); t in [0, 1) wiggles it."""
    f.stroke([(x + 2.4 * math.sin(k / 2.6 + t * math.tau), y - k) for k in range(14)], 1.6)


def water_bowl(f, x, y, ripple=0, rx=21, depth=19, empty=False):
    """Deep water dish, bottom centre at (x, y): a drop on its side, water inside with ripple rings (0 = still).
    empty: no water, just the dry bottom."""
    top = y - depth
    f.shape([(x - rx, top), (x + rx, top), (x + rx - 5, y), (x - rx + 5, y)], 2.2, ("dither", 5))
    f.shape(ellipse(x, top, rx, 4.0, 40), 2.2, 255)
    f.shape(arc(x, y - depth / 2 + 3, 3.2, 3.2, -30, 210, 12) + [(x, y - depth / 2 - 4)], 1.3, 255)  # drop emblem
    if empty:
        f.stroke(arc(x, top - 0.5, rx - 6, 2.2, 20, 160, 12), 1.2)  # far side of the dry bottom
        return
    f.shape(ellipse(x, top + 0.6, rx - 4, 2.4, 32), 1.2, ("dither", 4))
    for k in range(ripple):
        r = 3 + k * 4
        f.stroke(arc(x, top + 0.6, r, r * 0.2, 0, 360, 24), 1.1, 255)


def tap(f, x, y):
    """Wall tap whose spout opening is centred at (x, y): a wall plate at the left, pipe, spout bending down, a knob."""
    f.shape([(7, y - 16), (x - 2, y - 16), (x - 2, y - 8), (7, y - 8)], 2.0, ("dither", 4))
    f.shape([(2, y - 22), (7, y - 22), (7, y - 2), (2, y - 2)], 1.8, 255)
    f.shape([(x - 6, y - 18)] + arc(x + 2, y - 10, 8, 8, 270, 360, 6) + [(x + 5, y), (x - 5, y), (x - 6, y - 8)],
            2.0, 255)
    f.shape([(x - 3, y - 18), (x + 3, y - 18), (x + 3, y - 23), (x - 3, y - 23)], 1.8, 255)
    f.shape([(x - 9, y - 26), (x + 9, y - 26), (x + 9, y - 22), (x - 9, y - 22)], 1.8, 255)


def stream(f, x, y0, y1, t):
    """Water falling from y0 to y1 at x: rounded segments sliding down; t in [0, 1) animates them."""
    step = 13
    for k in range(-1, int((y1 - y0) / step) + 1):
        top = y0 + (k + t) * step
        a, b = max(y0, top), min(y1, top + 9)
        if b - a < 2:
            continue
        f.shape([(x - 2, a), (x + 2, a), (x + 2, b), (x - 2, b)], 1.2, 255)


def umbrella(f, gx, gy, length, tilt, rx=50, ry=28, panels=4):
    """Umbrella canopy seen from the side: grip at (gx, gy), shaft `length` px up to the canopy's rim centre, tilted
    by `tilt` degrees (clockwise) about the grip. Alternate panels are dithered. Returns the dome's outline points
    (left to right), e.g. to keep rain off the space underneath."""
    bx, by = gx, gy - length

    def rot(pts):
        return rotate(pts, gx, gy, tilt)

    tips = [-1 + 2 * k / panels for k in range(panels + 1)]

    def rib(t):  # apex to the rim tip at x = bx + t * rx
        if abs(t) < 1e-6:
            return [(bx, by - ry), (bx, by)]
        return arc(bx, by, abs(t) * rx, ry, 270, 180 if t < 0 else 360, 14)

    for k in range(panels):
        a, b = tips[k], tips[k + 1]
        scallop = arc((a + b) / 2 * rx + bx, by, (b - a) / 2 * rx, 5, 180, 360, 10)
        pts = rib(a) + scallop + rib(b)[::-1]  # apex -> tip a, along the rim to tip b, back up to the apex
        f.fill(rot(pts), 255)
        if k % 2 == 0:
            f.dither(rot(pts), 9)
        f.stroke(rot(scallop), 2.0)
    for t in tips:
        f.stroke(rot(rib(t)), 1.6 if abs(t) < 1 else 2.2)
    f.stroke(rot([(bx, by - ry), (bx, by - ry - 5)]), 2.4)  # tip
    return rot(arc(bx, by, rx, ry, 180, 360, 24))


def umbrella_shaft(f, gx, gy, length, tilt):
    """Shaft from the canopy down to the grip, ending in a J hook; drawn separately so it can go behind the cat."""
    f.stroke(rotate([(gx, gy - length), (gx, gy)], gx, gy, tilt), 2.2)


def umbrella_hook(f, gx, gy, tilt):
    f.stroke(rotate(arc(gx - 5, gy, 5, 5, 0, 180, 10), gx, gy, tilt), 2.4)


# --- animations --------------------------------------------------------------------------------------------------
# Each takes a Frame and a frame index (0..FRAME_COUNT-1). The cat stands on FLOOR, centred on CX unless moved.


def happy(f, i):
    """Hops on the spot with ^ ^ eyes, tail flicking; hearts float up."""
    hop = [0, -9, -13, -4][i]
    cat = f.put(SIT_FRONT[i], dy=hop)
    if i:
        eyes_happy(f, cat)
    hearts = [[(34, 74, 13)], [(30, 58, 15), (124, 70, 12)], [(26, 38, 17), (128, 52, 14)],
              [(36, 24, 13), (126, 34, 16), (40, 70, 11)]][i]
    for h in hearts:
        heart(f, *h)


def sad(f, i):
    """Droopy and glum, then turns its back to sulk."""
    cat = f.put([SIT_FRONT[0], SIT_AWAY, SIT_BACK[0], SIT_BACK[1]][i])
    if i == 0:
        eyes_lidded(f, cat, slant=0.8)
        brows(f, cat, "worried")


def crying(f, i):
    """Sobbing: eyes screwed shut, wailing, tears pouring; shaking."""
    shake = [0, 2, 0, -2][i]
    cat = f.put(SIT_FRONT[0], dx=shake)
    eyes_squeezed(f, cat)
    brows(f, cat, "worried")
    mouth_open(f, cat, 3.4, [3.0, 4.2, 3.4, 4.4][i])
    tears(f, cat, i / 4)
    ticks(f, CX + shake - 26, 46, -120, 2, 5, 5)
    ticks(f, CX + shake + 26, 46, -60, 2, 5, 5)


def hungry(f, i):
    """Sits by an empty bowl, sniffs it and nudges it, then dreams of fish."""
    bowl(f, 24, FLOOR, [0, 0, -8, 0][i])
    cat = f.put([SIT_LEFT, CROUCH_LEFT, CROUCH_LEFT, SIT_LEFT][i], cx=98)
    if i == 1:
        ticks(f, 46, 116, -100, 3, 4, 4)
    if i == 2:
        ticks(f, 50, 118, -150, 2, 5, 5)
        ticks(f, 50, 136, 150, 2, 5, 5)
    if i == 3:
        thought(f, 46, 34, 22, 15, tail=(cat.x + 18, cat.y + 6))
        fish(f, 42, 34, 0)
        question(f, 136, 22, 1.0)


def cold(f, i):
    """Loafed up tight, shivering; worried brows; snow falls."""
    shake = [-2, 2, -2, 2][i]
    cat = f.put(LOAF_FRONT[[0, 1, 2, 1][i]], dx=shake)
    brows(f, cat, "worried")
    ticks(f, cat.x - 4, cat.y + 34, 180, 3, 5, 5)
    ticks(f, cat.x + cat.pose.w + 4, cat.y + 34, 0, 3, 5, 5)
    for k, (x, y) in enumerate([(14, 10), (46, 4), (120, 8), (148, 22), (28, 40), (96, 30), (138, 52), (10, 66)]):
        snowflake(f, x + 2 * math.sin(i + k), (y + i * 9) % 90 + 4)


def too_warm(f, i):
    """Flopped flat out on the floor under a blazing sun, heat shimmering, sweating."""
    cat = f.put(LYING[[0, 1, 2, 1][i]])
    sun(f, 132, 28, 11, i * 11)
    for k, x in enumerate((44, 70, 96)):
        heat_wave(f, x, cat.y - 6, i / 4 + k * 0.3)
    drop(f, cat.x + 14 - i * 2, cat.y - 8 + i * 3, 3.2)
    drop(f, cat.x + 30 + i, cat.y - 14 + i * 4, 2.6)


SPIN = [(0, 0), (2, 0, False, False, "right"), (3, 0), (1, 0, False, False, "left")]  # front, side, back, side


def wet(f, i):
    """Soaked, spinning round on the spot to shake it off (front, side, back, other side); a small puddle."""
    rain_lines(f, [14, 30, 46, 114, 130, 146, 24, 136], 2, 96, i / 4, 8)  # behind the cat
    f.shape(ellipse(CX, FLOOR + 1, 30, 4.5, 40), 1.8, ("dither", 4))
    cat = f.put(SPIN[i], shadow=False)
    mid = cat.y + cat.pose.h * 0.55
    for side in (-1, 1):  # drops flung off both sides, further out on alternate frames
        edge = cat.x - 4 if side < 0 else cat.x + cat.pose.w + 4
        for k, (ox, oy) in enumerate(((4, -14), (10, -2), (5, 10))):
            reach = ox + 5 * ((i + k) % 2)
            x = min(W - 6, max(5, edge + side * reach))  # wide side views leave little room: keep them in frame
            drop(f, x, mid + oy - 3 * ((i + k) % 2), 2.6)
    pts = arc(CX, FLOOR - 4, 44, 9, 25, 155, 12)  # spin arrow in front of the paws
    if i % 2:
        pts = pts[::-1]
    pts = pts if i in (0, 1) else pts[::-1]
    f.stroke(pts, 1.8)
    (x0, y0), (x1, y1) = pts[-2], pts[-1]
    ang = math.atan2(y1 - y0, x1 - x0)
    for side in (-1, 1):
        a2 = ang + math.pi + side * 0.55
        f.stroke([(x1, y1), (x1 + 5 * math.cos(a2), y1 + 5 * math.sin(a2))], 1.8)


def sleepy(f, i):
    """Curled up, lids drooping, a yawn, then nodding off with a z."""
    if i < 3:
        cat = f.put(CURLED_AWAKE[i])
    else:
        cat = f.put(CURLED_ASLEEP[0], round_eyes=False, eyes_from=CURLED_AWAKE[0])
    if i == 1:
        eyes_lidded(f, cat)
    if i == 2:
        eyes_happy(f, cat, SLEEP_EYES)
        mouth_open(f, cat, 2.6, 2.4)  # small yawn: there's little room between nose and chin
    if i == 3:
        eyes_happy(f, cat, SLEEP_EYES)
    if i >= 2:
        z_letter(f, cat.x + 4, cat.y - 16 - (i - 2) * 6, 7 + (i - 2) * 2)


def zoomies(f, i):
    """Dashing right flat out: running cycle, bouncing, speed lines and dust behind."""
    spec = WALK_RIGHT[[0, 1, 2, 1][i]]
    nose = 152 + [-2, 0, 2, 0][i]  # anchor the runner by its nose: the poses differ in width
    cat = f.put(spec, cx=nose - pose(*spec).w / 2, dy=[0, -7, 0, -7][i])
    rump = cat.y + cat.pose.h * 0.55
    speed_lines(f, [(4, rump - 6, 16), (10, rump + 4, 12), (2, rump + 14, 18)], [0, 2, 4, 2][i])
    for k, (x, r) in enumerate([(cat.x + 2, 5), (cat.x - 9, 4), (cat.x - 18, 3)]):
        if (k + i) % 4 != 3 and x - r > 2:
            puff(f, x, FLOOR - 3 - k * 2, r)


def sleeping(f, i):
    """Curled up nose to tail, fast asleep; z's drift up."""
    k = [0, 1, 2, 1][i]
    cat = f.put(CURLED_ASLEEP[k], round_eyes=False, eyes_from=CURLED_AWAKE[k])
    eyes_happy(f, cat, SLEEP_EYES)
    zs = [[(36, 52, 8)], [(36, 52, 8), (46, 34, 11)], [(46, 34, 11), (58, 12, 14)], [(58, 12, 14), (36, 52, 8)]]
    for x, y, s in zs[i]:
        z_letter(f, x, y, s)


def sleeping_snoring(f, i):
    """Curled up snoring: a nose bubble swells and pops; big Z."""
    cat = f.put(CURLED_ASLEEP[0], round_eyes=False, eyes_from=CURLED_AWAKE[0])
    eyes_happy(f, cat, SLEEP_EYES)
    nx, ny = face_points(cat)["nose"]
    nx -= 3
    r = [4, 8, 12, 0][i]
    if r:
        bubble(f, nx - r * 0.8, ny - r * 0.6, r)
    else:
        for a in range(0, 360, 60):
            ticks(f, nx - 6 + 9 * math.cos(math.radians(a)), ny - 6 + 9 * math.sin(math.radians(a)), a, 1, 3)
    z_letter(f, 112, [30, 20, 14, 26][i], [12, 16, 18, 14][i], 3.0)


def rolling(f, i):
    """Curled up in a ball and rolling over and over on the floor: a quarter turn each frame."""
    img, mask = cat_image(CURLED_AWAKE[0])
    turn = [None, Image.Transpose.ROTATE_270, Image.Transpose.ROTATE_180, Image.Transpose.ROTATE_90][i]  # clockwise
    if turn:
        img, mask = img.transpose(turn), mask.transpose(turn)
    cx = CX + [-6, -2, 2, 6][i]
    x, y = round(cx - img.width / 2), FLOOR - img.height + 1
    f.shape(ellipse(cx, FLOOR + 1, img.width * 0.42, 3.8, 40), 0, ("dither", 8))
    f.paste_image(img, mask, x, y)
    bx, by = x + img.width / 2, y + img.height / 2
    rx, ry = img.width / 2 + 9, img.height / 2 + 9
    for a0 in (200, 290):  # two arcs hugging the ball, turning clockwise
        pts = arc(bx, by, rx, ry, a0, a0 + 45, 10)
        f.stroke(pts, 2.0)
        (x0, y0), (x1, y1) = pts[-2], pts[-1]
        ang = math.atan2(y1 - y0, x1 - x0)
        for side in (-1, 1):  # arrowhead
            a = ang + math.pi + side * 0.55
            f.stroke([(x1, y1), (x1 + 5 * math.cos(a), y1 + 5 * math.sin(a))], 2.0)
    for k in range(i % 2 + 1):
        puff(f, x - 6 - k * 9, FLOOR - 3, 4 - k)


def purring(f, i):
    """Loafed up, eyes blissfully shut; purr vibrations pulse and a little note floats."""
    cat = f.put(LOAF_FRONT[[0, 1, 2, 1][i]])
    eyes_happy(f, cat)
    n = [1, 2, 3, 2][i]
    vibration(f, cat.x - 6, cat.y + 38, n, -1)
    vibration(f, cat.x + cat.pose.w + 6, cat.y + 38, n, 1)
    if i % 2:
        note(f, 128, 34 - i * 2)
    else:
        note(f, 30, 40)


def pooping(f, i):
    """In the litter box: sits down, strains (eyes screwed shut, sweating, trembling), then relief and a fresh swirl
    with stink lines."""
    shake = [0, -2, 2, 0][i]
    box_x = CX + 6
    litter_back(f, box_x, FLOOR)
    cat = f.put(SIT_FRONT[0], dx=shake - 6, dy=-7, shadow=False)
    if i == 3:
        px = box_x + LITTER_W - 15
        poop(f, px, FLOOR - LITTER_H + 3, 1.3)
        for k, x in enumerate((px - 7, px + 1, px + 9)):
            stink(f, x, FLOOR - LITTER_H - 22, (i + k) / 3)
    litter_front(f, box_x, FLOOR)
    if i in (1, 2):
        eyes_squeezed(f, cat)
        brows(f, cat, "worried")
        drop(f, cat.x + cat.pose.w - 6 + shake, cat.y + 14 + (i - 1) * 6, 3.0)
        ticks(f, cat.x - 4, cat.y + 30, 180, 3, 5, 5)
        ticks(f, cat.x + cat.pose.w + 4, cat.y + 30, 0, 3, 5, 5)
    if i == 3:
        eyes_happy(f, cat)


def drinking_water(f, i):
    """Crouched by a dripping tap, lapping at the stream (tongue out, in, out; splashes), water running into a dish;
    then sits back, eyes shut, licking its lips while the tap drips."""
    sx = 33  # stream x
    tap(f, sx, 46)
    water_bowl(f, sx, FLOOR, [1, 2, 3, 1][i])
    if i < 3:
        stream(f, sx, 47, FLOOR - 19, i / 3)
        cat = f.put(CROUCH_LEFT, cx=100)
        if i != 1:  # tongue out to the stream
            f.shape(rotate(ellipse(sx + 9, 107, 7, 2.4, 20), sx + 9, 107, -15), 1.4, 255)
        else:
            ticks(f, sx - 4, 104, 200, 2, 4, 4)
            drop(f, sx - 9, 116, 2.0)
    else:
        drop(f, sx, 58, 2.6)
        cat = f.put(SIT_LEFT, cx=104)
        eyes_happy(f, cat)
        mx, my = face_points(cat)["mouth"]
        f.shape(ellipse(mx - 1, my + 3, 2.4, 2.2, 16), 1.4, 255)


def umbrella_cat(f, i):
    """Snug under an umbrella in the rain: rain falls all round but not underneath, drops splash off the canopy and
    ring a puddle; the umbrella sways and the cat blinks contentedly."""
    tilt = -18 + [-3, 0, 3, 0][i]
    gx, gy, length = CX + 26, FLOOR - 26, 80
    rim = rotate([(gx, gy - length)], gx, gy, tilt)[0]
    # rain first, skipping the dry space under the canopy
    for k, x in enumerate((6, 16, 26, 136, 146, 154, 42, 60, 96, 118)):
        y = 2 + ((i / 4 + k * 0.37) % 1.0) * (FLOOR - 10)
        if 24 <= x <= 140 and y > rim[1] - 34:
            y = 2 + ((i / 4 + k * 0.37) % 1.0) * max(0, rim[1] - 60)  # above the canopy instead
        f.stroke([(x, y), (x - 2, y + 8)], 1.5)
    # puddle with rings, off to the side in the rain
    f.shape(ellipse(20, FLOOR + 1, 17, 3.8, 32), 1.6, ("dither", 4))
    f.stroke(arc(20, FLOOR + 1, 4 + 4 * (i % 2), 1.2 + i % 2, 0, 360, 20), 1.1, 255)
    umbrella_shaft(f, gx, gy, length, tilt)
    cat = f.put(SIT_FRONT[0], dx=-4)
    umbrella(f, gx, gy, length, tilt)
    if i in (1, 2):
        eyes_happy(f, cat)
    umbrella_hook(f, gx, gy, tilt)
    f.shape(ellipse(gx - 2, gy - 2, 4.6, 3.6, 20), 2.0, 255)  # paw round the handle
    # drops bouncing off the canopy
    for x, side in ((rim[0] - 40, -1), (rim[0] + 38, 1)):
        ticks(f, x, rim[1] - 22 + abs(x - rim[0]) * 0.3, -90 + side * 40 + [0, 10, -10, 0][i], 2, 4, 4)


def dirty_litter(f, i):
    """Sad beside its litter box, which needs cleaning: poop in it, stink rising, flies buzzing. Looks at the box in
    dismay, then at you with worried brows and tears."""
    box_x, box_w = 35, 31
    litter_back(f, box_x, FLOOR, box_w)
    for x, s in ((box_x - 12, 1.15), (box_x + 12, 0.95)):
        poop(f, x, FLOOR - LITTER_H + 3, s)
    litter_front(f, box_x, FLOOR, box_w)
    for k, x in enumerate((box_x - 18, box_x - 6, box_x + 6, box_x + 18)):
        stink(f, x, FLOOR - LITTER_H - 26 - (k % 2) * 4, (i + k) / 4)
    for k, (x, y) in enumerate([[(22, 56), (52, 70)], [(30, 48), (60, 60)], [(40, 54), (48, 74)],
                                [(28, 64), (58, 52)]][i]):
        fly(f, x, y, (i + k) % 2)
        f.dot(x + (-6 if (i + k) % 2 else 6), y + 4, 0.9)  # dotted buzz trail
        f.dot(x + (-11 if (i + k) % 2 else 11), y + 6, 0.9)
    if i % 2 == 0:  # looking at the box
        cat = f.put(SIT_LEFT, cx=105)
        eyes_lidded(f, cat, slant=0.8)
        brows(f, cat, "worried")
        if i == 2:
            ticks(f, cat.x - 2, cat.y + 26, 200, 3, 5, 5)
    else:  # looking at you: please clean it
        cat = f.put(SIT_FRONT[0], cx=116)
        eyes_lidded(f, cat, slant=0.8)
        brows(f, cat, "worried")
        tears(f, cat, (i - 1) / 4, 1 if i == 1 else 2)


def no_water(f, i):
    """Sad by a dry tap and an empty water dish: sniffs the dish, looks up at the tap (one last drop hangs there,
    never falling), then turns to you, dreaming of water, and finally in tears."""
    sx = 33
    tap(f, sx, 46)
    water_bowl(f, sx, FLOOR, empty=True)
    if i == 0:  # sniffing the empty dish
        cat = f.put(CROUCH_LEFT, cx=100)
        brows(f, cat, "worried")
        ticks(f, 50, 116, -150, 2, 5, 5)
        ticks(f, 50, 132, 150, 2, 5, 5)
        return
    f.shape(arc(sx, 52, 2.4, 2.4, -30, 210, 12) + [(sx, 47)], 1.3, 255)  # the last drop, stuck at the spout
    if i == 1:  # looking up at the tap
        cat = f.put(SIT_LEFT, cx=104)
        brows(f, cat, "worried")
        question(f, 58, 16, 1.0)
        return
    cat = f.put(SIT_FRONT[0], cx=112)
    eyes_lidded(f, cat, slant=0.8)
    brows(f, cat, "worried")
    if i == 2:  # dreaming of water
        thought(f, 118, 24, 20, 13, tail=(cat.x + cat.pose.w - 16, cat.y + 2))
        f.shape(arc(118, 28, 6, 6, -30, 210, 14) + [(118, 14)], 1.8, ("dither", 4))
    else:
        tears(f, cat, 0.25, 2)


def grumble(f, x, y):
    """Tummy grumble: a short zigzag."""
    f.stroke([(x + k * 3, y - 3 * (k % 2)) for k in range(5)], 1.6)


def no_food(f, i):
    """Sad by an empty food bowl: sniffs it, stares at it while its tummy grumbles, then turns to you, dreaming of
    fish, and finally in tears."""
    bx = 30
    bowl(f, bx, FLOOR)
    if i == 0:  # sniffing the empty bowl
        cat = f.put(CROUCH_LEFT, cx=100)
        brows(f, cat, "worried")
        ticks(f, 50, 116, -150, 2, 5, 5)
        ticks(f, 50, 132, 150, 2, 5, 5)
        return
    if i == 1:  # staring at it, tummy grumbling
        cat = f.put(SIT_LEFT, cx=104)
        eyes_lidded(f, cat, slant=0.8)
        brows(f, cat, "worried")
        for k, (x, y) in enumerate(((cat.x - 6, cat.y + 66), (cat.x - 12, cat.y + 76))):
            grumble(f, x - k * 2, y)
        return
    cat = f.put(SIT_FRONT[0], cx=112)
    eyes_lidded(f, cat, slant=0.8)
    brows(f, cat, "worried")
    if i == 2:  # dreaming of fish
        thought(f, 116, 24, 21, 13, tail=(cat.x + cat.pose.w - 16, cat.y + 2))
        fish(f, 112, 24, 0)
    else:
        tears(f, cat, 0.25, 2)


ANIMATIONS = [
    ("happy", happy),
    ("sad", sad),
    ("crying", crying),
    ("hungry", hungry),
    ("cold", cold),
    ("too_warm", too_warm),
    ("wet", wet),
    ("sleepy", sleepy),
    ("zoomies", zoomies),
    ("sleeping", sleeping),
    ("sleeping_snoring", sleeping_snoring),
    ("rolling", rolling),
    ("purring", purring),
    ("pooping", pooping),
    ("drinking_water", drinking_water),
    ("umbrella", umbrella_cat),
    ("dirty_litter", dirty_litter),
    ("no_water", no_water),
    ("no_food", no_food),
]


def render(draw, frame):
    f = Frame()
    draw(f, frame)
    return f.bitmap()


# --- output ------------------------------------------------------------------------------------------------------


def pack(bitmap):
    """MSB-first rows padded to whole bytes, 1 = black (M5GFX drawBitmap layout)."""
    stride = (W + 7) // 8
    data = bitmap.load()
    out = bytearray(stride * H)
    for y in range(H):
        for x in range(W):
            if data[x, y] == 0:
                out[y * stride + x // 8] |= 0x80 >> (x % 8)
    return out


def header(names):
    stride = (W + 7) // 8
    return "\n".join([
        "// Generated by tools/cat_frames.py. Do not edit; change the script and rerun it.",
        "#pragma once",
        "",
        "#include <stdint.h>",
        "",
        "// 1-bit frames at display resolution: rows MSB-first, CAT_FRAME_STRIDE bytes each, 1 = black.",
        f"#define CAT_FRAME_WIDTH {W}",
        f"#define CAT_FRAME_HEIGHT {H}",
        f"#define CAT_FRAME_COUNT {FRAME_COUNT}",
        f"#define CAT_FRAME_STRIDE {stride}",
        f"#define CAT_FRAME_BYTES {stride * H}",
        "",
        "typedef enum {",
        *[f"  CAT_ANIMATION_{n.upper()}," for n in names],
        "  CAT_ANIMATION_COUNT,",
        "} CatAnimation;",
        "",
        "extern const char *const cat_animation_names[CAT_ANIMATION_COUNT];",
        "extern const uint8_t cat_frames[CAT_ANIMATION_COUNT][CAT_FRAME_COUNT][CAT_FRAME_BYTES];",
        "",
    ])


def source(frames):
    lines = [
        "// Generated by tools/cat_frames.py. Do not edit; change the script and rerun it.",
        '#include "cat_frames.h"',
        "",
        "const char *const cat_animation_names[CAT_ANIMATION_COUNT] = {",
        *[f'  "{n.replace("_", " ")}",' for n in frames],
        "};",
        "",
        "const uint8_t cat_frames[CAT_ANIMATION_COUNT][CAT_FRAME_COUNT][CAT_FRAME_BYTES] = {",
    ]
    for name, bitmaps in frames.items():
        lines.append(f"  {{ // {name}")
        for bm in bitmaps:
            data = pack(bm)
            lines.append("    {")
            for k in range(0, len(data), 20):
                lines.append("      " + ", ".join(f"0x{b:02x}" for b in data[k : k + 20]) + ",")
            lines.append("    },")
        lines.append("  },")
    lines += ["};", ""]
    return "\n".join(lines)


def preview(frames, path, zoom=2, per_row=2):
    """Contact sheet; zoom 2 = twice the size on the device."""
    cell_w, cell_h = W * zoom, H * zoom
    gap, label_h = 10, 22
    group_w = FRAME_COUNT * (cell_w + 4) + gap
    per_row = min(per_row, len(frames))
    rows = math.ceil(len(frames) / per_row)
    sheet = Image.new("L", (per_row * group_w + gap, rows * (cell_h + label_h + gap) + gap), 200)
    d = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.load_default(size=16)
    except TypeError:
        font = ImageFont.load_default()
    for k, (name, bitmaps) in enumerate(frames.items()):
        gx = gap + (k % per_row) * group_w
        gy = gap + (k // per_row) * (cell_h + label_h + gap)
        d.text((gx, gy), name.replace("_", " "), fill=0, font=font)
        for j, bm in enumerate(bitmaps):
            sheet.paste(bm.convert("L").resize((cell_w, cell_h), Image.NEAREST), (gx + j * (cell_w + 4), gy + label_h))
    sheet.save(path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=str(ROOT / "src" / "cat_frames"), help="output path without extension")
    parser.add_argument("--preview")
    parser.add_argument("--only", help="comma-separated animation names: render and preview just these, no code")
    args = parser.parse_args()

    chosen = ANIMATIONS
    if args.only:
        keep = args.only.split(",")
        chosen = [(n, d) for n, d in ANIMATIONS if n in keep]
    frames = {name: [render(draw, k) for k in range(FRAME_COUNT)] for name, draw in chosen}
    for name, bitmaps in frames.items():  # anything touching the frame edge is probably cropped
        for k, bm in enumerate(bitmaps):
            px = bm.load()
            edge = [(0, j) for j in range(H)] + [(W - 1, j) for j in range(H)]
            edge += [(j, 0) for j in range(W)] + [(j, H - 1) for j in range(W)]
            if any(px[c] == 0 for c in edge):
                print(f"warning: {name} frame {k} touches the edge (cropped?)")
    if not args.only:
        out = pathlib.Path(args.out)
        out.with_suffix(".h").write_text(header(list(frames)))
        out.with_suffix(".cpp").write_text(source(frames))
    if args.preview:
        preview(frames, args.preview)


if __name__ == "__main__":
    main()
