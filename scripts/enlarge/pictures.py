"""The pictures of a tile: cut out, enlarged plainly and by the AI."""

import pathlib

import numpy as np
from PIL import Image
from tiles import TIMES

ROOT = pathlib.Path(__file__).resolve().parents[2]
ORIGINALS = ROOT / "build/data/textures"
# Git ignores it. The build takes the finished textures from there.
ENLARGED = ROOT / "game-files/enlarged"
RAW = ENLARGED / "raw"  # as the AI made them
TEXTURES = ENLARGED / "textures"


def raw(tile):
    return RAW / f"{tile.sent}.png"


def cut(tile):
    """The original's tile with the room round it."""
    whole = Image.open(ORIGINALS / tile.texture).convert("RGB")
    right, bottom = tile.left + tile.size, tile.top + tile.size
    part = np.asarray(whole.crop((tile.left, tile.top, right, bottom)))
    room, none = (tile.room, tile.room), (0, 0)
    part = np.pad(part, (none, room, none), tile.across)
    return Image.fromarray(np.pad(part, (room, none, none), tile.down))


def blur(picture, sigma):
    reach = int(3 * sigma) + 1
    kernel = np.exp(-(np.arange(-reach, reach + 1) ** 2) / (2 * sigma**2))
    kernel /= kernel.sum()
    for axis in (0, 1):
        room = [(0, 0)] * 3
        room[axis] = (reach, reach)
        wide = np.moveaxis(np.pad(picture, room, "edge"), axis, 0)
        length = len(wide) - 2 * reach
        parts = (k * wide[i : i + length] for i, k in enumerate(kernel))
        picture = np.moveaxis(sum(parts), 0, axis)
    return picture


def both(tile):
    """The tile enlarged plainly, and by the AI in the original's colors.

    The AI darkens a little, so all that is wider than about a pixel of the
    original stays the original's, but for the flat ones.
    """
    side = (tile.size + 2 * tile.room) * TIMES
    plain = cut(tile).resize((side, side), Image.Resampling.BICUBIC)
    plain = np.asarray(plain, float)
    made = Image.open(raw(tile)).convert("RGB")
    made = made.resize((side, side), Image.Resampling.LANCZOS)
    made = np.asarray(made, float)
    if not tile.flat:
        made = made + blur(plain, 1.5 * TIMES) - blur(made, 1.5 * TIMES)
    inside = slice(tile.room * TIMES, (tile.room + tile.size) * TIMES)
    return plain[inside, inside], made[inside, inside]
