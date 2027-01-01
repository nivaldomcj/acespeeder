# AceSpeeder port

**AceSpeeder!** is a futuristic racing game for Windows, made by Takahiro Nakatani, Wataru Kawakami, Kazumasa Kohara and T.Phuta. Eight machines hover at great speed over roads that climb, bank and jump high above the ground.

This is an unofficial port of it (version 1.00, the 2005 Windows rebuild) to macOS, iOS/iPadOS, Windows, Linux and Android, rewritten in C++20 with SDL3, after studying how the original works. It aims to play like the original, responsive and with the same feel; it is not a 1:1 copy. It ports this first game only, with the stages of its Remix, and has nothing to do with AceSpeeder2 and AceSpeeder3, later games by the same author.

- 36 courses in six stages, and 12 more in three stages if you also have AceSpeeder! Remix
- Eight machines to pick from, and seven opponents in every race
- Three ways to play: Racing, a whole stage in a row for a rank; Practice, one course; and Replay, to watch the best runs
- Keyboard, gamepad or touch, on a computer, a phone or a tablet

The port is finished and plays on all five systems. It is a personal project, not affiliated with AceSpeeder's authors, who have no part in it. You won't find a ready-built game here, nor any of the original's data: you build the port yourself, from your own copy of the game.

## Contents

- [Improvements over the original](#improvements-over-the-original)
- [No game files here](#no-game-files-here)
- [Building](#building)
  - [The source code](#the-source-code)
  - [Your copy of the game](#your-copy-of-the-game)
  - [On a Mac](#on-a-mac)
  - [On Windows](#on-windows)
  - [On Linux](#on-linux)
  - [On your iPhone or iPad](#on-your-iphone-or-ipad)
  - [On your Android phone or tablet](#on-your-android-phone-or-tablet)
- [How to play](#how-to-play)
- [Thank you](#thank-you)
- [License](#license)

## Improvements over the original

The racing is the original's, with the same courses, machines, opponents and race rules, and the 36 replays that come with the game run here as they did there. Three things about it have changed: the machines are closer to each other, so that each can win, they steer as differently as the menu always said, where in the original they all steer the same, and there is a brake. The other things that are new are around it:

### What you see

<p align="center">
  <img src="docs/pictures/before-after.webp" alt="Moments of three races, each twice at once, before above and after below: two machines side by side at night, a bend at sunset and a tunnel with green lamps. Below, the flames light the road, the lamps glow, and machines and buildings throw soft shadows">
</p>

<p align="center"><sub>Moments of three races, drawn twice by this unofficial port, without the race's display: BEFORE with Quality set to ORIGINAL, close to the look of 2005, and AFTER with ULTRA. The game's graphics come from a player's own copy.</sub></p>

- The picture fills your window or screen, however wide it is, at its full resolution. The original shows 4:3, at 800 x 600 at most.
- Words and the race's numbers are sharp at every size, with a dark edge that keeps them readable before any sky.
- Motion is as smooth as your screen allows, also at 165 pictures a second; the original shows about 30.
- Edges are smooth, and the road no longer flickers in the distance.
- You see the whole course, with a light haze far away, where the original lets towers and pieces of road pop up in front of you.
- Flames, boost pads and the tunnels' lamps have a soft glow, and the flames light the road.
- The road, the buildings and the machines stand in the light of their sky, warm at sunset and cold at night, with a bright and a shaded side; in the original they look the same under every sky.
- The machines' paint mirrors the sky and its clouds, and the light glides over it as a bright spot, where in the original whole panels turn white.
- Every machine has a shadow, where the original gives one only to yours. It lies on the road, with a soft edge. On the side away from the sky's light machines throw a second one in their own shape, and if you like, so do the buildings, the gates and the walls.
- The searchlights no longer shine through the road, and their beams have soft edges.
- You feel the speed: the road blurs as it rushes past, and on a boost your view opens a little and the flames grow.
- Your machine smokes when it is damaged, the more the less power it has.
- A small map in the corner shows the course and where every machine is on it.
- The power bar also says how much is left, in percent.
- Textures four times as large, and clouds straight above where the original's sky ends in a flat color, if you make them from your copy of the game ([docs/dev.md](docs/dev.md), "The enlarged textures").

### How it plays

<p align="center">
  <img src="docs/pictures/touch.webp" alt="The game on an Android phone: arrows to steer at the bottom left, a large button to push at the bottom right, small ones for the camera and the pause above them, and a machine chasing another towards a boost pad at sunset">
</p>

<p align="center"><sub>A race by touch in this unofficial port, on an Android phone. The game's graphics come from a player's own copy.</sub></p>

- It runs on phones and tablets, with touch controls made for them: two buttons to steer, a large one to push, and small ones for the camera and the pause.
- Gamepads can be plugged in at any time; they and phones vibrate when you hit something, land or take a boost.
- One program for a window and for fullscreen, which starts as you left it, with the race you picked last.
- The camera keeps the distance you picked last, from race to race, and one key goes through all four.
- The original's stages and the remix's in one game.
- Machines open as you go: four from the start, and one more for each of Stages 1 to 4 that you finish. The menu shows machines and stages that aren't open yet in grey.
- The credits play once, when you have finished all six stages, and not after each of them: there you only see your rank.
- The game waits while you are in another window, and a race pauses by itself: then, and when you leave the app on a phone, lock a PC or lose the gamepad.
- A replay you save never writes over the one that came with the game.
- The music sounds the same on every system, played with one free sound bank.
- A counter shows how many pictures a second you get, if you like.

You can turn each of these off in the settings: the glow, the smooth edges, the shadows, the speed effects, the damage smoke, the enlarged textures, the sky's light, its reflection, the wide picture, the map and the vibration. One row there, Quality, brings back all of the graphics of 2005 at once.

## No game files here

There is no ready-built game to download: no app, no installer and no releases. To build and play you need your own copy of the game, a free download from its author's pages ([Your copy of the game](#your-copy-of-the-game)): its installer, `acespeeder.exe`, and if you like also that of AceSpeeder! Remix, `acespeederremix.exe`. The build reads the game's files from them on your machine and makes a game for you, on your own devices.

This repository holds our own code and notes, and a few lines by others that [THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md) names. Only one thing in it comes from the original: the two pictures on this page show the port running with the game's graphics. It contains no other part of the game: no executables, graphics, models, sounds, music, replays or data, and nothing extracted or converted from them.

The game you build does hold them, so please keep it to yourself. Don't pass on the app you built, or anything the build takes out of your copy or makes from it, such as graphics, enlarged textures, models, sounds, music, courses, texts, replays and the icon, unless those who hold the rights allow it.

## Building

### The source code

First get this project's folder onto your computer. On [its page on GitHub](https://github.com/nivaldomcj/acespeeder), press Code, then Download ZIP, and unpack the file. Or clone it with git:

```sh
git clone https://github.com/nivaldomcj/acespeeder.git
```

What follows happens in that folder, `acespeeder-main` from the ZIP or `acespeeder` from git.

### Your copy of the game

The game is freeware. RAINGRAPH, its author's label, has a page for [AceSpeeder!](https://sites.google.com/view/raingraph/acespeeder) and one for [AceSpeeder! Remix](https://sites.google.com/view/raingraph/as-remix). Both lead to the same [download on Vector](https://www.vector.co.jp/download/file/win95/game/fh666839.html), a Japanese software site: `acespeeder.zip`, which holds both installers.

Unpack it and put `acespeeder.exe` into the folder `originals` (make it if it isn't there), so that it is `originals/acespeeder.exe`. If you want the three stages of AceSpeeder! Remix too, put `acespeederremix.exe` beside it, as `originals/acespeederremix.exe`: the game then has them on whichever device you build it for. The third program in the zip, `overdrive.exe`, is another game and isn't needed.

The build knows these two files by their SHA-256, a fingerprint of what is in them, and stops when it finds another version:

| File | Size in bytes | SHA-256 |
|---|---|---|
| `acespeeder.exe` | 2,616,058 | `691399f076f114b76185c9560719e36db3246f8f3cece33ac168e45226533f73` |
| `acespeederremix.exe` | 2,710,580 | `03c992c847712a63a8399ae666cfb3ef507acc4b74b469269200aa4af46f6390` |

To see the SHA-256 of yours, open a terminal in this folder and run the command for your system. For the remix's, write `acespeederremix.exe` in it instead.

| System | Command |
|---|---|
| Mac | `shasum -a 256 originals/acespeeder.exe` |
| Windows | `certutil -hashfile originals\acespeeder.exe SHA256` |
| Linux | `sha256sum originals/acespeeder.exe` |

Then build the game on your computer.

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

The app is also left as `build/AceSpeeder.apk`. You can copy that file to another device of yours and open it there instead, but newer devices make that hard for apps that don't come from a store.

To work on the code, see [docs/dev.md](docs/dev.md).

## How to play

Steer with Left and Right, push with Enter and pause with Esc, or play with a gamepad or by touch. Before a tight bend let go of the button, or brake with Down. Reach the finish line before the time runs out and before your machine's power is gone; every hit costs some.

[docs/how-to-play.md](docs/how-to-play.md) has the rest: the controls, the three modes, the settings, and where your times and saves are kept.

## Thank you

First and above all, thank you to the people who made AceSpeeder! Twenty years on, their game is still a joy to race, and this port exists only because of it:

- Takahiro Nakatani (RAINGRAPH), who created and directed it
- Wataru Kawakami, for its graphics and its machines
- Kazumasa Kohara, for its sound effects and music
- T.Phuta, for its music

And thank you to everyone behind the open-source projects it is built on and with. [THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md) names those that the build uses, from [SDL](https://www.libsdl.org/) and [FluidSynth](https://www.fluidsynth.org/) to the fonts and the music's instruments. [Ghidra](https://github.com/NationalSecurityAgency/ghidra), [REA](https://github.com/morluto/rea) and [Unicorn](https://www.unicorn-engine.org/) helped to understand the original.

## License

Our code is under the [MIT License](LICENSE). It grants no rights to AceSpeeder itself: the game, its files, its graphics on this page and its name belong to their authors. [AUTHORS](AUTHORS) lists both, ours and the game's.

If you hold rights to AceSpeeder! and want this repository gone, write to the address in [AUTHORS](AUTHORS), and it will be taken down promptly.

[THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md) says who holds the rights to the game, and names each library, font and sound bank that the build downloads, with its license, which stays its own. Among them, Tektur is under the SIL Open Font License 1.1, and Px437 IBM VGA 8x16, from The Ultimate Oldschool PC Font Pack, under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
