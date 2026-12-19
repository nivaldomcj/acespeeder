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

`./build.sh` makes the whole game on a Mac: it compiles the release build, runs the extractor on `originals/acespeeder.exe` (or the installer you name) and leaves the program and its data in `build/AceSpeeder/`. It then offers Arial Black, the font of the game's text: it uses `originals/arialb32.exe`, the file given with `--font`, or a download of Microsoft's package, shows its license and adds the font only if you type `yes`. Last it adds the sound bank that plays the music: the file given with `--bank`, or the Mac's own, or else a free one it downloads, and it says which.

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

The game runs from the opening through the menu to a race and back, with everything the original shows and sounds like. While it loads it shows the original's start message for a second.

In the menu, left and right turn to the next choice, also while held, Enter goes on and Backspace goes back; in the settings up and down pick the row and left and right change it. The graphic setting works from the next race on and the screen size, which is the window's, from the next start on; the sound setting is heard at once. Enter skips the opening from its third second on.

A race starts with the fly-by, about 9 seconds in which the keys do nothing. Then Enter, Space or X pushes your machine (there is no brake) and left and right steer. Backspace pauses (in a replay Enter does too). F1 to F4 pick how far behind your machine the camera is; a replay picks its own views.

A gamepad works too, plugged in at any time: the left stick or the directional pad, A, X, the right shoulder or the right trigger to push, B, Y, the left shoulder or Back to go back. Start pauses a race and goes on everywhere else.

Alt and Enter, or F11, go into fullscreen and back, and so do a Mac's own ways. The game starts as it was last left: `window.txt` beside the save keeps that. The picture always has the original's shape, with black beside it where the window is wider or higher. While the window can't be seen at all, the game and its sound wait; while another window has the focus, only the sound effects go quiet.

Racing and Practice offer only the stages that are open. The save that keeps them, with the best times, is `savedata.dat` in `~/Library/Application Support/nivaldomcj/AceSpeeder/` on a Mac, in the original's layout: delete it to start afresh. The replays you save are beside it, as `replay_1_1.dat` and so on: delete one to see the shipped one again.

The music needs a sound bank in `data/bank`, `bank.dls` or `bank.sf2`; the `data` target puts the Mac's own there, and `ace_extract --bank <file> <folder>` any other. Without one the game has no music and says so in its log. The banks that come with macOS and Windows are Roland's and not ours to pass on: like the game's files they stay out of the repository.

The words are drawn with the font in `data/fonts`, or without it, as in a development build, with the system's own Arial Black; a system that has none can't run the game without the font.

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
