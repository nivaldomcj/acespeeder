"""Makes the enlarged textures for the settings' new look (docs/dev.md).

uv run --group enlarge scripts/enlarge/enlarge.py            all of it
                                                  send       the AI's part
                                                  check      is it true?
                                                  put        the textures
                                                  skies      the clouds above
                                                  sheet      a picture

It sends parts of the game's textures to OpenAI, with the player's own Codex,
and uses some of its allowance. A tile that is there already is not sent again:
delete its picture in game-files/enlarged/raw to have another one made.
"""

import argparse
import shutil
import sys
from concurrent.futures import ProcessPoolExecutor

import codex
import numpy as np
import skies
from check import check
from pictures import ORIGINALS, RAW, TEXTURES, both, cut, raw
from PIL import Image
from tiles import TILES, TIMES


def put(tiles, strength):
    """The tiles' textures, whole: each tile a blend of the plain enlargement
    and the AI's, and where that isn't made yet the plain one."""
    names = {tile.texture for tile in tiles}
    pictures = {}
    for tile in TILES:
        if tile.texture not in names or not raw(tile).exists():
            continue
        if tile.texture not in pictures:
            whole = Image.open(ORIGINALS / tile.texture).convert("RGB")
            size = (whole.width * TIMES, whole.height * TIMES)
            whole = whole.resize(size, Image.Resampling.BICUBIC)
            pictures[tile.texture] = whole
        plain, made = both(tile)
        part = 1 if tile.flat else tile.strength
        part = part if strength is None else strength
        done = np.clip(plain + part * (made - plain), 0, 255).round()
        done = Image.fromarray(done.astype(np.uint8))
        corner = (tile.left * TIMES, tile.top * TIMES)
        pictures[tile.texture].paste(done, corner)
    TEXTURES.mkdir(parents=True, exist_ok=True)
    for name, picture in pictures.items():
        picture.save(TEXTURES / name)
    print(len(pictures), "textures in", TEXTURES)


def sheet(tiles, file):
    """The original's tiles above, the AI's below."""
    side, room = 330, 6
    across = min(len(tiles), 7)
    down = (len(tiles) + across - 1) // across
    size = (across * (side + room), 2 * down * (side + room))
    picture = Image.new("RGB", size)
    for i, tile in enumerate(tiles):
        x, y = i % across * (side + room), i // across * 2 * (side + room)
        for part in (cut(tile), Image.open(raw(tile)).convert("RGB")):
            part = part.resize((side, side), Image.Resampling.LANCZOS)
            picture.paste(part, (x, y))
            y += side + room
    picture.save(file)


def main():
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    steps = ["all", "send", "check", "put", "skies", "sheet"]
    parser.add_argument("step", nargs="?", default="all", choices=steps)
    parser.add_argument("tiles", nargs="*", help="only these (tiles.py)")
    parser.add_argument("--model", default="gpt-6-luna", help="Codex's")
    parser.add_argument(
        "--most",
        type=float,
        help="send no more once this percent of the allowance is used, as seen"
        " before every six pictures",
    )
    parser.add_argument(
        "--strength", type=float, help="0 to 1 for all, in place of tiles.py's"
    )
    parser.add_argument(
        "--out", default=RAW.parent / "sheet.png", help="the sheet's file"
    )
    options = parser.parse_args()

    if not ORIGINALS.is_dir():
        sys.exit("enlarge: build the game first (docs/dev.md)")
    sends = options.step in ("all", "send", "skies")
    if sends and not shutil.which("codex"):
        sys.exit("enlarge: install OpenAI's Codex CLI and sign in first")
    unknown = set(options.tiles) - {tile.name for tile in TILES}
    if unknown:
        sys.exit(f"enlarge: no such tile: {', '.join(sorted(unknown))}")
    tiles = [t for t in TILES if not options.tiles or t.name in options.tiles]

    if options.step in ("all", "send"):
        codex.send_all(tiles, options.model, options.most)
    missing = [tile.name for tile in tiles if not raw(tile).exists()]
    if missing:
        print("not made yet:", *missing)
    tiles = [tile for tile in tiles if raw(tile).exists()]
    if options.step in ("all", "check"):
        with ProcessPoolExecutor() as pool:
            print(*pool.map(check, (t for t in tiles if not t.same)), sep="\n")
    if options.step in ("all", "put"):
        put(tiles, options.strength)
    # Last, for they are made from the skies' own enlarged textures.
    if options.step in ("all", "skies"):
        skies.close(options.model, options.most)
    if options.step == "sheet":
        sheet(tiles, options.out)


if __name__ == "__main__":
    main()
