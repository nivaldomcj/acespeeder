# The original game

What we port, and what we know about it. Facts here are checked, or marked as not yet checked.

## The reference copy

| What | Value |
|---|---|
| Installer | `acespeeder.exe`, 2,616,058 bytes |
| SHA-256 | `691399f076f114b76185c9560719e36db3246f8f3cece33ac168e45226533f73` |
| Format | PE32 executable, Windows GUI, Intel 80386 |

From this installer we port only `AceSpeeder_window.exe`, the windowed program. The fullscreen program in the same installer is compared with it, not ported on its own. No other version of the game is supported.

The other installer we know, `acespeederremix.exe` (2,710,580 bytes, SHA-256 `03c992c847712a63a8399ae666cfb3ef507acc4b74b469269200aa4af46f6390`), is a different edition on the same engine: 12 courses (3 stages of 4) instead of 36, three textures redrawn in 2002, and programs built on 2005-09-25 with less code. Of the 169 files both installers hold, 162 are identical, all models included; neither installer is a superset of the other.

## Checked

Static, from both installers (cabextract 1.12, file hashes and the programs' PE headers, 2026-12-15).

- The installer is an EXEpress CX self-extractor with one embedded CAB of 205 files: models, textures, sounds and music (counted by type in `docs/formats.md`), 36 `.dat` files named as replays by stage and course (6 by 6), both programs, `PDS.dll`, `kbgm32.dll`, English and Japanese HTML manuals, a text file and a web link.
- The English manuals give the counts: 8 machines and 36 courses in this installer, 8 machines and 12 courses in the remix.
- Both programs were built on 2005-10-09. They are the same size (331,776 bytes), with the same sections and the same imports: DirectDraw, Direct3D Retained Mode (`d3drm.dll`), DirectInput, `PDS.dll`, `kbgm32.dll`, and Windows' kernel, user, GDI and multimedia libraries.

Static, from `AceSpeeder_window.exe`, `AceSpeeder_fullscreen.exe`, `PDS.dll` and `kbgm32.dll` as extracted from `acespeeder.exe` (PE and Rich headers read with Python, function inventories from REA with Ghidra 12.2, a byte comparison of the two programs, and the code that reads the values they differ in, read with REA; 2026-12-15).

- Both programs were compiled with Visual C++ 6.0 (compiler and linker build 8168, the original release's build, per their Rich headers), with the C runtime linked in statically. Ghidra finds 485 functions with code in each, at the same addresses: 314 of the game's own, followed by 171 of the runtime.
- The two programs have the same code. Apart from the time stamp in their headers, they differ only in the initial values of two variables, with the rest of their data, and the addresses the code uses for it, moved to fit: a flag that picks DirectDraw's windowed or exclusive fullscreen setup and shows or hides the mouse cursor, and the window's style (title bar and system menu, or a bare window). The windowed program keeps the fullscreen code behind that flag, so porting it loses no code. Both offer three sizes, 320 x 240, 640 x 480 and 800 x 600, chosen by a setting not traced yet; in the windowed program the size is the window's inner size. The display setup passes 16 with each size, likely a colour depth of 16 bits per pixel; what it means in a window is not checked yet.
- `PDS.dll` (24,576 bytes, built 1999-01-29 with Visual C++ 6.0) is a small sound library: it plays sounds through DirectSound and reads WAV files through the Windows multimedia API. Its version resource gives version 1.00 and copyright year 1998. The game uses 8 of its 10 exported functions.
- `kbgm32.dll` (37,888 bytes, built 1999-02-05 with an older Microsoft linker, version 3.00, and a statically linked Microsoft C runtime) is a general-purpose MIDI player library; it also exports functions meant for Visual Basic. It plays music through the Windows multimedia API's MIDI output and its timer. The game uses 6 of its 22 exported functions.

## Not yet checked

From a quick static look made before the project started. Phase 1 checks each item.

- The programs are a rebuild of version 1.00, first released on 2000-07-13.
- A new save unlocks all six Stage 1 courses and all eight machines; each later stage opens when the previous one is cleared.
