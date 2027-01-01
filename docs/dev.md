# Development

## Your copy of the game

Put your copy of the installer at `originals/acespeeder.exe`, and the remix's, if you have it, at `originals/acespeederremix.exe`. The folder is git-ignored; nothing in it is ever committed.

## Looking at the game's files

To study the original, unpack the installer into the git-ignored `extracted/` folder with [cabextract](https://www.cabextract.org.uk/) (`brew install cabextract`):

```sh
cabextract -d extracted/acespeeder originals/acespeeder.exe
```

It prints `can't find package.cab`, which is harmless (see `docs/formats.md`). The game's build reads the installer with our own extractor (below); cabextract is only for this.

## The player's build

`./build.sh` makes the whole game on a Mac: it compiles the release build and runs the extractor on `originals/acespeeder.exe` (or the installer you name) and on an `acespeederremix.exe` in the same folder, which leaves the game's data in `build/data` and its icon in `build/AppIcon.icon`. Next it adds the sound bank that plays the music, which CMake has downloaded. Last it puts the program, the data and the icon into an app, `build/AceSpeeder.app`, and signs it, so nothing in the app may change after that.

The icon is the original's own, read from the program in the installer and written as shapes in a light and a dark look. `scripts/build/fill-app.sh` puts data and icon into an app, the Mac's and the iPhone's alike.

With `--ios` it makes the app for iPhones and iPads instead: Xcode signs it for the team of the Mac's own certificate, or the one given with `--team` (kept in `build/iphone` only), makes each connected device known to that team and installs the game there. The app's ID ends with the team's, because no two teams can share one.

With `--android` (`-Android` on Windows) it makes the app for Android instead, `build/AceSpeeder.apk`. `cmake/AndroidTools.cmake` brings Google's compiler (the NDK), the tools that make an app and Android's classes into `.cache/tools/android`, each pinned by its hash, and a Java where the computer has none of version 17 or newer; first the player has to say yes to Google's license, which `cmake/ShowAndroidLicense.cmake` shows as Google has it that day. `cmake/MakeAndroidApp.cmake` then makes the app without Gradle: SDL's Java part and our `GameActivity`, the game as a library, the data and the icon (`ace_extract --icon <folder>/res`). It signs it with the key in `.android/debug.keystore` in the player's home folder, the one every Android developer's computer has, and makes it when it is missing: a device takes a new version only with the same key. `cmake/PutOnPhones.cmake` installs the game on every connected device.

`build.cmd` is the same for Windows: it starts `build.ps1`, which brings CMake, Ninja and the compiler along, each pinned by its hash, into `.cache/tools`, so a PC needs nothing installed. The result is the folder `build/AceSpeeder`. `build.ps1` has to run in the PowerShell 5.1 that comes with Windows and to stay in ASCII, which that one reads without a mark at the start.

On Linux `build.sh` uses the system's own Clang. `scripts/build/linux-packages.sh` names what has to be installed on Debian, Fedora, Arch and their relatives, and `build.sh` shows the one command that installs what is missing; it never asks for a password itself. Where the system's CMake is older than 3.30 it brings a newer one along into `.cache/tools`. The result is the folder `build/AceSpeeder`, with the icon as `AceSpeeder.png` (`ace_extract --icon <name>.png`) and `add-to-menu.sh`, which writes the entry for the desktop's list of programs and takes it out again with `--remove`.

## The game's data

`ace_extract` (`src/assets/extractor`) turns the installer into the data folder the game reads: models, textures, replays, sounds and music as they are in the installer, plus the courses and the on-screen texts as text files. With the remix's installer as well (`ace_extract <acespeeder.exe> <acespeederremix.exe> <folder>`) it adds the remix's courses, `courses/7-1.txt` to `9-4.txt`, and its replays; the manifest says whether they are there.

The game looks for `data/` next to the program, or inside its app, and stops with a message when the folder is missing, unfinished, from another installer or of another version. Raise `DataFolder::VERSION` whenever the extractor writes something differently, comments aside, or the build adds something else that the game needs (it does without the enlarged textures).

For a development build, make the folder once:

```sh
cmake --build --preset dev --target data
```

## The enlarged textures

With Textures in the settings at ENLARGED the game has textures four times as large as the original's, made with AI from the player's own copy of the game. Like the game's files they are never committed; without them the game plays the same, with the original's. A build takes along what lies in `game-files/enlarged/textures` (`scripts/build/enlarged.sh`, and `build.ps1` on Windows) and says how many there are. `game-files` is git-ignored: a folder, or a link to one kept elsewhere.

To make them you need a built game (`build/data`), uv and OpenAI's [Codex CLI](https://github.com/openai/codex), signed in. **This sends the game's textures to OpenAI** and uses some of your plan's allowance: all of them took about 1 % of a week here.

```sh
uv run --group enlarge scripts/enlarge/enlarge.py --most 50
```

It cuts the textures into tiles (`tiles.py` says how, and what each shows) and goes through four steps. Each can also run alone, the first three for some tiles only:

1. `send` has Codex draw each tile sharper.
2. `check` measures how true the results are.
3. `put` puts the textures together.
4. `skies` closes two of the skies. The original's have a flat lid straight above, black in the evening, and there Codex paints clouds that continue those around it (`skies.py`). The game lays them on the sky's upper half (`src/render/course/SkyTop.cpp`).

`--most` sends no more once that percent of the allowance is used; it looks before every six pictures, so a few can go over. No tile is sent twice, so you can stop it and start it again. Then build the game again.

The AI gives another picture every time. `check` marks a tile that moved, changed its colors or looks different; `sheet` puts tiles beside the original's to look at. To have one made again, delete its picture in `game-files/enlarged/raw`; `--model` takes another of Codex's models, which helped with a few that had moved. How much of the AI's detail a texture gets is in `tiles.py` (`strength`) and needs only `put`.

## Looking at models and courses

`ace_viewer` (`tools/viewer`) is a development program that shows the game's models and courses; it is not part of the player's build. It needs the data folder above.

```sh
build/dev/ace_viewer                  # the models, one at a time
build/dev/ace_viewer 1-1              # a course; the remix's are 7-1 to 9-4
build/dev/ace_viewer 1-1 --along 2.5 --picture view.png
```

The panel at the window's left side has all models and courses with a search, and below them what can be changed of the one that is shown: its look (the textures, the sky's light, reflections, glow, shadows and a machine on the road), the place on the course, the time and the camera. Ctrl and a click (Cmd on a Mac) on a slider takes a number typed in. The details count what is drawn and list the textures, with their sizes and whether they are enlarged or missing. "Save picture" writes what the window shows, without the panel, and never over another file. Tab hides the panel.

The viewer starts with the original's look but for the glow, so that window and command line show the same. In a development build the enlarged textures take some seconds when they are first picked.

In the window, left and right go to the next model or course, M and C switch between models and courses, and dragging turns the view. In a course, F follows the road or stops, W, A, S, D, Q and E fly, and Shift flies faster. `--picture` writes a picture without opening a window; `--help` lists the rest, such as the exact camera and machine for a comparison with the original.

The panel is made with [Dear ImGui](https://github.com/ocornut/imgui), which only this program has: CMake fetches it with the tests, not for a player's build. A view (`tools/viewer/views`) knows nothing of ImGui. It hands out its switches, choices and sliders (`Controls.hpp`), which the panel draws and the tests set.

## Music and words

The music plays with GeneralUser GS 2.0.3, a free sound bank. `cmake/Dependencies.cmake` downloads it into `.cache/downloads`, pinned by its hash; the build scripts and the `data` target copy it into the game's data as `bank.sf2`. Without it the game has no music and says so in its log.

`src/sound/music/InstrumentLoudness.cpp` holds how much louder or quieter each instrument of the songs is made, and the test "every instrument of the songs keeps its loudness" (`tests/sound/music/BankSynthTest.cpp`) the level each then has. After a change of the bank's or FluidSynth's version run that test: where it fails, add the difference it shows to the table, and listen.

A new bank goes into `cmake/Dependencies.cmake`, with its address and hash, and its file's name also into `build.sh`, `build.ps1`, `scripts/run/android.sh` and `tests/sound/MusicBank.hpp`; raise `DataFolder::VERSION` with it, or a data folder made before would go on with the old one.

The program carries its two fonts, so every system draws the same: the words in Tektur SemiBold (`render::LoadTekturFont`), the start message in VileR's Px437 IBM VGA 8x16 (`render::LoadVgaFont`). `cmake/Dependencies.cmake` downloads each into `.cache/downloads`, pinned by its hash, and `ace_carry_font` writes it as a table of its bytes into the build folder (`fonts/TekturFont.inc`, `fonts/VgaFont.inc`). A font added later goes the same way, and into `THIRD-PARTY-LICENSES.md`.

## The same game on every platform

`scripts/dev/compare-builds.sh` plays the same games in several builds and compares fingerprints of every tick:

- the development build;
- an optimized build for Intel Macs, which Rosetta runs;
- the one for the iPhone simulator;
- the one for Windows, where there is Wine (`brew install --cask wine-stable`);
- the one for Linux, where Docker runs;
- the one for Android, where there are virtual phones.

`scripts/check.sh` runs it on a Mac with an Apple processor and Rosetta. It needs an iOS simulator, which Xcode downloads apart (Settings, Components).

## Shaders

The shaders are in `src/render/shaders`, in HLSL. After changing one, run `scripts/dev/shaders.sh` and commit `src/render/shaders/Shaders.inc`, which it makes; `scripts/check.sh` fails if you forget. It needs tools that nothing else does: `brew install glslang spirv-cross`, and for Direct3D 12 Microsoft's `dxc`, which it downloads, pinned, and runs in Wine where the system has none (a Mac). SPIRV-Cross can't be asked for its version: with another one than `scripts/dev/shaders.sh` names, change it first, there and in `THIRD-PARTY-LICENSES.md`.

To see the Vulkan version on a Mac (`brew install molten-vk vulkan-loader`):

```sh
DYLD_LIBRARY_PATH=/opt/homebrew/lib SDL_GPU_DRIVER=vulkan \
  SDL_VULKAN_LIBRARY=/opt/homebrew/lib/libvulkan.dylib \
  VK_ICD_FILENAMES=/opt/homebrew/opt/molten-vk/etc/vulkan/icd.d/MoltenVK_icd.json \
  build/dev/ace_viewer 1-1
```

On Windows, `SDL_GPU_DRIVER` is `direct3d12` (the usual) or `vulkan`. On Linux, `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/<driver>.json` leaves one driver to choose, so a PC with two graphics processors can run the tests on each; `SDL_VIDEO_DRIVER=x11` takes X11 instead of Wayland.

## Setup

For all of the checks you need macOS with the latest Xcode, CMake, Ninja and [uv](https://docs.astral.sh/uv/). On Linux, `scripts/check.sh --lint` and the `linux` preset with its tests are enough for a pull request; on Windows, the `windows` preset with its tests ("Build and run" below). Say in it which you ran. Then, once per clone, but not on Windows:

```sh
scripts/setup.sh
```

It installs the pinned development tools into `.venv` (versions in `pyproject.toml` and `uv.lock`: clang-format, clang-tidy, ruff, rumdl, shellcheck, shfmt) and the git hook.

## Scripts

| Where | What |
|---|---|
| `build.sh`, `build.cmd` | the player's build, on a Mac or Linux and on Windows |
| `scripts/setup.sh` | sets up a new clone, once |
| `scripts/check.sh` | every check; `scripts/guard.sh` is its first, the one that keeps game files out of git |
| `scripts/build/` | parts of the player's build: `enlarged.sh`, `fill-app.sh`, `linux-packages.sh`, and `add-to-menu.sh`, which goes along with the game on Linux |
| `scripts/run/` | run a program somewhere else: `wine.sh` in Windows' place, `linux.sh` in a container, `android.sh` on a virtual phone |
| `scripts/dev/` | `shaders.sh` compiles the shaders, `compare-builds.sh` plays the same games in the builds for the other systems and compares them |
| `scripts/enlarge/` | makes the enlarged textures |
| `scripts/hooks/` | the git hook that `setup.sh` installs |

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
| `windows` | the game and all tests for Windows, optimized, warnings as errors; on a Mac or on Windows |
| `windows-release` | the game for the player, without tests: what `build.cmd` builds |
| `linux` | the game and all tests for Linux, optimized, warnings as errors; on Linux, or in its container |
| `linux-release` | the game for the player, without tests: what `build.sh` builds there |
| `android` | the game and all tests for Android, optimized, warnings as errors; the apps are `AceSpeeder.apk` and `AceSpeederTests.apk` |
| `android-release` | the game for the player, without tests: what `build.sh --android` builds |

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

What the simulator can't tell is how fast a real device draws.

For Windows the compiler is Clang too: llvm-mingw, which `cmake/WindowsToolchain.cmake` downloads once for the system that builds. The programs need no DLLs but Windows' own. On Windows, `cmake --preset windows`, `cmake --build --preset windows` and `ctest --preset windows` work as on a Mac, with CMake and Ninja from `.cache/tools`, where `build.cmd` leaves them, or your own. A Mac builds the Windows programs as well, so a change that breaks them shows at once, and runs those that open no window in Wine:

```sh
scripts/run/wine.sh build/windows/ace_game_tests.exe
```

A Mac builds and tests for Linux in a Docker container, which `scripts/run/linux.sh` makes the first time: Ubuntu with the packages a player installs, a graphics processor made of software and a screen nobody sees. It runs any command there, in this same folder:

```sh
scripts/run/linux.sh cmake --preset linux
scripts/run/linux.sh cmake --build --preset linux
scripts/run/linux.sh xvfb-run -a ctest --preset linux
```

On a Linux PC, use the same presets without the container, after installing the packages `build.sh` names. Where the system's CMake is older than 3.30, put the `bin` folder of the one that `build.sh` leaves in `.cache/tools` at the front of `PATH`.

A build with the sanitizers is `cmake --preset linux -B build/asan -DCMAKE_BUILD_TYPE=Debug -DACE_SANITIZE=ON`. Its leak checker also finds what SDL's D-Bus and X11 keep until the end, once each: a file with `leak:SDL_DBus` and `leak:X11_`, given with `LSAN_OPTIONS=suppressions=<file>`, leaves them out.

For Android, run `./build.sh --android` once, which brings the compiler along after your yes to Google's license. `scripts/run/android.sh` starts virtual phones with Android 10, the oldest the game runs on, and 17, the newest, and runs programs, the tests or the game there:

```sh
cmake --preset android && cmake --build --preset android
scripts/run/android.sh run 10 build/android/ace_game_tests
scripts/run/android.sh test 17 build/android/AceSpeederTests.apk
scripts/run/android.sh install 17 build/android/AceSpeeder.apk
```

To play there yourself, start it with `ACE_ANDROID_WINDOW=yes scripts/run/android.sh start 17`.

The virtual Android 17 has a motor that only keeps a list: after a race played by touch, `scripts/run/android.sh adb 17 shell dumpsys vibrator_manager` shows every vibration the game asked for, with its strength. The virtual Android 10 and the iPhone simulator have none, so an iPhone's motor (`src/platform/input/PhoneMotor.mm`) can be tried only on a real one.

A plain program can't draw on Android, so `AceSpeederTests.apk` runs the tests that do as an app.

`ANDROID_HOME` has to name a folder with Google's `emulator`, `platform-tools` and the two system images, `system-images/android-29/default/arm64-v8a` and `system-images/android-37.2/default/arm64-v8a`; Android Studio's SDK Manager gets them, or unpack them there from [Google's list](https://dl.google.com/android/repository/repository2-3.xml) and [its images](https://dl.google.com/android/repository/sys-img/android/sys-img2-3.xml).

On a computer with an Intel or AMD processor they would have to be other images: the game is built for ARM only. The images with 16 KB pages have a license of their own; instead of a phone with such pages, `cmake/MakeAndroidApp.cmake` places the library for them and the linker aligns it.

With the `ios` preset, `cmake --build --preset ios-simulator` and `--preset ios-device` (unsigned) build the Xcode project. Its first setup takes about four minutes, because SDL tries out the system with a small Xcode build for each question.

Tests that need your copy of the game, or our local notes taken from it, are skipped when those files are not there.

CMake downloads SDL3, Catch2 and the other libraries once, pinned to a release and its SHA-256 (`cmake/Dependencies.cmake`), into `.cache/downloads`; every build folder reuses them, and builds work offline after that.

## For the shared skills

The procedures that agents follow come from a skill kit, the public repository `nivaldomcj/nivas-game-port-kit` (`AGENTS.md`, "Skills"). The kit holds the method; what follows is this project's part of it.

### All of them

- The full check is `scripts/check.sh`: the game-file guard, the formatters and linters, the dev and sanitizer builds with their tests, clang-tidy, the comparison of builds and, on macOS, the iOS build. A task is done only when it passes; `--lint` and `--staged` are the quick ones, and the pre-commit hook runs `scripts/check.sh --staged`.
- The board is `TODO.md`, a local file that is not published: a task is one line with its ladder number, on its own branch `task/<number>-<slug>`. When it is finished, `CHANGELOG.md` gets a brief line for it, in the same commit.
- Where a skill names `docs/decisions.md`, this project has `private/decisions.md`, a local file that is not published. Reviewers don't open it; whoever checks their findings does.
- The builds are in `build/<preset>`; the test programs are `ace_game_tests` (the simulation, without SDL) and `ace_tests` (everything else).

### port-function

- The original is the windowed program from the player's installer, `extracted/acespeeder/AceSpeeder_window.exe`, unpacked as "Looking at the game's files" above says. REA's and Ghidra's work stays in git-ignored `analysis/`.
- `src/game` holds the simulation and the rules (no SDL, no files, no OS headers), `src/assets` the file formats, then `src/render`, `src/sound` and `src/platform`. Each is divided into folders by subject. Tests mirror them in `tests/`: a class's test is in the class's folder, tests of more than one class and the module's helpers are directly in the module's folder, and general helpers in `tests/` itself.
- An address is named in a comment: `// Original: 0x4197c0, save write`. Lasting facts about the original go to `docs/original.md` or `docs/formats.md`.

### feel-check

- The feel list, how each item was measured in the original and its tolerance are in `docs/original.md`, "Feel".
- `build/dev/ace_game_tests "[feel]"` measures the port the same way (`tests/game/FeelTest.cpp`); a row out of tolerance says OUT. The cameras in motion, the menu's pages and the steps of the results are in the tests it names at its top: run the whole of `ace_game_tests`. `scripts/dev/compare-builds.sh` runs it on the other builds.
- The list and all references are about the original's machines, whose steering, thrust, boost and jump a car or a race that is set up without `Game` has too. `Game` gives the player's machine its own (`src/game/car/Machines.cpp`): the steering in percent of the original's, the strength in its units.

### simulation-tests

- `game::Game` runs without SDL, files or real time: `Advance` once for each tick with the controls held, `GiveCourse` when `NeededCourse` asks.
- `Game::StateFingerprint()` stands for everything that decides how the game goes on. Each class with state has an `AddTo(Fingerprint&)`.
- `game::GameRunner` turns real time into ticks, controls and loaded courses. The app and the tests share it.
- `tests/game/GamePlayer.hpp`: a `Script` of controls, tick by tick, and `Play`, which runs it through a `GameRunner` at a given frame length and returns one fingerprint of the state before every tick, and the kinds of screen it came to.
- `tests/game/PlayedGameTest.cpp` holds the recorded game. `tests/game/MadeCourse.hpp` is a course of our own; `PlayerCourses()` reads the 36 real ones and skips without the player's copy; `RemixCourses()` does so with the remix's 12.
- `tests/game/Scout.hpp` drives the real courses, looking a little ahead; `StageTest.cpp` finishes every stage with it, from the menu to the closing.
- `scripts/dev/compare-builds.sh` plays the same games in the builds listed under "The same game on every platform" above, and compares them.
- A test tagged `[.fingerprints]` prints what `compare-builds.sh` compares. Pictures between two ticks come from `Motion::At`; every tick calls `MoveTo` or `JumpTo` on everything that moves.
- The allowed math functions are listed in `AGENTS.md`, "Code".

Next to the original, `tests/game/CarReferenceTest.cpp` compares the car with the original's own, down to the last bit. Its references are local files in `analysis/phase2/car/`, skipped without them; `analysis/phase2/tracer/car.py` makes them and says how. Like all of `analysis/`, these scripts are not published; without the references their tests are skipped. `analysis/remix/reference.py` runs those scripts on the remix's program, for its courses and replays (`analysis/remix/courses/`, `analysis/remix/car/`).

- `recorded.bin`: pairs of ticks from recordings of the running game. `emulated.bin`: the same from the original's code in an emulator, with the car thrown about on all 36 courses, for what no recording shows (falls, gaps, odd hits). Each pair is a test of one tick, so a difference can't grow: the first pair that differs says where to look.
- `races.bin`: whole races with the inputs of the shipped replays, the player's car alone. `fleet.bin`: the same with all eight cars. `port.bin`: the same for 36 races driven in the port; after a change to what a race records, write them anew with `ace_game_tests "[.replays]"`, then run `car.py port`.
- `camera.bin`, `shots.bin` and `endings.bin`: the cameras, through whole races, replays and endings, from `camera.py write` (`camera.py check` proves the emulator against the recordings). The cameras are compared to within a tenth of a unit, not to the last bit.
- `sounds.bin`, from `sounds.py write`: every sound the player's car starts in the 36 shipped replays, for `SoundReferenceTest.cpp`; `sparks.bin`, from the same run, where every spark it throws starts, for `SparkReferenceTest.cpp`.
- In `analysis/phase2/screens/`: `menu.bin`, random walks through the menu; `opening.bin`, `demo.bin` and `closing.bin`, those screens from start to end; all from `screens.py write` (`screens.py check` proves the emulator). `ScreenReferenceTest.cpp` compares what they decide tick for tick, and where their models stand closely. `glow.bin`, from `glow.py write`: the big glowing words, for `tests/app/overlay/GlowingWordsTest.cpp`.
- When a change to the car makes pairs differ, look at the rounding first: which values the original keeps in `double` and which it stores as `float`, and in which order it adds.
- For new code that moves cars, let `car.py` run that code too and write pairs for it before porting it.

### gpu-shaders

- The shaders are in `src/render/shaders`; `scripts/dev/shaders.sh` compiles them into `src/render/shaders/Shaders.inc`, a file `<Name>.vert.hlsl` into the constants `<NAME>_VERT_SPIRV`, `<NAME>_VERT_MSL` and `<NAME>_VERT_DXIL`. "Shaders" above says what it needs.
- To look at a picture: `build/dev/ace_viewer 1-1 --picture view.png`; through Vulkan as "Shaders" above says. On Windows `ace_tests` draws the small scenes of `tests/render` with Direct3D 12 and, with `SDL_GPU_DRIVER=vulkan`, with Vulkan.
- The game's axes are left-handed (x right, y up, z forward), and a face's front has its corners clockwise. Debug builds turn on SDL's debug mode and Metal's validation.
- **Lettering upside down or mirrored.** The textures that `.x` files name are stored with the bottom row first, so `DrawnModel` turns their v around. The road's textures and those the game gives its effects are upright. Find out which kind a new texture is before touching the shader.
- **Fog.** It is worked out for each pixel, for what the original fogs from the distance ahead of the camera (the clip position's `w`), for the port's haze over a course from the straight distance (`Fog::isAllAround`), so that it doesn't move when the camera turns.
- **Depth.** It runs from 1 near the camera to 0 far away, cleared to 0 and compared with `GREATER_OR_EQUAL`: only so do surfaces 80,000 units away stay in order.
- **Shimmering in the distance.** The original has no smaller versions of its textures (mipmaps); the port makes them as it loads a texture (`Texture::Sizes::ALL`), halving with the exact mean. A road's texture holds many surfaces side by side, whose colors would run into each other there, so `RoadSheet` first gives each a frame of its own colors.
- **The glow.** Before the scene's own pass `Glow` draws what shines once more, into a picture 90 rows high, and blurs it; the scene's pass only adds the result, as its samples can't be read afterwards, and only where the glow reaches (`ScreenCells`). It draws nothing twice that can't matter: no mesh out of sight, none that lies behind or beside all that shines, nothing that shines more than 5,000 units away. A mesh shines when its look says so (`Look::glow`), and only in a scene with `hasGlow`; on the road's sheet a pixel's fourth number says how much it shines, which `RoadSheet` sets for the tunnels' lamps.
- **Order.** The ground and the sky fill most of a picture and are mostly hidden, so they come after the road and what stands on it: a sixth less work for a weak graphics processor. Only what is added (`Blend::ADD`) has to come after them.
- **The small light.** A scene can have one point light. It falls on the meshes whose look catches it (`Look::catchesLight`); one out of its reach pays nothing for it, while on one in reach every pixel is worked out for it, a whole piece of road at a time. So only the player's flame is one; the others' cast a soft spot that lies on the road (`AddFlameSpot`), as wide as the road leaves room for.
- **The sky's light.** `LightsOf` works two lights out of a sky's picture: `Scene::light` for what is lit in the original (the machines, the start sign), and `Scene::skyLight` for what is unlit there but stands under the sky (`Look::isUnderSky`: the road, gates, buildings, the ground). Both are worked out at a mesh's corners, so a mesh under the sky needs normals: `BuildRoad` makes the road's. What shines by itself, the sky and the tunnels aren't under it. The doors stand before the course and keep the original's light (`Scene::frontLight`), or they would change color from one screen to the next. Without it (Sky Light in the settings) nothing is under the sky, and the picture is the same to the last bit.
- **The mirrored sky.** `MirroredSky` follows a line from the middle of the sky's model out to every side and puts what it meets into one round picture (`Scene::surroundings`): straight above is its middle, straight below all of its rim. So a mirror needs a single look at one small texture, without a seam. A lit mesh with a `Look::mirror` is drawn with shaders of its own (`Mirror.vert.hlsl`, `Mirror.frag.hlsl`), so nothing else pays for it, and nothing changes in a scene without surroundings. The size of the picture that is read comes from how fast the mirrored way changes, not from the place in the picture, which jumps from one side to the other straight below. `SkyOver` says how much of the sky is over a machine: none in a tunnel.
- **Shadows.** The soft one under a machine is a picture on the road that takes light away (`Blend::SHADE`), made from the machine's own shadow model (`SoftShadowOf`). The thrown ones (`Scene::shadows`) need the scene from the light's side first: `ShadowMap` draws the casters into two or three square pictures that only keep how far away they are, for 330, 1,650 and 12,000 units around, and what is farther from the light than those say lies in a shadow. Four things keep them cheap enough for a weak chip, measured on a laptop's Intel one:
  - Emptying those pictures costs it more than drawing into them, so the machines' have 1,024 pixels a side and the whole course's 1,536.
  - A mesh that no caster's shadow can reach keeps its old shader (`ShadowMap::PlaceOn`), and the others learn where on them one can fall.
  - Five reads tell most places that lie in the light or the shadow altogether, and only the edges take nine more.
  - All that stands still is one mesh (`CastersOf`), as each draw costs the processor.
- **Shadows, their edges.** The pictures move by whole pixels, or edges would tremble. With MACHINES the road is no caster, so a machine's shadow ends a little below it (`Caster::reach`), or it would show again on the ground. A surface knows how much farther from the light its next pixel is, so it doesn't darken itself, however it leans. The light stands at least 45 degrees high for them, or a machine's shadow would lie far from it. In a tunnel, which has no sky, there is only the soft one.
- **Shadows, when they are made.** The shaders and pipelines are made when shadows are first wanted, before the clock starts for a course (`Renderer::ReadyShadows`): the first time on a computer macOS takes 1.25 seconds for them, later 5 milliseconds.
- **The road's rows.** The game drives on a smooth curve (`PositionInWorld`), and the original's rows of triangles only touch it at their corners. `BuildRoad` and `BuildPads` take how far off they may be: any distance gives the original's rows, a unit divides those that need it (`PartsWithin`), all lanes at the same places, about six times as many triangles. What lies on the road or just over it has to be measured against the drawn road, not the curve.
- **The smear.** With `Scene::rush`, how far the viewer goes while the picture is taken, the scene is drawn into a texture of its own first, and a second pass (`Rush.frag.hlsl`) mixes each pixel with those along the way it goes past. How near a pixel is stands in the picture's fourth number, which only meshes with `Look::rushesPast` lower: the machines and the sky keep it at 1 and stay sharp, and leave nothing in what is smeared around them. Added light raises it again (`MAX` in its blending), or a flame's texture would be wiped away with the road behind it. The display goes over the smeared picture, in the second pass, which has no samples: that halves its cost on a weak chip. The doors have edges to be smoothed, so nothing is smeared behind them.
- **What a mesh costs.** On a weak computer the time from a picture's start to the graphics processor's end has to fit into one step of the screen, and Windows slows that processor down until it is just fast enough: then less work for the processor that sends the pictures counts more than less for the one that draws them. So what is out of sight is left out, a pipeline or texture is set only when it is another (`PassState`), an unlit mesh has shaders without all that a lit one needs (`Plain.vert.hlsl`, `Plain.frag.hlsl`), and what is the same for a whole pass is pushed once, to a slot of its own: Direct3D 12 pads each push to 256 bytes.
- **Smooth edges.** With several samples a pixel, a value at a triangle's edge can be read outside of it, and a texture then shows its neighbor: values that must not be are `centroid`. On Metal the samples have no memory of their own ("What we change in SDL"), so a texture of samples is always cleared at the start of a pass and never stored at its end.

### tdd and systematic-debugging

- Tests use Catch2 v3. A new test file goes into the `ace_tests` or `ace_game_tests` source list in `CMakeLists.txt`, which lists files and doesn't glob; `ctest` doesn't build, so run `cmake --build --preset dev && ctest --preset dev`. Tolerances: `Catch::Matchers::WithinRel` and `WithinAbs`.
- The `asan` preset builds with AddressSanitizer and UBSan; `ctest --preset asan` sets the options a program started by hand needs. A leak: `leaks --atExit -- build/dev/ace_tests`. LLDB: `lldb --batch -o run -k 'bt all' -k quit -- build/dev/acespeeder`.
- The game logs with `SDL_Log` in `src/app`. CMake's own options start with `ACE_`.

### review

- What a reviewer never reads is in `AGENTS.md`, "Never commit game material": `TODO.md`, `AGENTS.local.md`, the folders of the game's material, `build/` and `.vm/`. Codex takes no prompt and follows that rule; Kimi's and the Claude sub-agent's briefs name the same.
- The tests that read references made from the original, local files in `analysis/` that they skip without: the `*ReferenceTest.cpp` files, `GlowingWordsTest`, `CourseMeshTest`, `EffectsTest`, `SceneryTest`, `RoadTest`, `FeelTest`, `ReplayTest`, and the extractor's `CourseReaderTest` and `InstallerTest`. A reviewer can't run them: you do. A changed expectation or tolerance in them needs the task's reason.
- The recorded fingerprint in `tests/game/PlayedGameTest.cpp` changes whenever the game's logic, its state or the script does, and is then recorded again; a change without such a reason is a bug (the `simulation-tests` skill).
- The test programs are Catch2 v3, which shuffles its tests with a new seed in each process: a run split into parts gives each part the same `--rng-seed` (the `verification-before-completion` skill).
- The player's own files, which a finding about data loss concerns, are `savedata.dat`, `savedata_remix.dat`, `settings.ini` and the replays `replay_<stage>_<course>.dat` and `replay_remix_<stage>_<course>.dat`, all in the folder `SavePlace()` gives.

## What we change in SDL

`cmake/PatchSdl.cmake` changes SDL's source after it is unpacked, and stops the build when a new SDL no longer has the places it looks for:

- On Windows, Direct3D 12 queues several finished pictures, and SDL doesn't ask for fewer. Ours allows one, and waits for Windows' signal before it makes the next: from a picture's start to the screen it takes 6 ms instead of 24 at 165 pictures a second.
- With Vulkan, as on Linux, the drivers queue pictures too. Where they can say when a picture is on the screen (`VK_KHR_present_wait`, which Mesa's for real graphics processors can), ours waits for that before it makes the next: 6 ms from start to screen instead of 20 to 24. A picture that takes longer than one step of the screen, such as a large one that a second graphics processor has to copy over, would leave steps without a new one, so there as many may queue as it takes, and ours keeps trying with fewer. Where a driver can't say, the queue stays as it is.
- On Android the phone can be turned, or its window change its size, between the moment SDL asks for the size and the moment the picture is shown, and the old size then stays, with the game stretched in it. Ours compares the two before each picture and starts over with the new size.
- On Android SDL asks only every three seconds which gamepads there are, so a race would go on that long after the player's is gone. Ours asks four times a second; Android keeps the list in the app, so it costs next to nothing.
- With Metal, the samples that smooth the edges stay inside an Apple graphics processor, which averages them at the end of a picture; SDL gives them memory, some 350 MB on a 5120 x 2160 screen.
- SDL refuses the iPhone simulator's graphics processor, which says it is of an older family than SDL asks for. The `simulator` preset takes that question out, for tests only.

In Dear ImGui, `cmake/PatchImGui.cmake` changes one line the same way: its pipeline asks for depth that isn't clipped, which not every graphics processor can do, so our `Gpu` doesn't ask for it and SDL refuses the pipeline.
