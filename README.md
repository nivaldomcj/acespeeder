# AceSpeeder port

**AceSpeeder!** is a futuristic racing game for Windows, made by Takahiro Nakatani, Wataru Kawakami, Kazumasa Kohara and T.Phuta. Eight machines hover at great speed over roads that climb, bank and jump high above the ground.

This is a port of it (version 1.00, the 2005 Windows rebuild) to macOS, iOS/iPadOS, Windows, Linux and Android, written from scratch in C++20 with SDL3. It aims to play like the original, responsive and with the same feel; it is not a 1:1 copy.

- **36 courses** in six stages, and 12 more in three stages if you also have AceSpeeder! Remix
- **Eight machines** to pick from, and seven opponents in every race
- **Three ways to play:** Racing, a whole stage in a row for a rank; Practice, one course; and Replay, to watch the best runs
- **Keyboard, gamepad or touch,** on a computer, a phone or a tablet

The port is finished and plays on all five systems. It is a personal project, not affiliated with AceSpeeder's authors, and you need your own copy of the game to build and play it.

## Improvements over the original

The racing itself is the original's: the same courses, machines, opponents and race rules, and the 36 replays that come with the game run here as they did there. Around it, some things are new:

### What you see

- The picture fills your window or screen, however wide it is, at its full resolution, and the words and the race's numbers are sharp at every size, with a dark edge that keeps them readable before any sky. The original shows 4:3, at 800 x 600 at most.
- Motion is as smooth as your screen allows, also at 165 pictures a second; the original shows about 30.
- Edges are smooth, and the road no longer flickers in the distance.
- You see the whole course, with a light haze far away, where the original lets towers and pieces of road pop up in front of you.
- Flames, boost pads and the tunnels' lamps have a soft glow, and the flames light the road.
- The road, the buildings and the machines stand in the light of their sky, warm at sunset and cold at night, with a bright and a shaded side; in the original they look the same under every sky.
- The machines' paint mirrors the sky and its clouds, and the light glides over it as a bright spot, where in the original whole panels turn white.
- Every machine has a shadow, not only yours, and it lies on the road, with a soft edge. On the side away from the sky's light machines throw a second one in their own shape, and if you like, so do the buildings, the gates and the walls.
- The searchlights no longer shine through the road, and their beams have soft edges.
- A small map in the corner shows the course and where every machine is on it.
- The power bar also says how much is left, in percent.
- Textures four times as large, and clouds straight above where the original's sky ends in a flat color, if you make them from your copy of the game ([docs/dev.md](docs/dev.md), "The enlarged textures").

### How it plays

- Phones and tablets, with touch controls made for them.
- Gamepads can be plugged in at any time; they and phones vibrate when you hit something, land or take a boost.
- One program for a window and for fullscreen, which starts as you left it, with the race you picked last.
- The original's stages and the remix's in one game.
- Machines open as you go: four from the start, and one more for each of Stages 1 to 4 that you finish. The menu shows machines and stages that aren't open yet in grey.
- The credits play once, when you have finished all six stages, and not after each of them: there you only see your rank.
- The game waits while it can't be seen, and a race pauses by itself when you leave the app on a phone, lock a PC or lose the gamepad.
- A replay you save never writes over the one that came with the game.
- The music sounds the same on every system, played with one free sound bank.
- A counter shows how many pictures a second you get, if you like.

The glow, the smooth edges, the shadows, the enlarged textures, the sky's light, its reflection, the wide picture, the map and the vibration can each be turned off in the settings, and one of them, Quality, brings back the look of 2005 at once.

## No game files here

This repository holds only our own code and notes. It contains no part of the game: no executables, graphics, models, sounds, music, replays or data, and nothing extracted or converted from them. To build and play you need your own copy of the game (its installer, `acespeeder.exe`); the build reads the game's files from it on your machine.

## Building

Put your copy of the installer into the folder `originals` (make it if it isn't there), so that it is `originals/acespeeder.exe`. If you also have the installer of AceSpeeder! Remix, put it beside it as `originals/acespeederremix.exe`: the game then has its three stages too, whichever device you build it for. Then build the game on your computer:

### On a Mac

With Xcode, CMake and Ninja installed, run:

```sh
./build.sh
```

It downloads the libraries, the fonts and the music's sounds it needs and takes the game's files out of your installer. The game is then `build/AceSpeeder.app`: open it there, or move it to your Applications folder first.

### On Windows

You need Windows 10 or 11 (64-bit), an internet connection and about 1.5 GB of free space. Double-click `build.cmd`. If Windows asks whether to run a file from an unknown publisher, that is because the script isn't signed.

It downloads a compiler and the other tools it needs into this folder and installs nothing in Windows. Then it takes the game's files out of your installer, which takes some minutes the first time. The game is then the folder `build\AceSpeeder`: move it wherever you like and open `AceSpeeder.exe` in it. When you don't want to build again, you can delete everything else.

### On Linux

You need a 64-bit PC with Ubuntu 24.04, Debian 13 or another system at least as new, a desktop with a graphics driver for Vulkan (most systems bring one), an internet connection and about 2 GB of free space. Open a terminal in this folder and run:

```sh
./build.sh
```

The first time it stops and shows the one command that installs the packages your system still lacks, such as a compiler; run that command and then `./build.sh` again. It knows the packages of Debian, Ubuntu, Fedora, Arch and their relatives. On others, install Clang, CMake, Ninja and [what SDL needs](https://github.com/libsdl-org/SDL/blob/main/docs/README-linux.md) yourself.

The game is then the folder `build/AceSpeeder`: move it wherever you like and start `AceSpeeder` in it. To have it in your desktop's list of programs, run `add-to-menu.sh` in that folder, and once more if you move it later.

### On your iPhone or iPad

A Mac puts the game on an iPhone or iPad with iOS 17 or newer. Once, before the first time:

1. Sign in to Xcode with your Apple account (Xcode, Settings, Accounts) and make a certificate there: Manage Certificates, +, Apple Development. A free account will do, but its apps stop after 7 days; then run the command below again.
2. Connect the device by cable, unlock it and trust the Mac. Turn on Settings, Privacy & Security, Developer Mode on the device, which restarts it. The setting is at the very bottom, and only there once Xcode has seen the device (Xcode, Window, Devices and Simulators).

Then, with the device connected:

```sh
./build.sh --ios
```

The first time takes some minutes. If you belong to more than one Apple team, name one with `--team <ID>`. If the device says the developer is not trusted, allow it in Settings, General, VPN & Device Management.

### On your Android phone or tablet

A Mac, a Windows PC or a Linux PC (with an Intel or AMD processor) puts the game on a phone or tablet with Android 10 or newer. Set the computer up as above first; Google's tools for Android need about 4 GB of free space more, 1.1 GB of it to download. Once, before the first time:

1. On the device, open Settings, About phone, and tap Build number seven times. This turns on the Developer options (often under Settings, System); turn on USB debugging there.
2. Connect the device by cable, unlock it and allow the computer when it asks. On Windows some devices need their maker's USB driver.

Then, with the device connected, run this in a terminal in this folder, on a Mac or on Linux:

```sh
./build.sh --android
```

or this on Windows:

```bat
build.cmd -Android
```

It shows you the license of Google's tools and needs your `yes` to it. The first time takes some minutes. For a newer version of the game, run it again on the same computer: a device takes it only from there, unless you delete the game first, and its saved game with it.

The app is also left as `build/AceSpeeder.apk`. You can copy that file to a device and open it there instead, but newer devices make that hard for apps that don't come from a store.

To work on the code, see [docs/dev.md](docs/dev.md).

## How to play

Cross the finish line after the last lap before the time at the top left runs out. The bar at the top right is your machine's power: every hit costs some of it, on a wall as on another machine, and a wall slows you down too. When it is empty, the race is over.

- **There is no brake.** Let go of the button before a tight bend, and push again as you come out of it.
- **Drive over the patches of light.** They push your machine: some only forward, some up into a jump, and the ramps carry it over a gap in the road.
- **Mind the roads without walls.** You can fall off their sides.
- **Racing** gives you five machines for a stage. Each time you run out of time or power, or fall, one is gone and the race starts again. After the stage's last course you get a rank from A to F, for your time, the machines you needed and the power you had left, and the next stage opens.
- **Practice** is for learning a course: one race, on any stage that is open.

|            | Keyboard        | Gamepad                             | Touch        |
| ---------- | --------------- | ----------------------------------- | ------------ |
| Steer      | Left, Right     | left stick, directional pad         | left thumb   |
| Push       | Enter, Space, X | A, X, right shoulder, right trigger | right thumb  |
| Pause      | Esc             | Start, B, left shoulder             | upper corner |
| Camera     | C, F1 to F4     | Y                                   | upper corner |
| Fullscreen | F11, Alt+Enter  |                                     |              |

### In the menu

In the menu, left and right turn to the next choice, also while held, Enter goes on and Esc or Backspace goes back; in the settings up and down pick the row, Enter opens the page behind it, there left and right change a row, Enter changes it like left, and Esc closes the page. Enter skips the opening from its third second on. The menu opens on the race you picked last, also after a new start. When its title is left alone, the game shows courses and replays by itself; Enter leads back to the menu.

### In a race

A race starts with the fly-by, about 9 seconds in which the keys do nothing. Then Enter, Space or X pushes your machine (there is no brake) and left and right steer. Esc pauses, in a replay too. C goes on to the next of four views from behind your machine, from near to very far, and F1 to F4 pick one of them; the picture says which it is, and the next race starts with it. A replay picks its own views.

### On a phone or tablet

On a phone or tablet the game is played in landscape. Swipe in the menu to turn to the next choice or to change a setting, and leave the finger there to go on turning; tap to go on, and the arrow in the corner goes back. In the settings a tap opens a page and there changes the row, and the arrow closes the page. In a race the left thumb steers, with the two arrows or anywhere on the left half of the screen, and can slide from one side to the other without letting go; the right thumb pushes. The buttons in the upper corners change the camera and pause; in a replay you picked a tap pauses, and in one that the game shows by itself it leads back to the menu. Leaving the app in a race pauses it. The buttons go away while you use a gamepad or a keyboard. Android's own way back, a swipe from the side or a button, goes back in the menu too, pauses a race, and leaves the game from its title.

### With a gamepad

A gamepad works too, plugged in or switched on at any time: the left stick or the directional pad steer and turn the menu; A, X, the right shoulder or the right trigger push; B or the left shoulder go back. Y goes back in the menu and changes the camera in a race. Start pauses a race and does what A does everywhere else. On a PlayStation gamepad A is Cross, B Circle, X Square, Y Triangle, Select Share and Start Options. When the gamepad you play with is gone in a race, by an empty battery or a pulled cable, the race pauses.

In a race the gamepad you play with vibrates when your machine hits a wall or another machine, lands, goes over a boost pad, a jump or a ramp, or explodes; a hit is felt on its side. A phone played by touch vibrates too, if it has a motor; tablets have none as a rule. Vibration in the settings turns it off. On Android 10 and 11 a gamepad connected by Bluetooth can't vibrate.

### The settings and the window

The settings are a short list, and behind it a page each for the graphics, the screen, and the sound and the controls.

Quality sets all of the graphics at once. ORIGINAL is the look of 2005. LOW has the port's own look, the enlarged textures (as far as the game was built with them), the sky's light, its reflection on the machines and soft shadows, but nothing that a slow graphics chip feels; MEDIUM adds the glow, smooth edges and the speed effects, HIGH the shadows that machines throw, and ULTRA those of everything and still smoother edges. The game starts with HIGH; if it isn't smooth, try MEDIUM or LOW. Each of the rows below can be changed by itself, and Quality then says CUSTOM; going round the presets brings your own back.

Shadows has five kinds: OFF, LEGACY (the original's, black and hard), SOFT (a soft one on the road under each machine), MACHINES (they also throw one in the light of the sky) and EVERYTHING (so do buildings, gates, walls and bridges, and you drive through them). Speed Effects show how fast you are: the road smears as it goes past, more so on a boost, when your view also opens a little and the flames grow; SOFT smears a little, STRONG twice as much, and OFF is as in 2005. Smooth Edges is 2X or 4X, which is smoother still and asks more of the graphics chip; off, edges have steps. Glow is the soft light around flames, pads and lamps, with the flames' light on the road. Sky, Scenery (the gates and buildings) and Searchlights can be left out altogether.

On the screen's page Resolution is the window's size; when you pull the window to another size or maximize it, the row shows that one, and picking a size again goes back to a window of it, also from fullscreen. Display goes into fullscreen and back, and Start Maximized is for the game's next start in a window; a phone or tablet has none of these three rows. The picture fills the window, however wide it is, showing more to the sides than the original; only a window higher than 4:3 has black above and below it. Picture brings back the original's 4:3. Camera is how far behind your machine a race's camera is: the view you picked last, in a race or here. Map takes the small map of the course out of the race, or puts it back.

Alt and Enter, or F11, go into fullscreen and back, and so do a Mac's own ways. The game starts as it was last left. While the window can't be seen at all (on Windows: while it is minimized, or the screen is locked or asleep; on Linux a minimized game can play on for three seconds), the game and its sound wait; while another window has the focus, only the sound effects go quiet. Coming back to a PC with Windows or Linux that was locked or asleep, you find a race in its pause.

### The counter of pictures

For whoever works on the game, or wants to know how smoothly it runs, there is a counter in the upper left corner, over everything else. Ctrl and D show and hide it, and so does Select on a gamepad (Back on some, Share or Create on a PlayStation's). By touch, four quick taps in the upper left corner show it, and one tap there or on its text hides it. FrameRate is how many pictures you really saw in the last second; your screen's own rate is the most there can be. FrameTime is the longest wait for one of them in that second, in thousandths of a second: at 60 pictures a second it is about 17 while all goes evenly, and much more after a stutter. The counter is hidden again at the next start.

### Stages, times and saves

Racing runs the six courses of a stage in a row; finish them all and the next stage opens, in Practice too. The first four machines are yours from the start; finishing Stage 1, 2, 3 and 4 opens the fifth, sixth, seventh and eighth. Replays show any machine. The remix's stages, Remix 1 to 3 with four courses each, follow Stage 6: the first opens when you have finished that one. The save that keeps them, with the best times, is `savedata.dat` in `~/Library/Application Support/nivaldomcj/AceSpeeder/` on a Mac, in `%APPDATA%\nivaldomcj\AceSpeeder` on Windows and in `~/.local/share/nivaldomcj/AceSpeeder/` on Linux (on a phone or tablet it goes with the app), in the original's layout without its options. Beside it `settings.ini` keeps the settings, the window's size and the race picked last, a `name = value` line each. The remix's times and ranks have a save of their own there, `savedata_remix.dat`. The replays you save are beside them, as `replay_1_1.dat` or `replay_remix_1_1.dat` and so on: delete one to see the shipped one again. To start over, pick Delete Saved Game at the foot of the settings: after a question it deletes the saves of both games and all of your replays, and the settings stay. Delete `settings.ini` to have the first settings again.

## Thank you

First and above all, thank you to the people who made AceSpeeder! Twenty years on, their game is still a joy to race, and this port exists only because of it:

- **Takahiro Nakatani** (RAINGRAPH), who created and directed it
- **Wataru Kawakami**, for its graphics and its machines
- **Kazumasa Kohara**, for its sound effects and music
- **T.Phuta**, for its music

And thank you to everyone behind the open-source projects this port is built on. In the game:

- [SDL](https://www.libsdl.org/), by Sam Lantinga and many others: windows, sound, input and graphics on every system
- [FluidSynth](https://www.fluidsynth.org/), by Peter Hanappe and others, which plays the music
- [GeneralUser GS](https://www.schristiancollins.com/generaluser), by S. Christian Collins: the music's instruments
- [stb_truetype](https://github.com/nothings/stb), by Sean Barrett, which draws the letters
- [Tektur](https://github.com/hyvyys/Tektur), by Adam Jagosz: the font of the game's words
- [The Ultimate Oldschool PC Font Pack](https://int10h.org/oldschool-pc-fonts/), by VileR: the font of the start message
- [GCE-Math](https://github.com/kthohr/gcem), by Keith O'Hara, which FluidSynth calculates with

To build and test it:

- [LLVM and Clang](https://llvm.org/), the compiler on every system, with clang-format and clang-tidy
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), by Martin Storsjö, and [MinGW-w64](https://www.mingw-w64.org/): Clang for Windows
- [CMake](https://cmake.org/) and [Ninja](https://ninja-build.org/)
- [Catch2](https://github.com/catchorg/Catch2), the tests
- [Eclipse Temurin](https://adoptium.net/), the Java that the Android app is built with
- [glslang](https://github.com/KhronosGroup/glslang), [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) and the [DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler), the shaders for every system
- [MoltenVK](https://github.com/KhronosGroup/MoltenVK) and [Wine](https://www.winehq.org/), which run the Vulkan and the Windows version on a Mac
- [Python](https://www.python.org/), [uv](https://github.com/astral-sh/uv), [Ruff](https://github.com/astral-sh/ruff), [ShellCheck](https://www.shellcheck.net/), [shfmt](https://github.com/mvdan/sh) and [rumdl](https://github.com/rvben/rumdl), which keep the scripts and the docs tidy
- [Codex](https://github.com/openai/codex), by OpenAI, [NumPy](https://numpy.org/) and [Pillow](https://python-pillow.github.io/), which enlarge the textures

To understand the original and to measure the port:

- [Ghidra](https://github.com/NationalSecurityAgency/ghidra) and [REA](https://github.com/morluto/rea), which read the original program
- [Unicorn](https://www.unicorn-engine.org/), which ran parts of it for our tests to compare with
- [cabextract](https://www.cabextract.org.uk/), by Stuart Caie, which unpacked its installer
- [PresentMon](https://github.com/GameTechDev/PresentMon), which times every picture on Windows
- [FFmpeg](https://ffmpeg.org/), [libwebp](https://chromium.googlesource.com/webm/libwebp) and [ImageMagick](https://imagemagick.org/), which made pictures of the port

## License

Our code is under the [MIT License](LICENSE). It grants no rights to AceSpeeder itself: the game, its files, its graphics on this page and its name belong to their authors. [AUTHORS](AUTHORS) lists both, ours and the game's.

[THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md) says who holds the rights to the game, and names each library, font and sound bank that the build downloads, with its license. Among them, Tektur is under the SIL Open Font License 1.1, and Px437 IBM VGA 8x16, from The Ultimate Oldschool PC Font Pack, under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
