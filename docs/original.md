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
- The two programs have the same code. Apart from the time stamp in their headers, they differ only in the initial values of two variables, with the rest of their data, and the addresses the code uses for it, moved to fit: a flag that picks DirectDraw's windowed or exclusive fullscreen setup and shows or hides the mouse cursor, and the window's style (title bar and system menu, or a bare window). The windowed program keeps the fullscreen code behind that flag, so porting it loses no code. Both offer three sizes, 320 x 240, 640 x 480 and 800 x 600, chosen in the options and kept in the save file; in the windowed program the size is the window's inner size. The display setup passes 16 with each size, likely a colour depth of 16 bits per pixel; what it means in a window is not checked yet.
- `PDS.dll` (24,576 bytes, built 1999-01-29 with Visual C++ 6.0) is a small sound library: it plays sounds through DirectSound and reads WAV files through the Windows multimedia API. Its version resource gives version 1.00 and copyright year 1998. The game uses 8 of its 10 exported functions.
- `kbgm32.dll` (37,888 bytes, built 1999-02-05 with an older Microsoft linker, version 3.00, and a statically linked Microsoft C runtime) is a general-purpose MIDI player library; it also exports functions meant for Visual Basic. It plays music through the Windows multimedia API's MIDI output and its timer. The game uses 6 of its 22 exported functions.

Static, from `AceSpeeder_window.exe` (its main loop, clock, input, screens, random numbers and race clock) and `kbgm32.dll` (its timer), read with REA and Ghidra 12.2 and checked in the disassembly; 2026-12-15.

- The game runs on a fixed tick of 33 ms, about 30.3 ticks a second, timed by Windows' millisecond clock, its only clock. The main loop polls window messages without ever sleeping; whenever 33 ms or more have built up, it runs ticks until less than one tick of time is left and keeps that remainder for the next round. It runs at most 5 ticks in a row: after the fifth it resets to the present, dropping all the time still owed, remainder included. It draws one picture after those ticks and none without them, so the game never shows more than about 30 pictures a second, with no smoothing between ticks.
- Each screen restarts the clock when it finishes loading, so loading time is never made up with extra ticks.
- The MIDI library is opened at start-up with a 10 ms timer and closed at exit; while open, it asks Windows for a 10 ms timer resolution. On Windows XP the clock should then advance in steps of about 10 ms (not measured yet), so ticks would arrive 30 or 40 ms apart, 30.3 a second on average. If no MIDI device opens, the resolution stays at Windows' default.
- Input is read every tick from the keyboard and a joystick, and the previous tick's state is kept, so a key press can be told apart from a key held down. Directions come from the arrow keys, the numeric keypad or W, A, S and D, or from the joystick's axes; two button groups each take several keys and three of the first six joystick buttons; F1 to F5 have their own inputs.
- The game moves between seven states: start-up, an opening sequence of about 45 seconds that Enter skips, menu, race (which also plays replays back), a course demo in which the car appears to drive itself (not traced yet), a closing sequence of about 54 seconds that returns to the opening and follows every stage completed in the Racing mode, and exit. When the menu is left alone, an attract mode steps the course and machine on by a random amount each time and, every other turn, plays that course's replay; on the other turns, or when the course has no replay file, it shows the course demo.
- Random numbers come from the C runtime's generator, seeded once from the clock at start-up, so the sequence changes from run to run. The game uses them for a camera that picks among several kinds of shot around the course, particle effects, small random offsets to where the machines are drawn (likely only visual), course set-up (each of seven slots gets one of the eight machine models, likely the opponents'), the choice between two versions of the closing sequence, and the attract mode. No use was found in car physics or in how opponents drive.
- Race and lap times count ticks: each race tick adds 0.033 seconds, and times are shown in seconds and hundredths. When the 5-tick limit drops time, the race and its clock slow down together.

Static, from `AceSpeeder_window.exe` (every call it makes through Direct3D Retained Mode, DirectDraw, Direct3D and DirectInput, found in the disassembly and named from the interfaces' public declarations; 2026-12-15).

- Direct3D Retained Mode (DirectX 5 interfaces) is the game's renderer and its loader for `.x` model files, nothing more. The game works out every position and orientation itself and only hands them to Retained Mode for drawing: it never lets Retained Mode move an object, never reads an object's position or orientation back (the one exception is the light's direction, read so the light can be turned while some objects are drawn and then put back), never asks it to pick or cast rays, and uses none of its math functions. Car physics, collisions and the race therefore don't depend on it, and the port can replace it rather than imitate it.
- The visible course is built by the game itself, vertex by vertex and face by face, from data it already holds; the other models come from `.x` files. A few effects (such as the backfire flame) are drawn by the game's own code with Direct3D's immediate mode, from models it reads out of `.x` files.
- Each screen has one ambient and one directional light, both mid-grey. Each model sets its own shading: the course and the scenery (sky, ground, buildings, gates, tunnel, menu background) are drawn unlit and flat, the machines and a few title and opening models lit with Gouraud shading, the doors and several menu models lit and flat, and one model of the closing sequence as wireframe. Textures are filtered linearly. Blended transparency is on in the race, the course demo, the menu and the closing sequence, and off in the opening. The far clipping plane is at 20,000 units in the race and the course demo and 5,000 on the other screens. Fog is linear: from 1,000 to 5,000 units in the opening, and from 6,000 to 8,000 units in a dark purple on the race's course and objects.
- The game's math is its own: vectors, matrices and rotations built from the processor's sine, cosine and square-root instructions. No other transcendental function is used, so sine and cosine are the only functions the port's own math library needs beyond the exact ones.

Static, from `AceSpeeder_window.exe` (the code that reads and writes replays and the save file, the race code that records and plays replays, the menu's checks, and the functions that build each course, read with REA and Ghidra 12.2 and checked in the disassembly; formats in `docs/formats.md`; 2026-12-15).

- The car reads three inputs only: one button (held almost the whole race in every shipped replay, so most likely the accelerator), right and left. There is no brake. Replays record those three each tick and are played back as a normal race (format in `docs/formats.md`).
- At the start of a race, random numbers pick the opponents' looks and are used twice more in the set-up, for purposes not traced yet; no other use was found in the simulation.
- In a new save, all six Stage 1 courses are open and all eight machines can be chosen. In the Racing mode a stage is run as its six courses in a row; after the sixth the game gives the stage a rank and plays the closing sequence. A later stage opens once the one before it has a rank. The rank, A to F, compares the stage's total time with a set time for that stage, then goes one up or down with how many retries and how much power are left. Without the full-game flag, which the save file never holds (`docs/formats.md`), only Stage 1 and the first four machines are available.
- The courses are built by code in the program, not loaded from files; collision and the visible course both use what that code builds (`docs/formats.md`).

## Not yet checked

From a quick static look made before the project started. Phase 1 checks each item.

- The programs are a rebuild of version 1.00, first released on 2000-07-13.
