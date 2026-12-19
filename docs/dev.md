# Development

## Your copy of the game

Put your copy of the installer at `originals/acespeeder.exe`. The folder is git-ignored; nothing in it is ever committed.

## Looking at the game's files

To study the original, unpack the installer into the git-ignored `extracted/` folder with [cabextract](https://www.cabextract.org.uk/) (`brew install cabextract`):

```sh
cabextract -d extracted/acespeeder originals/acespeeder.exe
```

It prints `can't find package.cab`, which is harmless (see `docs/formats.md`). The game's build reads the installer with our own extractor (below); cabextract is only for this.

## The player's build

`./build.sh` makes the whole game on a Mac: it compiles the release build, runs the extractor on `originals/acespeeder.exe` (or the installer you name) and leaves the program and its data in `build/AceSpeeder/`. It then offers Arial Black, the font of the game's text: it uses `originals/arialb32.exe`, the file given with `--font`, or a download of Microsoft's package, shows its license and adds the font only if you type `yes`.

## The game's data

`ace_extract` (`src/assets/extractor`) turns the installer into the data folder the game reads: models, textures, replays, sounds and music as they are in the installer, plus the courses and the on-screen texts as text files. The game looks for `data/` next to the program and stops with a message when the folder is missing, unfinished, from another installer or of another version. Raise `DataFolder::VERSION` whenever the extractor writes something differently.

For a development build, make the folder once:

```sh
cmake --build --preset dev --target data
```

The iOS app does not carry the data yet, so for now it only shows that message and stops, on a device and in the simulator.

## Looking at models and courses

`ace_viewer` is a development program that shows the game's models and courses; it is not part of the player's build. It needs the data folder above.

```sh
build/dev/ace_viewer                  # the models, one at a time
build/dev/ace_viewer 1-1              # a course
build/dev/ace_viewer 1-1 --along 2.5 --picture view.png
```

In the window, left and right go to the next model or course, M and C switch between models and courses, and dragging turns the view. In a course, F follows the road or stops, W, A, S, D, Q and E fly, and Shift flies faster. `--picture` writes a picture without opening a window; `--help` lists the rest, such as the exact camera and machine for a comparison with the original.

## Playing what there is

The game runs from the opening through the menu to a race and back. The screens show their models but not yet their words and flat pictures: the window's title says which page is open and what is chosen. The opening lasts 46 seconds; from its third second on, Enter skips to its last 7. Enter on the title opens the menu. There left and right turn to the next choice, also while held, Enter goes on and Backspace goes back; in the settings up and down pick the row and left and right change it. The settings are kept, but do nothing yet. A race starts with the fly-by: for about 9 seconds the camera comes down to your machine while all eight drive themselves, and the keys do nothing, until yours crosses the line. Then Enter, Space or X pushes your machine (there is no brake) and left and right steer, among seven others that drive themselves and bump into you; the window's title shows the time left, the lap, your place and your power. Backspace pauses the race (in a replay Enter does too): left and right choose between going on and leaving, and Enter or Backspace takes the choice. The race fails when the time is out, the power is gone or the machine has fallen off the course; in Racing it is then run again, five times at most before the game over. After the last lap your machine drives itself under the results, which Enter moves on, and Racing goes on to the stage's next course; after the sixth the stage gets its rank and the next stage opens. Before that, Racing and Practice ask whether to save the race: Save Replay is chosen, left and right change it, and left alone for 10 seconds it saves. Replay in the menu then plays the course's race back, your own if you saved one, else the shipped one; during it only Enter and Backspace do something. F1 to F4 pick how far behind your machine the camera is; a replay picks its own views. Left alone, the title shows a course demo, and every other time a replay; Enter ends the demo. Racing and Practice offer only the stages that are open; the save that keeps them, with the best times, is `savedata.dat` in `~/Library/Application Support/nivaldomcj/AceSpeeder/` on a Mac, in the original's layout: delete it to start afresh. The replays you save are beside it, as `replay_1_1.dat` and so on: delete one to see the shipped one again.

## The same game on every platform

`scripts/compare-builds.sh` plays the same games in the development build and in an optimized build for Intel Macs, which Rosetta runs, and compares fingerprints of every tick. `scripts/check.sh` runs it on a Mac with an Apple processor and Rosetta.

## Shaders

The shaders are in `src/render/shaders`, in HLSL. After changing one, run `scripts/shaders.sh` and commit `src/render/Shaders.inc`, which it makes; `scripts/check.sh` fails if you forget. It needs two tools that nothing else does: `brew install glslang spirv-cross`.

To see the Vulkan version on a Mac (`brew install molten-vk vulkan-loader`):

```sh
SDL_GPU_DRIVER=vulkan SDL_VULKAN_LIBRARY=/opt/homebrew/lib/libvulkan.dylib \
  VK_ICD_FILENAMES=/opt/homebrew/opt/molten-vk/etc/vulkan/icd.d/MoltenVK_icd.json \
  build/dev/ace_viewer 1-1
```

## Setup

You need macOS with the latest Xcode, CMake, Ninja and [uv](https://docs.astral.sh/uv/). Then, once per clone:

```sh
scripts/setup.sh
```

It installs the pinned development tools into `.venv` (versions in `pyproject.toml` and `uv.lock`: clang-format, clang-tidy, ruff, rumdl, shellcheck, shfmt) and the git hook.

## Checks

`scripts/check.sh` runs every check; a task is done only when it passes. `scripts/check.sh --lint` runs only the game-file guard, the formatters and the linters, on every file. `scripts/check.sh --staged` does the same on the staged files only; the pre-commit hook runs it, so a commit with game material or badly formatted files is refused. It also refuses a staged file that has unstaged edits on top, so what was checked is what gets committed.

To format files in place: `.venv/bin/clang-format -i <files>`, `.venv/bin/shfmt -w <files>`, `.venv/bin/ruff format`.

## Build and run

CMake presets (`CMakePresets.json`); every build folder is under `build/`.

| Preset | What it builds |
|---|---|
| `dev` | macOS debug build, warnings as errors; the game is `build/dev/acespeeder` |
| `asan` | the same with AddressSanitizer and UBSan |
| `release` | optimized build, no tests |
| `x86` | only the simulation's tests, optimized, for Intel Macs |
| `ios` | an Xcode project for iPhone and iPad, `build/ios/AceSpeeder.xcodeproj` |

```sh
cmake --preset dev && cmake --build --preset dev
build/dev/acespeeder
ctest --preset dev
```

For iOS, `cmake --preset ios`, then `cmake --build --preset ios-simulator` or `--preset ios-device` (unsigned: it only checks that the code builds). The simulator cannot run the game: SDL's Metal renderer needs a GPU of Apple's "Apple3" family or newer (iPhone 6s and later), which the simulator does not report.

To run on your iPhone or iPad, give CMake your Apple team ID (Xcode, Settings, Accounts) in a `CMakeUserPresets.json` at the repository root. The file is git-ignored, so the ID never enters the repository:

```json
{
  "version": 8,
  "configurePresets": [
    {
      "name": "ios-mine",
      "inherits": "ios",
      "cacheVariables": { "ACE_DEVELOPMENT_TEAM": "YOUR_TEAM_ID" }
    }
  ]
}
```

Then `cmake --preset ios-mine`, open `build/ios-mine/AceSpeeder.xcodeproj`, pick your device and run. Don't choose the team in Xcode itself: CMake rewrites the project and would drop it.

Tests that need your copy of the game, or our local notes taken from it, are skipped when those files are not there.

CMake downloads SDL3 and Catch2 once, pinned to a release and its SHA-256 (`cmake/Dependencies.cmake`), into `.cache/downloads`; every build folder reuses them, and builds work offline after that.
