# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow"]
# ///
"""Draws the cat's animation frames and writes them as 1-bit bitmaps for M5GFX.

  uv run tools/cat_frames.py                       # writes src/cat_frames.h
  uv run tools/cat_frames.py --preview out.png     # also writes a preview on a 200x200 "screen"

Coordinates are in final pixels on a SIZE x SIZE canvas. Shapes are drawn at SCALE x and box-filtered
down, then thresholded, so curves come out smooth without anti-aliasing.
"""

import argparse
import math
import pathlib

from PIL import Image, ImageDraw

SIZE = 100
SCALE = 8
LINE = 3.0  # outline width in px
THIN = 1.6  # whiskers, blush, mouth

ROOT = pathlib.Path(__file__).resolve().parent.parent


def P(x, y):
    return (x * SCALE, y * SCALE)


def cubic(p0, p1, p2, p3, t):
    u = 1 - t
    return (
        u**3 * p0[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t**3 * p3[0],
        u**3 * p0[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t**3 * p3[1],
    )


def curve(start, *segments, n=24):
    """start, then (control1, control2, end) cubic segments."""
    pts = [start]
    cur = start
    for c1, c2, end in segments:
        pts += [cubic(cur, c1, c2, end, i / n) for i in range(1, n + 1)]
        cur = end
    return pts


def ellipse(cx, cy, rx, ry, n=96):
    return [(cx + rx * math.cos(2 * math.pi * i / n), cy + ry * math.sin(2 * math.pi * i / n)) for i in range(n + 1)]


def mirror(pts):
    return [(SIZE - x, y) for x, y in pts]


def shift(pts, dx=0, dy=0):
    return [(x + dx, y + dy) for x, y in pts]


class Pen:
    def __init__(self):
        self.img = Image.new("L", (SIZE * SCALE, SIZE * SCALE), 255)
        self.d = ImageDraw.Draw(self.img)

    def stroke(self, pts, w=LINE, color=0):
        pts = [P(*p) for p in pts]
        r = w * SCALE / 2
        for a, b in zip(pts, pts[1:]):
            self.d.line([a, b], fill=color, width=round(w * SCALE))
        for x, y in pts:
            self.d.ellipse([x - r, y - r, x + r, y + r], fill=color)

    def fill(self, pts, color=255):
        self.d.polygon([P(*p) for p in pts], fill=color)

    def shape(self, pts, w=LINE):
        """White-filled closed shape with a black outline."""
        self.fill(pts, 255)
        self.stroke(pts + [pts[0]], w)

    def tube(self, pts, outer=8.0, inner=2.6):
        """White tube with black outline and rounded ends (the tail)."""
        self.stroke(pts, outer, 0)
        self.stroke(pts, inner, 255)

    def heart(self, cx, cy, s):
        pts = []
        for i in range(64):
            t = 2 * math.pi * i / 64
            x = 16 * math.sin(t) ** 3
            y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
            pts.append((cx + x * s / 16, cy - y * s / 16))
        self.fill(pts, 0)

    def bitmap(self):
        small = self.img.resize((SIZE, SIZE), Image.BOX)
        return small.point(lambda v: 0 if v < 128 else 255).convert("1")


# --- the cat -----------------------------------------------------------------------------------------------------
#
# Style follows tools/reference/cat.png: head and body are one rounded blob (3/4 view, facing right), pointed ear in
# the middle of the top, squarish ear at the top-right, big oval eyes with dot pupils, scalloped paws, fluffy tail
# lying on the ground to the left, hatched ground. States change eyes, mouth, tail and props, never the silhouette.


def spline(pts, n=10):
    """Catmull-Rom through pts (open)."""
    out = [pts[0]]
    for i in range(len(pts) - 1):
        p0 = pts[i - 1] if i > 0 else pts[i]
        p1, p2 = pts[i], pts[i + 1]
        p3 = pts[i + 2] if i + 2 < len(pts) else pts[i + 1]
        for k in range(1, n + 1):
            t = k / n
            t2, t3 = t * t, t * t * t
            out.append(
                tuple(
                    0.5
                    * (
                        2 * p1[j]
                        + (-p0[j] + p2[j]) * t
                        + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t2
                        + (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t3
                    )
                    for j in range(2)
                )
            )
    return out


def closed_spline(pts, n=10):
    loop = [pts[-1]] + pts + [pts[0], pts[1]]
    return spline(loop, n)[n : n * (len(pts) + 1) + 1]


def rotate(pts, cx, cy, deg):
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    return [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for x, y in pts]


def arc(cx, cy, rx, ry, start, end, n=24):
    """Ellipse arc, angles in degrees (0 = right, 90 = down)."""
    return [
        (cx + rx * math.cos(math.radians(start + (end - start) * i / n)),
         cy + ry * math.sin(math.radians(start + (end - start) * i / n)))
        for i in range(n + 1)
    ]


LINE = 2.4

GROUND_Y = 80.5
TAIL_PIVOT = (39, 79)
TAIL = [(39, 66), (28, 63.5), (16, 64.5), (8, 67), (3.5, 71), (3.5, 76), (7, 79.5), (16, 81), (29, 80.5), (40, 79)]

# Outline runs between sharp corners (ear tips, ear notch); each run is smoothed on its own.
BODY_RUNS = [
    [(42, 79.5), (40.5, 73), (37.5, 64), (35, 52), (34.5, 41), (37, 31), (42, 22), (49, 15), (59.5, 8.5)],  # left, up to ear tip
    [(59.5, 8.5), (61.5, 12), (63.5, 17.5)],  # into the notch
    [(63.5, 17.5), (70, 15), (80.5, 12.5)],  # to the right ear
    [(80.5, 12.5), (81.5, 24), (82, 40)],  # right side of the head
    [(82, 40), (87, 42), (92, 48), (95, 57), (94.5, 66), (91, 73), (86.5, 79.5)],  # shoulder / haunch
]


def toes(x0, x1, y, count):
    """Scalloped paw: `count` small loops bulging down between x0 and x1."""
    w = (x1 - x0) / count
    pts = []
    for i in range(count):
        cx = x1 - w * (i + 0.5)
        pts += arc(cx, y, w / 2, 2.6, 0, 180, n=12)
    return pts


def body_outline():
    pts = []
    for run in BODY_RUNS:
        pts += spline(run)[1:] if pts else spline(run)
    # bottom, right to left: right paw toes, belly, left paw toes
    pts += toes(71.5, 86.5, GROUND_Y, 3)
    pts += [(68, GROUND_Y), (59, GROUND_Y)]
    pts += toes(42, 59, GROUND_Y, 3)
    return pts


LEFT_EYE = (51.5, 28, 10, 9)  # cx, cy, rx, ry
RIGHT_EYE = (69.5, 29, 8.2, 10)

GROUND = [
    [(5, 86.5), (21, 83.5)],
    [(18, 90), (38, 85.5)],
    [(31, 94), (43, 91.5)],
    [(46, 91.5), (64, 87.5)],
    [(68, 90), (86, 86.5)],
    [(80, 94), (91, 91.5)],
]


def eye_open(pen, eye, pupil_dx, pupil_dy):
    cx, cy, rx, ry = eye
    pen.shape(ellipse(cx, cy, rx, ry))
    r = 1.4
    px, py = cx + pupil_dx, cy + pupil_dy
    pen.fill(ellipse(px, py, r, r, n=16), 0)


def eye_happy(pen, eye):
    """Closed, smiling eye: an arch where the eye was."""
    cx, cy, rx, ry = eye
    pen.stroke(arc(cx, cy + ry * 0.35, rx * 0.75, ry * 0.6, 200, 340))


def mouth(pen, smile):
    # tiny nose ticks between the eyes, then a little loop (wider when smiling)
    pen.stroke([(59.6, 35.1), (59.9, 36.7)], 1.4)
    pen.stroke([(62.2, 35.3), (62.0, 36.7)], 1.4)
    w = 3.4 if smile else 2.6
    pen.stroke(arc(61, 36.7, w, 2.4 if smile else 1.8, 0, 180, n=16), 1.8)


def ground(pen):
    for line in GROUND:
        pen.stroke(line, THIN)


def legs(pen):
    pen.stroke(spline([(59.5, 61), (60, 70), (60.5, 79)]), LINE)
    pen.stroke(spline([(75.5, 61), (73, 70), (69.5, 79)]), LINE)


def draw_cat(pen, tail_deg=0):
    ground(pen)
    tail = closed_spline(rotate(TAIL, *TAIL_PIVOT, tail_deg))
    pen.shape(tail, LINE)
    pen.shape(body_outline(), LINE)
    legs(pen)


# happy: eyes squeeze shut in a smile, tail swishes up off the ground, hearts float up.
HAPPY = [
    {"tail": 0, "eyes": "open", "hearts": [(20, 40, 4)]},
    {"tail": 12, "eyes": "happy", "hearts": [(17, 30, 5)]},
    {"tail": 24, "eyes": "happy", "hearts": [(14, 19, 6), (25, 33, 4)]},
]


def draw_happy(frame):
    f = HAPPY[frame]
    pen = Pen()
    draw_cat(pen, f["tail"])
    if f["eyes"] == "open":
        eye_open(pen, RIGHT_EYE, -3.2, 0.5)
        eye_open(pen, LEFT_EYE, 0.8, 0.5)
    else:
        eye_happy(pen, RIGHT_EYE)
        eye_happy(pen, LEFT_EYE)
    mouth(pen, smile=f["eyes"] == "happy")
    for x, y, s in f["hearts"]:
        pen.heart(x, y, s)
    return pen.bitmap()


ANIMATIONS = {"happy": draw_happy}
FRAME_COUNT = 3


# --- output ------------------------------------------------------------------------------------------------------


def pack(bitmap):
    """MSB-first rows padded to whole bytes, 1 = black (M5GFX drawBitmap layout)."""
    stride = (SIZE + 7) // 8
    px = bitmap.load()
    out = bytearray(stride * SIZE)
    for y in range(SIZE):
        for x in range(SIZE):
            if px[x, y] == 0:
                out[y * stride + x // 8] |= 0x80 >> (x % 8)
    return out


def header(frames):
    stride = (SIZE + 7) // 8
    lines = [
        "// Generated by tools/cat_frames.py. Do not edit; change the script and rerun it.",
        "#pragma once",
        "",
        "#include <stdint.h>",
        "",
        f"#define CAT_FRAME_WIDTH {SIZE}",
        f"#define CAT_FRAME_HEIGHT {SIZE}",
        f"#define CAT_FRAME_COUNT {FRAME_COUNT}",
        f"#define CAT_FRAME_BYTES {stride * SIZE}",
        "",
    ]
    for name, bitmaps in frames.items():
        lines.append(f"static const uint8_t cat_{name}_frames[CAT_FRAME_COUNT][CAT_FRAME_BYTES] = {{")
        for bm in bitmaps:
            data = pack(bm)
            lines.append("  {")
            for i in range(0, len(data), 20):
                lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i : i + 20]) + ",")
            lines.append("  },")
        lines.append("};")
        lines.append("")
    return "\n".join(lines)


def preview(frames, path, zoom=3):
    screens = []
    for bitmaps in frames.values():
        for bm in bitmaps:
            screen = Image.new("L", (200, 200), 255)
            screen.paste(bm.convert("L"), ((200 - SIZE) // 2, (200 - SIZE) // 2))
            screens.append(screen.resize((200 * zoom, 200 * zoom), Image.NEAREST))
    gap = 12
    sheet = Image.new("L", (len(screens) * (200 * zoom + gap) + gap, 200 * zoom + 2 * gap), 140)
    for i, s in enumerate(screens):
        sheet.paste(s, (gap + i * (200 * zoom + gap), gap))
    sheet.save(path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=str(ROOT / "src" / "cat_frames.h"))
    parser.add_argument("--preview")
    args = parser.parse_args()

    frames = {name: [draw(i) for i in range(FRAME_COUNT)] for name, draw in ANIMATIONS.items()}
    pathlib.Path(args.out).write_text(header(frames))
    if args.preview:
        preview(frames, args.preview)


if __name__ == "__main__":
    main()
