"""How true the AI's tiles are to the original's."""

import numpy as np
from pictures import blur, both, cut, raw
from PIL import Image
from tiles import WRAP

SIDE = 512  # of the pictures that are compared
PART = 128  # of the parts looked for in them


def grey(picture):
    return blur(np.asarray(picture.convert("L"), float)[:, :, None], 2)[:, :, 0]


def drift(original, made, pixel):
    """How far a part moved, in pixels of the original, and how alike the
    parts are: the least alike one."""
    reach = int(max(3 * pixel, 6))
    least, most = 1.0, 0.0
    starts = range(PART // 2, SIDE - PART // 2, PART)
    for top, left in ((y, x) for y in starts for x in starts):

        def part(picture, y, x):
            return picture[y : y + PART : 3, x : x + PART : 3].ravel()

        want = part(original, top, left)
        if want.std() < 1.5:
            continue  # nothing there to compare

        def alike(dy, dx, want=want, top=top, left=left):
            return np.corrcoef(want, part(made, top + dy, left + dx))[0, 1]

        def steps(start):
            first, last = min(reach, start), min(reach, SIDE - PART - start)
            return range(-first, last + 1, 2)

        here = alike(0, 0)
        least = min(least, here)
        best = max(
            (alike(dy, dx), dy, dx) for dy in steps(top) for dx in steps(left)
        )
        if best[0] > here + 0.02:
            most = max(most, np.hypot(best[1], best[2]) / pixel)
    return most, least


def seams(tile):
    """How much more the tile's opposite sides differ than the plain
    enlargement's do, where the texture repeats."""
    more = 0.0
    plain, made = both(tile)
    for axis, fill in ((1, tile.across), (0, tile.down)):
        if fill != WRAP:
            continue
        for picture, sign in ((made, 1), (plain, -1)):
            lines = np.moveaxis(picture.mean(2), axis, 0)
            usual = np.abs(np.diff(lines, axis=0)).mean()
            more += sign * np.abs(lines[0] - lines[-1]).mean() / max(usual, 0.5)
    return more


def check(tile):
    square = (SIDE, SIDE)
    original = cut(tile).resize(square, Image.Resampling.LANCZOS)
    made = Image.open(raw(tile)).convert("RGB")
    made = made.resize(square, Image.Resampling.LANCZOS)
    pixel = SIDE / (tile.size + 2 * tile.room)
    moved, alike = drift(grey(original), grey(made), pixel)
    colors = np.asarray(original, float) - np.asarray(made, float)
    colors = np.abs(colors.mean((0, 1))).max()
    look = "  <- look at it" if moved > 1 or alike < 0.75 or colors > 25 else ""
    return (
        f"{tile.name:9}  moved {moved:3.1f} pixels  alike {alike:.2f}"
        f"  colors off by {colors:4.1f}  seams {seams(tile):+.1f}{look}"
    )
