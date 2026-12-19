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

`./build.sh` makes the whole game on a Mac: it compiles the release build and runs the extractor on `originals/acespeeder.exe` (or the installer you name), which leaves the game's data in `build/data` and its icon in `build/AppIcon.icon`. It then offers Arial Black, the font of the game's text: it uses `originals/arialb32.exe`, the file given with `--font`, or a download of Microsoft's package, shows its license and adds the font only if you type `yes`. Next it adds the sound bank that plays the music: the file given with `--bank`, or the Mac's own, or else a free one it downloads, and it says which. Last it puts the program, the data and the icon into an app, `build/AceSpeeder.app`, and signs it, so nothing in the app may change after that.

The icon is the original's own, read from the program in the installer and written as shapes in a light and a dark look. `scripts/fill-app.sh` puts data and icon into an app, the Mac's and the iPhone's alike.

With `--ios` it makes the app for iPhones and iPads instead: Xcode signs it for the team of the Mac's own certificate, or the one given with `--team` (kept in `build/iphone` only), makes each connected device known to that team and installs the game there. The app's ID ends with the team's, because no two teams can share one.

## The game's data

`ace_extract` (`src/assets/extractor`) turns the installer into the data folder the game reads: models, textures, replays, sounds and music as they are in the installer, plus the courses and the on-screen texts as text files. The game looks for `data/` next to the program, or inside its app, and stops with a message when the folder is missing, unfinished, from another installer or of another version. Raise `DataFolder::VERSION` whenever the extractor writes something differently.

For a development build, make the folder once:

```sh
cmake --build --preset dev --target data
```

## Looking at models and courses

`ace_viewer` is a development program that shows the game's models and courses; it is not part of the player's build. It needs the data folder above.

```sh
build/dev/ace_viewer                  # the models, one at a time
build/dev/ace_viewer 1-1              # a course
build/dev/ace_viewer 1-1 --along 2.5 --picture view.png
```

In the window, left and right go to the next model or course, M and C switch between models and courses, and dragging turns the view. In a course, F follows the road or stops, W, A, S, D, Q and E fly, and Shift flies faster. `--picture` writes a picture without opening a window; `--help` lists the rest, such as the exact camera and machine for a comparison with the original.

## Music and words

The music needs a sound bank in `data/bank`, `bank.dls` or `bank.sf2`; the `data` target puts the Mac's own there, and `ace_extract --bank <file> <folder>` any other. Without one the game has no music and says so in its log. The banks that come with macOS and Windows are Roland's and not ours to pass on: like the game's files they stay out of the repository.

The words are drawn with the font in `data/fonts`, or without it, as in a development build, with the system's own Arial Black; a system that has none can't run the game without the font.

## The same game on every platform

`scripts/compare-builds.sh` plays the same games in the development build, in an optimized build for Intel Macs, which Rosetta runs, and in one for the iPhone simulator, and compares fingerprints of every tick. `scripts/check.sh` runs it on a Mac with an Apple processor and Rosetta; it needs an iOS simulator, which Xcode downloads apart (Settings, Components).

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
| `ios` | an Xcode project for iPhone and iPad, `build/ios/AceSpeeder.xcodeproj`; without the player's data, it only checks that the code builds |
| `iphone` | the same for the player, with the data: what `build.sh --ios` builds |
| `simulator` | the game and the simulation's tests for the iPhone and iPad simulator |

```sh
cmake --preset dev && cmake --build --preset dev
build/dev/acespeeder
ctest --preset dev
```

To see the game in the simulator, run `./build.sh` once for its data, then:

```sh
cmake --preset simulator -DACE_FILL_APP=ON && cmake --build --preset simulator
xcrun simctl boot "iPhone 17"
xcrun simctl install booted build/simulator/AceSpeeder.app
xcrun simctl launch booted com.nivaldomcj.acespeeder
```

SDL refuses the simulator's graphics processor, which says it is of an older family than SDL asks for. This preset takes that question out of SDL, for tests only. What the simulator can't tell is how fast a real device draws.

With the `ios` preset, `cmake --build --preset ios-simulator` and `--preset ios-device` (unsigned) build the Xcode project. Its first setup takes about four minutes, because SDL tries out the system with a small Xcode build for each question.

Tests that need your copy of the game, or our local notes taken from it, are skipped when those files are not there.

CMake downloads SDL3 and Catch2 once, pinned to a release and its SHA-256 (`cmake/Dependencies.cmake`), into `.cache/downloads`; every build folder reuses them, and builds work offline after that.
