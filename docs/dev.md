# Development

## Your copy of the game

Put your copy of the installer at `originals/acespeeder.exe`. The folder is git-ignored; nothing in it is ever committed.

## Looking at the game's files

To study the original, unpack the installer into the git-ignored `extracted/` folder with [cabextract](https://www.cabextract.org.uk/) (`brew install cabextract`):

```sh
cabextract -d extracted/acespeeder originals/acespeeder.exe
```

It prints `can't find package.cab`, which is harmless (see `docs/formats.md`). The game's own build will read the installer with our own extractor; cabextract is only for this.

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
| `ios` | an Xcode project for iPhone and iPad, `build/ios/AceSpeeder.xcodeproj` |

```sh
cmake --preset dev && cmake --build --preset dev
build/dev/acespeeder
ctest --preset dev
```

For iOS, `cmake --preset ios`, then `cmake --build --preset ios-simulator` or `--preset ios-device` (unsigned: it only checks that the code builds). The simulator cannot run the game: SDL's Metal renderer needs a GPU of Apple's "Apple3" family or newer (iPhone 6s and later), which the simulator does not report, so the app shows that error and stops.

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

CMake downloads SDL3 and Catch2 once, pinned to a release and its SHA-256 (`cmake/Dependencies.cmake`), into `.cache/downloads`; every build folder reuses them, and builds work offline after that.
