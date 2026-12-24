"""OpenAI's Codex, whose picture tool enlarges the tiles."""

import json
import os
import pathlib
import re
import shutil
import subprocess
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor

from pictures import cut, raw
from PIL import Image, ImageFilter

HOME = pathlib.Path(os.environ.get("CODEX_HOME", "~/.codex")).expanduser()
AT_ONCE = 6  # and between two looks at the allowance

PROMPT = """\
The attached image, input.png, is a small game texture ({what}) that was \
enlarged and is therefore blurry. Make a super-resolution version of it with \
your built-in image_gen tool, as an edit of the attached image.
Use case: precise-object-edit
Asset type: game texture
Primary request: the same picture, only sharper: restore crisp fine detail of \
the surface at this resolution.
Constraints: keep every shape, line, bump, crack, spot and edge at exactly the \
same place and size; keep the colors, brightness and contrast exactly; same \
framing, no zoom, no crop, no border, no vignette, no new objects, no new \
text; square, 1024x1024.
{painted}Call the tool once, then finish. Do not use a script, a filter or any \
other program to make the picture. Do not read any other file.
"""
PAINTED = """\
The staircase steps on the outlines of the painted shapes are only pixels of \
the small original: redraw those outlines as clean, smooth edges with sharp \
corners. No zigzag, no steps. The shapes keep their exact place, size, color \
and orientation.
"""


def used():
    """The percent of the plan's allowance used so far, None if not known.

    Asking costs nothing. A plan can have two allowances, one for some hours
    and one for the week: the longer one counts.
    """
    server = subprocess.Popen(
        ["codex", "app-server"],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
        text=True,
    )
    lines = []
    reader = threading.Thread(target=lambda: lines.extend(server.stdout))
    reader.start()

    def say(**message):
        server.stdin.write(json.dumps(message) + "\n")
        server.stdin.flush()

    client = {"name": "enlarge", "title": "enlarge", "version": "1"}
    try:
        say(id=0, method="initialize", params={"clientInfo": client})
        time.sleep(1)
        say(method="initialized")
        say(id=1, method="account/rateLimits/read")
        time.sleep(4)
    except BrokenPipeError:
        pass
    server.terminate()
    reader.join()
    for line in lines:
        answer = json.loads(line)
        if answer.get("id") == 1:
            limits = answer.get("result", {}).get("rateLimits") or {}
            windows = [limits.get("primary"), limits.get("secondary")]
            windows = [window for window in windows if window]
            if windows:
                longest = max(
                    windows, key=lambda w: w.get("windowDurationMins") or 0
                )
                return longest.get("usedPercent")
    return None


def may_send(most):
    """Whether there is allowance left up to this percent; none is no limit."""
    now = used()
    print("used of the plan's allowance:", now, "%")
    return most is None or (now is not None and now < most)


def make(name, picture, prompt, to, model, folder):
    """Has one picture made from another; says how it went.

    Codex sees a folder outside the repository with that one picture in it.
    The result is taken from where it keeps its pictures.
    """
    here = pathlib.Path(folder) / name
    here.mkdir()
    picture.save(here / "input.png")
    command = ["codex", "exec", "--skip-git-repo-check", "-C", str(here)]
    command += ["-s", "read-only", "-c", "model_reasoning_effort=low"]
    command += ["-m", model, "-i", str(here / "input.png"), "-"]
    run = subprocess.run(
        command,
        input=prompt,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        check=False,
    )
    session = re.search(r"^session id: (\S+)", run.stdout, re.MULTILINE)
    made = []
    if session:
        made = (HOME / "generated_images" / session[1]).glob("*.png")
        made = sorted(made, key=lambda file: file.stat().st_mtime)
    if not made:
        said = run.stdout.strip().splitlines() or ["nothing"]
        return f"{name}: no picture, Codex said: {said[-1][:200]}"
    to.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(made[-1], to)
    return f"{name}: made"


def send(tile, model, folder):
    """Has one tile made."""
    picture = cut(tile)
    pixel = 1024 / picture.width
    picture = picture.resize((1024, 1024), Image.Resampling.LANCZOS)
    picture = picture.filter(ImageFilter.GaussianBlur(tile.soft * pixel))
    painted = PAINTED if tile.painted else ""
    prompt = PROMPT.format(what=tile.what, painted=painted)
    return make(tile.name, picture, prompt, raw(tile), model, folder)


def send_all(tiles, model, most):
    """Has the tiles made that aren't there yet, up to a used allowance."""
    left = [tile for tile in tiles if not tile.same and not raw(tile).exists()]
    print(len(left), "tiles to be made")
    with tempfile.TemporaryDirectory() as folder:
        while left:
            if not may_send(most):
                print("stopped:", len(left), "tiles left")
                return
            with ThreadPoolExecutor(AT_ONCE) as pool:
                sent = left[:AT_ONCE]
                for said in pool.map(lambda t: send(t, model, folder), sent):
                    print(said, flush=True)
            left = left[AT_ONCE:]
