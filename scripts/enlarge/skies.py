"""The clouds straight above, which the original doesn't have: its sky is
closed with one flat color, or with black."""

import itertools
import re
import tempfile
from dataclasses import dataclass

import numpy as np
from codex import make, may_send
from pictures import ORIGINALS, RAW, TEXTURES
from PIL import Image

MODELS = ORIGINALS.parent / "models"
# The sky from above, as far out as it is wide where its clouds are whole all
# around. The game lays the picture on it the same way (SkyTop.cpp).
REACH = 0.9
SIDE = 2048
FOOT = 4 / 256
# As far out as the AI sees it, with enough of the clouds around the middle.
SENT_REACH = 0.72
SENT_SIDE = 1024
# The rows of a sky's picture, of 256, between which its clouds go over into
# the flat color, and those between which the AI's take over.
FLAT = (214, 240)
OVER = (196, 226)


@dataclass(frozen=True)
class Top:
    name: str
    sky: str
    what: str

    @property
    def raw(self):
        return RAW / f"{self.name}.png"


# The night's is as black up there as it should be.
TOPS = [
    Top("skytop1", "sky1", "a bright sunset sky with grey and pink clouds"),
    Top("skytop3", "sky3", "a dark stormy evening sky, yellow light on it"),
]

PROMPT = """\
The attached image, input.png, is the sky of a racing game seen when looking \
straight up: {what}. Its middle is unfinished: there is only a flat, empty \
area with five sides. Finish the picture with your built-in image_gen tool, as \
an edit of the attached image.
Use case: precise-object-edit
Asset type: game texture
Primary request: paint natural clouds into the empty middle that continue the \
clouds around it, in the same style, colors, brightness and grain, so that \
nobody can tell where the empty area was. Let the shapes at its edge run on \
into the middle and lose themselves there; vary them, with no ring, no star, \
no swirl, no symmetry and no single bright spot in the center.
Constraints: keep everything outside the empty area exactly as it is, at the \
same place and size; same framing, no zoom, no crop, no border, no sun, no \
objects, no text; square, 1024x1024.
Call the tool once, then finish. Do not use a script, a filter or any other \
program to make the picture. Do not read any other file.
"""


def numbers(text):
    return [float(number) for number in re.findall(r"-?\d+\.\d+", text)]


def triangles(name):
    """The sky's triangles, each the places and the texture's places of its
    corners. Both have 1 for the sky's radius and the texture's size."""
    text = (MODELS / f"{name}.x").read_text("latin1")
    text = re.sub(r"template.*?\}", "", text, flags=re.DOTALL)
    mesh = text[text.index("Mesh") : text.index("MeshMaterialList")]
    places = np.array(numbers(mesh)).reshape(-1, 3)
    uv = re.search(r"MeshTextureCoords\s*\{\s*\d+\s*;(.*?)\}", text, re.DOTALL)
    uv = np.array(numbers(uv[1])).reshape(-1, 2)
    for face in re.findall(r"^\s*\d+\s*;([\d ,]+);[,;]", mesh, re.MULTILINE):
        corners = [int(corner) for corner in face.split(",")]
        for second, third in itertools.pairwise(corners[1:]):
            chosen = [corners[0], second, third]
            yield places[chosen], uv[chosen]


def sample(picture, u, v):
    """The picture's colors there, with its sides going round."""
    high, wide = picture.shape[:2]
    x, y = u * wide - 0.5, np.clip(v * high - 0.5, 0, high - 1)
    left, top = np.floor(x).astype(int), np.floor(y).astype(int)
    right = (x - left)[:, None]
    down = (y - top)[:, None]
    below = np.minimum(top + 1, high - 1)
    first, second = left % wide, (left + 1) % wide
    upper = picture[top, first] * (1 - right) + picture[top, second] * right
    lower = picture[below, first] * (1 - right) + picture[below, second] * right
    return upper * (1 - down) + lower * down


def from_above(name, picture, reach, side):
    """The sky with this picture on it, from high above: x to the right, z
    down, each from -reach to reach. Its own height there comes with it."""
    line = ((np.arange(side) + 0.5) / side * 2 - 1) * reach
    x, z = (part.ravel() for part in np.meshgrid(line, line))
    seen = np.zeros((side * side, 3))
    row = np.full(side * side, np.nan)
    for places, uv in triangles(name):
        a, b, c = places[:, [0, 2]]
        area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(area) < 1e-9:
            continue
        s = ((x - a[0]) * (c[1] - a[1]) - (z - a[1]) * (c[0] - a[0])) / area
        t = ((b[0] - a[0]) * (z - a[1]) - (b[1] - a[1]) * (x - a[0])) / area
        inside = (s >= -1e-6) & (t >= -1e-6) & (s + t <= 1 + 1e-6)
        s, t = s[inside, None], t[inside, None]
        u, v = ((1 - s - t) * uv[0] + s * uv[1] + t * uv[2]).T
        # The game's models count v from the picture's last row, and its sky
        # begins a little inside the picture (DrawnCourse.cpp).
        v = FOOT + (1 - FOOT) * (1 - v)
        seen[inside] = sample(picture, u, v)
        row[inside] = v
    return seen.reshape(side, side, 3), row.reshape(side, side)


def enlarged(name):
    return np.asarray(
        Image.open(TEXTURES / f"{name}.bmp").convert("RGB"), float
    )


def smooth(row, between):
    first, last = between
    way = np.clip((row - first / 256) / ((last - first) / 256), 0, 1)
    # What the sky doesn't reach from above is beyond its foot.
    way = np.nan_to_num(way)[:, :, None]
    return way * way * (3 - 2 * way)


def to_send(top):
    """What the AI gets: the middle flat, in the clouds' mean color."""
    picture = enlarged(top.sky)
    seen, row = from_above(top.sky, picture, SENT_REACH, SENT_SIDE)
    high = len(picture)
    clouds = picture[high * 176 // 256 : high * 228 // 256].mean((0, 1))
    seen += smooth(row, FLAT) * (clouds - seen)
    return Image.fromarray(seen.clip(0, 255).round().astype(np.uint8))


def put(top):
    """The sky from above with the AI's middle, in the colors that the clouds
    around it have."""
    seen, row = from_above(top.sky, enlarged(top.sky), REACH, SIDE)
    made = Image.open(top.raw).convert("RGB")
    side = round(SIDE * SENT_REACH / REACH)
    made = made.resize((side, side), Image.Resampling.LANCZOS)
    edge = (SIDE - side) // 2
    inside = slice(edge, edge + side)
    made = np.asarray(made, float)
    over = smooth(row, OVER)[inside, inside]
    # How far the AI's clouds are off where the original's are still there.
    known = (over == 0) & ~np.isnan(row[inside, inside])[:, :, None]
    off = (seen[inside, inside] - made) * known
    made = made + off.sum((0, 1)) / known.sum((0, 1))
    seen[inside, inside] += over * (made - seen[inside, inside])
    done = Image.fromarray(seen.clip(0, 255).round().astype(np.uint8))
    done.save(TEXTURES / f"{top.name}.bmp")


def close(model, most):
    """Makes the pictures for what is above in each sky; the AI's part only
    where it isn't there yet."""
    with tempfile.TemporaryDirectory() as folder:
        for top in TOPS:
            if not (TEXTURES / f"{top.sky}.bmp").exists():
                print(f"{top.name}: needs {top.sky} enlarged first")
                continue
            if not top.raw.exists() and may_send(most):
                prompt = PROMPT.format(what=top.what)
                sent = to_send(top)
                print(make(top.name, sent, prompt, top.raw, model, folder))
            if top.raw.exists():
                put(top)
                print(f"{top.name}: in {TEXTURES}")
            else:
                print(f"{top.name}: not made yet")
