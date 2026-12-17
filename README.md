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

It leaves the game in `build/AceSpeeder/`. The other platforms come later. To work on the code, see [docs/dev.md](docs/dev.md).

## License

Our code is under the [MIT License](LICENSE); its authors are listed in [AUTHORS](AUTHORS). The license grants no rights to AceSpeeder itself: the game, its files and its name belong to their authors.
