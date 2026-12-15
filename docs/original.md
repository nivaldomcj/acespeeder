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

## Not yet checked

From a quick static look made before the project started. Phase 1 checks each item.

- The programs are a rebuild of version 1.00, first released on 2000-07-13.
- `PDS.dll` uses DirectSound; `kbgm32.dll` plays MIDI through the Windows multimedia API.
- A new save unlocks all six Stage 1 courses and all eight machines; each later stage opens when the previous one is cleared.
