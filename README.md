# AceSpeeder port

A port of **AceSpeeder!** (version 1.00, the 2005 Windows rebuild) to macOS, iOS/iPadOS, Windows, Linux and Android, written from scratch in C++20 with SDL3. It aims to play like the original, responsive and with the same feel; it is not a 1:1 copy.

This is a personal project, not affiliated with AceSpeeder's authors.

## No game files here

This repository holds only our own code and notes. It contains no part of the original game: no executables, graphics, models, sounds, music, replays or data, and nothing extracted or converted from them. To build and play you need your own copy of the game (its installer, `acespeeder.exe`); the build reads the game's files from it on your machine.

## Building

On a Mac with Xcode, CMake and Ninja, put your copy of the installer at `originals/acespeeder.exe` and run:

```sh
./build.sh
```

It downloads the libraries it needs and takes the game's files out of your installer. Then it shows Microsoft's license for Arial Black, the font of the game's words: without your `yes` the game uses the copy that comes with macOS. Start the game with:

```sh
build/AceSpeeder/acespeeder
```

The other platforms come later. To work on the code, see [docs/dev.md](docs/dev.md).

## Playing

In the menu, left and right turn to the next choice, also while held, Enter goes on and Backspace goes back; in the settings up and down pick the row and left and right change it. The graphic setting works from the next race on and the screen size, which is the window's, from the next start on; the sound setting is heard at once. Enter skips the opening from its third second on.

A race starts with the fly-by, about 9 seconds in which the keys do nothing. Then Enter, Space or X pushes your machine (there is no brake) and left and right steer. Backspace pauses (in a replay Enter does too). F1 to F4 pick how far behind your machine the camera is; a replay picks its own views.

A gamepad works too, plugged in at any time: the left stick or the directional pad, A, X, the right shoulder or the right trigger to push, B, Y, the left shoulder or Back to go back. Start pauses a race and goes on everywhere else.

Alt and Enter, or F11, go into fullscreen and back, and so do a Mac's own ways. The game starts as it was last left: `window.txt` beside the save keeps that. The picture always has the original's shape, with black beside it where the window is wider or higher. While the window can't be seen at all, the game and its sound wait; while another window has the focus, only the sound effects go quiet.

Racing runs the six courses of a stage in a row; finish them all and the next stage opens, in Practice too. The save that keeps them, with the best times, is `savedata.dat` in `~/Library/Application Support/nivaldomcj/AceSpeeder/` on a Mac, in the original's layout: delete it to start afresh. The replays you save are beside it, as `replay_1_1.dat` and so on: delete one to see the shipped one again.

## License

Our code is under the [MIT License](LICENSE); its authors are listed in [AUTHORS](AUTHORS). The license grants no rights to AceSpeeder itself: the game, its files and its name belong to their authors.
