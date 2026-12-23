# AceSpeeder port

A port of **AceSpeeder!** (version 1.00, the 2005 Windows rebuild) to macOS, iOS/iPadOS, Windows, Linux and Android, written from scratch in C++20 with SDL3. It aims to play like the original, responsive and with the same feel; it is not a 1:1 copy.

This is a personal project, not affiliated with AceSpeeder's authors.

## No game files here

This repository holds only our own code and notes. It contains no part of the original game: no executables, graphics, models, sounds, music, replays or data, and nothing extracted or converted from them. To build and play you need your own copy of the game (its installer, `acespeeder.exe`); the build reads the game's files from it on your machine.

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

## Playing

In the menu, left and right turn to the next choice, also while held, Enter goes on and Esc or Backspace goes back; in the settings up and down pick the row and left and right change it. The graphic setting works from the next race on, all others at once; it says what is drawn besides the road and the machines: the sky (SKY), the gates and buildings (OBJ), the searchlights (LIT), and the soft light around flames, pads and lamps, with the flames' light on the road (GLOW). Resolution is the window's size; when you pull the window to another size or maximize it, the row shows that one, and picking a size again goes back to a window of it, also from fullscreen. Display goes into fullscreen and back, and Start Maximized is for the game's next start in a window; a phone or tablet has none of these three rows. Enter skips the opening from its third second on. The menu opens on the race you picked last, also after a new start.

A race starts with the fly-by, about 9 seconds in which the keys do nothing. Then Enter, Space or X pushes your machine (there is no brake) and left and right steer. Esc or Backspace pauses (in a replay Enter does too). F1 to F4 pick how far behind your machine the camera is; a replay picks its own views.

On a phone or tablet the game is played in landscape. Swipe in the menu to turn to the next choice or to change a setting, and leave the finger there to go on turning; tap to go on, and the arrow in the corner goes back. In a race the left thumb steers, with the two arrows or anywhere on the left half of the screen, and can slide from one side to the other without letting go; the right thumb pushes. The buttons in the upper corners change the camera and pause; in a replay a tap pauses. Leaving the app in a race pauses it. The buttons go away while you use a gamepad or a keyboard. Android's own way back, a swipe from the side or a button, goes back in the menu too, pauses a race, and leaves the game from its title.

A gamepad works too, plugged in or switched on at any time: the left stick or the directional pad steer and turn the menu; A, X, the right shoulder or the right trigger push; B, the left shoulder or Back go back. Y goes back in the menu and changes the camera in a race. Start pauses a race and goes on everywhere else. On a PlayStation gamepad A is Cross, B Circle, X Square, Y Triangle, Back Share and Start Options. When the gamepad you play with is gone in a race, by an empty battery or a pulled cable, the race pauses.

In a race the gamepad you play with vibrates when your machine hits a wall or another machine, lands, goes over a boost pad, a jump or a ramp, or explodes; a hit is felt on its side. A phone played by touch vibrates too, if it has a motor; tablets have none as a rule. Vibration in the settings turns it off. On Android 10 and 11 a gamepad connected by Bluetooth can't vibrate.

Alt and Enter, or F11, go into fullscreen and back, and so do a Mac's own ways. The game starts as it was last left. The picture fills the window, however wide it is, showing more to the sides than the original; only a window higher than 4:3 has black above and below it. Picture in the settings brings back the original's 4:3. Smooth Edges starts at 2X; 4X is smoother still and asks more of the graphics chip, and off, edges have steps and what is far away flickers, as in the original. FPS Counter shows in the bottom right corner how many pictures a second you really see; your screen's own rate is the most there can be. While the window can't be seen at all (on Windows: while it is minimized, or the screen is locked or asleep; on Linux a minimized game can play on for three seconds), the game and its sound wait; while another window has the focus, only the sound effects go quiet. Coming back to a PC with Windows or Linux that was locked or asleep, you find a race in its pause.

Racing runs the six courses of a stage in a row; finish them all and the next stage opens, in Practice too. The remix's stages, Remix 1 to 3 with four courses each, follow Stage 6: the first opens when you have finished that one. The save that keeps them, with the best times, is `savedata.dat` in `~/Library/Application Support/nivaldomcj/AceSpeeder/` on a Mac, in `%APPDATA%\nivaldomcj\AceSpeeder` on Windows and in `~/.local/share/nivaldomcj/AceSpeeder/` on Linux (on a phone or tablet it goes with the app), in the original's layout without its options. Beside it `settings.ini` keeps the settings, the window's size and the race picked last, a `name = value` line each. The remix's times and ranks have a save of their own there, `savedata_remix.dat`. Delete the saves to start afresh, and the settings to have the first ones again. The replays you save are beside them, as `replay_1_1.dat` or `replay_remix_1_1.dat` and so on: delete one to see the shipped one again.

## License

Our code is under the [MIT License](LICENSE); its authors are listed in [AUTHORS](AUTHORS). The license grants no rights to AceSpeeder itself: the game, its files and its name belong to their authors.

The build downloads libraries, fonts and a sound bank that others made; [THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md) names each with its license. Among them, the music plays with the instruments of [GeneralUser GS](https://www.schristiancollins.com/generaluser) by S. Christian Collins, the game's words are drawn with [Tektur](https://github.com/hyvyys/Tektur) by Adam Jagosz, under the SIL Open Font License 1.1, and the start message with Px437 IBM VGA 8x16 by VileR, from [The Ultimate Oldschool PC Font Pack](https://int10h.org/oldschool-pc-fonts/), under the [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) license.
