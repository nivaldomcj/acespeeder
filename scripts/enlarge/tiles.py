"""What is enlarged: the textures of the player's copy, tile by tile."""

from dataclasses import dataclass, field

TIMES = 4  # as large as the original

# How much of the AI's detail a texture gets, from 0, the plain enlargement,
# to 1: sharp letters and skies, but a calm road, which would flicker at speed
# and look like another game.
STRENGTH = 0.85
CALM = 0.7

# How the room round a tile is filled: where the texture repeats, and where
# it ends.
WRAP, EDGE = "wrap", "edge"


@dataclass(frozen=True)
class Tile:
    name: str
    size: int
    what: str  # it shows, for the AI
    file: str = ""  # its name, unless the tile has another
    left: int = 0
    top: int = 0
    room: int = 32
    across: str = WRAP
    down: str = WRAP
    # Has painted shapes, whose pixel steps the AI would copy.
    painted: bool = field(default=False, kw_only=True)
    strength: float = field(default=STRENGTH, kw_only=True)
    # Has a few even tones only: the AI's picture is taken as it is, as giving
    # the original's colors back leaves a haze round letters.
    flat: bool = field(default=False, kw_only=True)
    # So many of the original's pixels the AI's copy is blurred by, where it
    # would keep the steps whatever it is told.
    soft: float = field(default=0, kw_only=True)
    # The tile with the same surface, which is sent in its place.
    same: str = field(default="", kw_only=True)

    @property
    def texture(self) -> str:
        return f"{self.file or self.name}.bmp"

    @property
    def sent(self) -> str:
        return self.same or self.name


def ended(name, size, room, what, **more):
    """A texture that ends at its sides."""
    return Tile(name, size, what, room=room, across=EDGE, down=EDGE, **more)


def road(sheet, number, what, **more):
    """A surface of a road's sheet: eight small ones, then two floors."""
    if number < 8:
        size, left, top = 64, number % 4 * 64, number // 4 * 64
    else:
        size, left, top = 128, (number - 8) * 128, 128
        more["strength"] = CALM
    # These four are the same on every sheet.
    if sheet > 1 and number in (0, 3, 4, 7):
        more["same"] = f"road1-{number}"
    return Tile(
        f"road{sheet}-{number}",
        size,
        what,
        file=f"course{sheet}",
        left=left,
        top=top,
        room=size // 4,
        across=EDGE,
        **more,
    )


def machine(number, size, what, **more):
    what = f"the paint of a small racing machine: {what}"
    return ended(f"machine{number}", size, 8, what, **more)


def digit(number, strokes):
    what = (
        f"the digit {number} in a bold, slanted technical type on plain white,"
        f" mirrored top to bottom: {strokes}, all in even tones with straight"
        " edges, without any pattern or outline"
    )
    return ended(
        f"board{number}", 32, 8, what, painted=True, flat=True, soft=0.9
    )


LEVEL = (
    "solid black upright strokes and solid light grey level strokes with"
    " slanted ends"
)
PLATE = "a riveted grey metal plate with three {} letter shapes on their side"
FLOOR = "a race track floor of pitted {}"

TILES = [
    *(
        tile
        for sheet in (1, 2, 3)
        for tile in (
            road(sheet, 0, "a dark metal floor panel, a fine blue grid in it"),
            road(sheet, 3, "an olive metal wall, a round glowing green lamp"),
            road(sheet, 4, "grey metal engraved like a circuit board"),
            road(sheet, 7, "a plain olive rough metal wall"),
        )
    ),
    road(
        1, 1, "brown worn arrow shapes painted on grey concrete", painted=True
    ),
    road(1, 2, "glowing bright blue shapes on black, an energy pad"),
    road(1, 5, "glowing red, yellow and green shapes, an energy pad"),
    road(1, 6, PLATE.format("dark blue"), painted=True),
    road(1, 8, FLOOR.format("sandy concrete, yellow-brown at its sides")),
    road(1, 9, FLOOR.format("purple-grey concrete, yellow-brown at its sides")),
    road(2, 1, "dark violet rounded shapes on grey concrete", painted=True),
    road(2, 2, "glowing yellow, orange and black slanted stripes"),
    road(2, 5, "glowing yellow, red and green shapes, an energy pad"),
    road(2, 6, PLATE.format("dark green"), painted=True),
    road(
        2, 8, FLOOR.format("grey-olive concrete, a violet strip at its sides")
    ),
    road(2, 9, FLOOR.format("purple concrete, a violet strip at its sides")),
    road(3, 1, "orange-brown arrow shapes on grey concrete", painted=True),
    road(3, 2, "glowing yellow shapes on black, an energy pad"),
    road(3, 5, "glowing cyan, green and black shapes, an energy pad"),
    road(3, 6, PLATE.format("dark red"), painted=True),
    road(3, 8, FLOOR.format("grey-green concrete")),
    road(3, 9, FLOOR.format("blue-grey concrete")),
    Tile("sky1", 256, "a sunset sky with clouds, black at the top", down=EDGE),
    Tile(
        "sky2",
        256,
        "a big city at night with orange lights, upside down, hanging from the"
        " top edge, and a plain dark blue sky below it",
        down=EDGE,
        painted=True,
    ),
    Tile(
        "sky3",
        256,
        "a dark stormy evening sky with yellow light behind the clouds, the"
        " same mirrored left and right",
        down=EDGE,
    ),
    Tile("ground1", 128, "rough purple-grey ground from above", strength=CALM),
    Tile("ground2", 128, "rough dark brown earth from above", strength=CALM),
    Tile("ground3", 128, "rough dark green ground from above", strength=CALM),
    Tile("build11", 128, "a dark grey cracked stone wall"),
    Tile("build12", 128, "dark blue window bands between grey concrete bands"),
    Tile(
        "build21",
        128,
        "the brown stone front of a tower with upright ribs and one row of"
        " small dark windows",
    ),
    Tile("build31", 128, "a dark grey rough stone wall"),
    Tile("build32", 128, "level ochre bands between dark grey concrete bands"),
    Tile("build41", 128, "level dark red bands, each fading into black"),
    Tile("build42", 128, "a dark grey rough stone wall"),
    Tile("build51", 128, "a dark violet-grey rough stone wall"),
    Tile("build52", 128, "level dark green bands between black bands"),
    Tile("gate1", 128, "rusty blue-black metal with pale blue patches"),
    Tile("gate2", 128, "a wall of small dark tiles in blue, green and ochre"),
    Tile("gate3", 128, "a dark grey metal surface with worn pale patches"),
    Tile("tunnel", 256, "a dark metal wall with peeling green paint"),
    Tile("titbar", 128, "grainy grey metal"),
    ended(
        "title",
        256,
        16,
        "a grainy grey plate with three black letter shapes with a white"
        " outline, upside down",
        painted=True,
    ),
    ended(
        "jboard",
        256,
        16,
        "sixteen square lamps with yellow glowing rims, with black signs and"
        " two arrows on them, some dark",
        painted=True,
    ),
    machine(
        11,
        128,
        "red with blue wings, green and violet stripes and a black cockpit,"
        " seen from above",
    ),
    machine(
        21,
        128,
        "blue into cyan, a black wedge between grey lines",
        painted=True,
    ),
    machine(22, 64, "violet-grey fading into silver"),
    machine(23, 64, "dark blue fading into cyan"),
    machine(
        31,
        128,
        "orange with a yellow nose, red flame shapes and a black cockpit, seen"
        " from above",
        painted=True,
    ),
    machine(32, 64, "a dark red strip between dark grey metal ribs"),
    machine(33, 32, "pale grey-green with a fine crack"),
    machine(41, 64, "dark blue, two silver arrows pointing down", painted=True),
    machine(42, 32, "bright cyan"),
    machine(43, 32, "dark blue with two silver stripes", painted=True),
    machine(44, 128, "dark blue with two silver blades", painted=True),
    machine(
        51,
        128,
        "green with red and orange lightning shapes and a black cockpit, seen"
        " from above",
        painted=True,
    ),
    machine(52, 32, "dark green"),
    machine(53, 32, "yellow fading into red"),
    machine(
        61,
        128,
        "dark grey with cyan and white lines and a bright green window, seen"
        " from above",
        painted=True,
    ),
    machine(62, 32, "grey"),
    machine(
        71,
        128,
        "violet-blue with pale blue arrow shapes and a black shield shape,"
        " seen from above",
        painted=True,
    ),
    machine(72, 32, "pale blue"),
    machine(
        73,
        64,
        "rough grey metal, a red lamp bar in a black frame",
        painted=True,
    ),
    machine(81, 64, "dark rough metal with yellow stripes", painted=True),
    machine(82, 32, "light green"),
    machine(
        83, 64, "light grey metal over black, parted by a flat V", painted=True
    ),
    machine(
        84, 64, "light grey metal over black, parted by a flat V", painted=True
    ),
    machine(
        85, 64, "light grey metal beside black, two yellow bars", painted=True
    ),
    # The menu's, the opening's and the closing's.
    ended(
        "door",
        256,
        32,
        "a grey metal bulkhead of many small riveted plates, pipes and slots",
    ),
    Tile(
        "board",
        64,
        "a wall of dark blue-grey bricks with light mortar lines",
        room=16,
    ),
    digit(1, "one solid black upright stroke with a short slanted foot"),
    digit(
        2,
        "two solid black upright strokes, joined by a straight black slanting"
        " stroke, and solid light grey level strokes with slanted ends",
    ),
    digit(3, LEVEL),
    digit(
        4,
        "a solid black upright stroke, a solid black level stroke and a solid"
        " dark grey slanting stroke that joins their ends",
    ),
    digit(5, LEVEL),
    digit(6, LEVEL),
    Tile(
        "stage",
        64,
        "a dark blue window with rounded corners behind a light grey square"
        " grid, in a wall of dark blue-grey bricks",
        room=16,
        painted=True,
    ),
    Tile(
        "gro",
        256,
        "rows of soft blue rings on black with soft light between them; each"
        " ring is a broad band of one even medium blue, as broad as a tenth of"
        " the ring, with soft edges, not a thin line, and nothing in it is"
        " lighter",
    ),
    Tile(
        "menuback",
        256,
        "rows of the bright green word AceSpeeder! on black, in thin technical"
        " letters, mirrored top to bottom",
        down=EDGE,
        painted=True,
        flat=True,
        soft=0.9,
    ),
    ended(
        "pro",
        256,
        32,
        "the word Production in tall bold white letters on black, mirrored top"
        " to bottom",
        painted=True,
        flat=True,
    ),
    Tile(
        "wd",
        128,
        "rough, matte, weathered stone in dark olive and brown, with pale teal"
        " patches, thin upright and level lines like a coarse weave, and fine"
        " grit; no shine, no glitter, no pebbles",
        soft=0.8,
        strength=CALM,
    ),
]
