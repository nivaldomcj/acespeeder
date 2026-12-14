# The original game

What we port, and what we know about it. Facts here are checked, or marked as not yet checked.

## The reference copy

| What | Value |
|---|---|
| Installer | `acespeeder.exe`, 2,616,058 bytes |
| SHA-256 | `691399f076f114b76185c9560719e36db3246f8f3cece33ac168e45226533f73` |
| Format | PE32 executable, Windows GUI, Intel 80386 |

From this installer we port only `AceSpeeder_window.exe`, the windowed program. The fullscreen program in the same installer is compared with it, not ported on its own. No other version of the game is supported.

## Not yet checked

From a quick static look made before the project started. Phase 1 checks each item.

- The installer is an EXEpress 4.10 self-extractor with an embedded CAB holding both programs, `PDS.dll`, `kbgm32.dll`, `.x` models, BMP textures, MIDI music, WAV effects, replay `.dat` files and English and Japanese manuals.
- Both programs were built on 2005-10-09: a rebuild of version 1.00, first released on 2000-07-13.
- The windowed program uses DirectDraw, Direct3D Retained Mode (`d3drm.dll`) and DirectInput; `PDS.dll` uses DirectSound; `kbgm32.dll` plays MIDI through the Windows multimedia API.
- A new save unlocks all six Stage 1 courses and all eight machines; each later stage opens when the previous one is cleared; 36 courses in all.
