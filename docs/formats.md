# File formats

How the original's files are stored, as far as we know. Each section says how it was checked.

## The installer

Static, from `acespeeder.exe` (2026-12-15).

- An EXEpress CX self-extractor: a Windows program with a Microsoft Cabinet (CAB) appended at the end. The CAB starts at byte 208,996 and runs to the end of the file. The program's own code is not needed to read it.
- The CAB has one CAB folder (`CFFOLDER`, a single compressed stream) holding all 205 files, compressed with LZX, window size 2 MiB (`typeCompress` 0x1503), in 229 blocks.
- The stream was packed with LZX's E8 call translation on: the four bytes after each E8 byte (an x86 call) are stored as an absolute address, and an unpacker has to turn them back, or the programs come out damaged. Checked with our own extractor, whose 205 files are the same as cabextract's (2026-12-17).
- Its header flags a next cabinet named `package.cab`, which doesn't exist, and so cabextract warns about it. No file continues into it (every file's folder index is 0), so nothing needs to be loaded from it, but a reader must still skip the header's two next-cabinet strings, which come before the folder table.

## The game's files

Static, from the 205 files extracted by cabextract (2026-12-15). Each format gets its own section below once we have read its contents.

| Files | Format |
|---|---|
| 57 `.x` models | DirectX text format: 36 version 3.2 (`xof 0302txt 0064`), 21 version 3.3 (`xof 0303txt 0032`) |
| 84 `.bmp` textures and pictures | Windows BMP, 40-byte header, 24 bits per pixel, uncompressed, bottom-up; one has an unused palette before its pixels, so a loader has to use the offset in the header; from 8 x 8 to 420 x 180 pixels (see Pictures below) |
| 36 `.dat` replays | text with LF line ends (see Replays below) |
| 12 `.wav` effects | PCM, mono, 22,050 Hz: 11 of 8 bits, 1 of 16 bits (see Sounds below) |
| 8 `.mid` tunes | Standard MIDI files, 480 ticks per quarter note: 5 of type 1 (18 tracks), 3 of type 0 (see Music below) |

## Replays

Static, from `AceSpeeder_window.exe` (the code that reads, writes, records and plays replays, read with REA and Ghidra 12.2 and checked in the disassembly) and a script that decodes all 36 shipped replays by those rules; 2026-12-15.

- Besides the machine and the race time, a replay holds only the player's inputs, one entry per race tick: no positions, no opponents, no random seed. Playing one back runs the race again with those inputs in place of the player's, so it shows the same race only if the simulation does exactly what the original did.
- The name is `replay_<stage>_<course>.dat`, both counted from 1. Saving a replay after a race writes the same name, so it replaces the replay that shipped for that course. The remix's are `replay_remix_<stage>_<course>.dat`, in the same format, and so are ours of its courses.
- The file is text, one whole number per line, except the second line, which is a decimal with six places. The program writes it in binary mode, so lines end in LF; all 36 shipped files do. The lines are:
  1. the machine, 0 to 7; playback uses it instead of the player's choice;
  2. the race time in seconds;
  3. the number of runs that follow;
  4. the runs, one per line: run length × 10 + input code.
- In the port a line can follow the runs: `steering` and how sharply the machine turned, in percent of the original's, such as `steering 125`. The port's machines don't all steer the same, and with another steering the same inputs would lead somewhere else. Without the line it is 100, as in every file of the original's, whose reader stops after the runs and never sees the line.
- After that a line can say how strong the machine was: `strength` with its top thrust, its boost and its jump, such as `strength 2.8 10 5` (the original's are in `docs/original.md`: the thrust in "Feel", "Top speed", the other two under "Checked", with the boost pads and jumps). It is there for every race driven with the port's own machines; without it they are as strong as in the original. A version of the port from before it refuses the file.
- After that, a replay of a race with the brake, which the original doesn't have, has the line `brakes` and how many ticks went by without it and with it, in turn, up to the last one with it: `brakes 120 15 300 8`. The runs' codes say nothing of it. The original would play such a file without the brake, and a version of the port from before it refuses the file.
- The input code packs the only three inputs the car reads: code = 4 × button + 2 × right + left, each 0 or 1. Steering left and right together never occurs in the shipped files.
- The runs add up to one tick more than the race time counts, because the tick that crosses the finish line is recorded but not timed.
- The reader trusts the file. There is room for 10,000 ticks (330 seconds) and the unpacking goes through room for 1,002 runs, and neither limit is checked; a run longer than 3,276 ticks doesn't fit its number. The shipped files stay far inside these limits, and no race can pass the first: the longest time limit ends one after some 5,330 ticks. A player who taps the keys without a break could pass the second. A missing file loads as an empty replay.

## The save file

Static, from `AceSpeeder_window.exe` (the code that sets the defaults, reads and writes `savedata.dat`, and the code that uses each field), 2026-12-15. No save file ships; the game makes one at its first start.

- `savedata.dat` is text, one number per line, 86 lines, written in text mode (CRLF on Windows). In order:
  1. 36 pairs, stage by stage and course by course: the best race time, then the best lap time, in seconds with six decimals; 999.99 means none yet.
  2. The best rank of each of the 6 stages: 0 is rank A, 5 is rank F, 6 means the stage was never finished.
  3. The attract mode's machine, then its course (0 to 35).
  4. The options: graphic detail (which of sky, scenery and lighting are drawn), music on or off, sound effects on or off, one value nothing reads, the screen size in use, and the screen size chosen (0 for 320 × 240, 1 for 640 × 480, 2 for 800 × 600). A new choice takes effect at the next start.
- Without a file the game uses its defaults (no times, no ranks, all options on, 640 × 480) and writes them out. The reader doesn't check what it reads. At start-up the game loads the file once before setting the defaults and then writes it back, so the fields a short file lacks end up as 0 (no best time can be beaten, missing stage ranks become rank A, sound and music off, 320 × 240), and are saved that way.
- Each whole number is read into a field of two bytes with a store of four, so each store spills into the next field. Because the attract mode's course is read after its machine and right before it in memory, the machine always loads as 0. Nothing else is lost.
- The full-game flag and the password of the shareware edition are not saved; the reader always sets the flag.
- The port writes only the first 80 lines, the progress. The options, with the port's own settings, are in `settings.ini` beside it (below). When there is no `settings.ini` yet, the options come from the six last lines of a save that has them, the original's or an older port's.
- The remix keeps a file of its own, `savedata_remix.dat`, with the same 86 lines. Of the 36 pairs it uses the first four of each six in the first 18, and of the ranks the first three; the attract mode's course is 0 to 11, stage × 4 + course (static, from its windowed program, 2026-12-22). The port keeps the remix's progress in the same file and layout, the first 80 lines, and only touches it when its data has the remix, or when the player deletes the saved game, which removes it.

### The port's settings

`settings.ini` is an INI file of the port's, one `name = value` line each.

| Part | Lines |
|---|---|
| `[sound]` | music, effects |
| `[screen]` | graphics, glow, wide, smooth, size, window, picked, fullscreen, maximized, camera, map, skipintro, textures, skylight, reflections, shadows, speed, smoke |
| `[custom]` | the player's own graphics while a preset is on, with the same lines as the graphics have in `[screen]`: graphics, smooth, glow, textures, skylight, reflections, shadows, speed, smoke |
| `[controls]` | vibration |
| `[menu]` | the race picked last |

These are the port's own and in no save:

| Line | Values | Without the line |
|---|---|---|
| `glow`, `wide` (the wide picture) and `vibration` | on or off | on |
| `smooth`, the smooth edges | off, 2x or 4x | 2x |
| `textures` | enlarged or original | enlarged |
| `skylight` and `reflections`, the sky's light and its reflection | on or off | on |
| `shadows` | off, legacy, soft, machines or everything | machines |
| `speed`, the speed effects | off, soft or strong | a preset stays the preset it is, the original's look has none, and any other graphics have them at soft |
| `smoke`, the damage smoke | on or off | the original's look has none, any other graphics have it |
| `camera`, its view | near, normal, far or very far | normal |
| `map`, the map in a race | on or off | on |
| `skipintro`, a start straight on the title | on or off | off |

- The settings' Quality has no line, as it follows from the others.
- `graphics` keeps the original's numbers, 0 to 7, which stand for the sky, the scenery and the searchlights together; the settings have a row for each.
- `size` is the picked one of the original's three, by its 4:3 name also when the picture is wide. It is empty once the player has pulled the window to another size or maximized it. Then `window` has the size it opens with, such as `window = 1100x640`, and `picked` the one picked before; both are empty otherwise. Fullscreen changes none of the three.
- `maximized` is whether the game starts so, not whether it was left so.
- A picked stage of the remix is written as the menu names it, `stage = remix 2`.
- Until 2026-12-25 one line, `look`, stood for all of the look: `look = original` still means the original's textures, light and shadows, where those have no lines of their own.
- Other lines are skipped, such as the `fps` of an older file.

## Courses

Static, from `AceSpeeder_window.exe` (the code that sets up a race and its callers, and a script over the disassembly of all 72 course functions), 2026-12-15. Checked against the running game, 2026-12-17: the 36 track functions, run in a CPU emulator at 53 bits, write exactly the data read from the game's memory during a race on each course, apart from the five leftover values below.

- No course file ships. Each of the 36 courses is compiled into the program as two functions, which write the course from constants in their code; a switch on stage and course picks them.
- The first function builds the track. Each course is a closed loop of control points, at most 30. Each point has a position on a coarse grid (scaled to world units), a height, a bank angle in steps of about 5 degrees (the code takes pi as 3.14), and a cross-section kind that sets the shape of the floor and walls and the kind of each surface. The function then marks zones on the track (at most 16, each a stretch of track and a strip across it, of three kinds: boost pad, jump and ramp flight, the last with two points of its curve and its length in ticks; what they do is in `docs/original.md`) and sets the course's laps, its base time (the time limit is 1.5 times it, and the race ends 2 seconds after the limit), the place on the track where the player starts, a time in seconds that, with the base time, the laps and the number of segments, sets how far ahead the opponents start, its scenery set (one of three skies, grounds and track textures), its music and its camera.
- The second function places scenery beside the track: up to 16 gates and up to 24 buildings, each with its model, a position along the track, a sideways offset, a scale with one axis stretched, and for gates whether they lean with the road's slope and how much they turn each tick, or for buildings how far they are turned about their own axis (a few are; the others are at 0). Buildings stand at height 0, whatever the height of the road (corrected 2026-12-17).
- The visible course mesh, collision and car physics all use these points, cross-sections and zones. The game builds the mesh itself; an unused branch of that code would instead load prebuilt course meshes, which don't ship.
- For a build-time tool, these functions are not regular: the compiler laid out each one differently (36 different instruction sequences among the 36 track functions, constants often passed through registers), and 8 of the 72 do extra work (computed values, one course built with sine and cosine). The track functions and the small builders they call run only 44 different x86 instructions, so the port's build has an interpreter for that set: it runs the builders too, and replaces only the two functions that load the gates' and buildings' models, noting what they are asked for. Its tracks equal the data read from the running game on all 36 courses (2026-12-17). It has to calculate in `double` and store `float`, as the original does (`docs/original.md`): at 24 bits the sine and cosine course comes out different. Each track function also writes five values that depend on whatever the memory held before, past the last point in use (the position and bank of one point, and the length of the stretch that leads to it); they are not course data.

## Models

Static, from the 57 `.x` files (a tokenizer that parses each one and checks every count it declares) and from how the program loads them, 2026-12-15.

- Each file is DirectX text format and holds exactly one mesh, with normals, texture coordinates and a material list; 21 also have face wraps, all off. Version 3.2 files end lines in CRLF, version 3.3 files in LF. Every declared count matches what follows. One file defines a material at the top level and refers to it by name.
- Faces are polygons with 3 to 8 corners, mostly triangles and quads, so a loader has to split them into triangles. Many are not quite flat, and 28, on five models, have a corner pointing inwards. Retained Mode splits every face into a fan of triangles from its first corner, also the six of those where that fan folds over itself (seen on two machines on Windows XP, 2026-12-17).
- The material list gives one material for each face, or, in 11 files, a single one that counts for every face (2026-12-17).
- Materials name their textures by file name: 69 references to 63 names, all BMP; every one that ships is a power-of-two size. The program gives Retained Mode no texture callback, so it loads them from the game folder by name. Five models name a texture that doesn't ship. Three are effect models whose faces the game reads and textures itself; one is loaded through Retained Mode without it (how it looks then is not checked yet); the fifth is the unused model below.
- Retained Mode takes the bottom row of a texture that a model file names as its top (v = 0), so those pictures are stored upside down: lettering in them reads right only once flipped. The textures the game loads itself, the road's, the effects' and the 2D pictures, are stored upright (seen in the files, on the title screen and on the courses, 2026-12-17).
- One model is never named by the program and seems unused.
- Four faces of `build5.x` have normals that point along them or into the building. The original doesn't show it, as it draws the course's models unlit.
- A loader needs the mesh, normals, texture coordinates, material list, materials, texture names and material references; it can skip the template declarations, the header and the face wraps.

## Pictures

Static, from the program's picture loader and the nine BMP files it loads as 2D pictures, 2026-12-15.

- Nine BMP files are 2D pictures rather than textures: they are copied onto the screen, not mapped onto models, and their sizes need not be powers of two. The program loads each at a size it chooses, which matches the file except for two small one-colour pictures that it stretches.
- Five are sheets of cells of equal size in one row or one column; the program defines the cells, the file doesn't.
- The program draws seven of them with black as the transparent colour. Six hold pure black and one other colour each, with nothing in between, so keying exact black is enough; the seventh, a bar, has no black at all.

## Sounds

Static, from the 12 WAV files (a script that reads every chunk), the sound library's loader in `PDS.dll` and the game's calls to it, 2026-12-15.

- Each file is RIFF/WAVE with uncompressed PCM, mono, at 22,050 Hz: 8-bit unsigned samples in 11 files, 16-bit signed in one. Three files have an 18-byte format chunk followed by a `fact` chunk; a loader reads the format and data chunks and skips the rest. The library accepts uncompressed PCM only.
- The game loops three of them: the engine and the low-power warning, which both end close to the value they start with and so loop without a click, and a file of pure silence.

## Music

Static, from the 8 MIDI files (a script that decodes every event) and from the MIDI library's player in `kbgm32.dll`, 2026-12-15.

- Standard MIDI files at 480 ticks per quarter note: five of type 1 with 18 tracks over all 16 channels, three of type 0. Each file keeps one tempo throughout.
- They use notes, program changes with bank select, controllers (volume, pan, expression, modulation, the reverb and chorus sends, and in the type-1 files two sound controllers and a variation send) and, in one file, pitch bend at the default range. Every file starts with a General MIDI System On message; the type-1 files send a Yamaha XG System On half a beat later. There is no other SysEx, and no RPN or NRPN. At most 16 notes sound at once. Four files ask for a volume of 128 or 130, above MIDI's 127; our reader makes it 127 (what the original's synthesizer did with it is not checked).
- Drums play on channel 10, with the kit chosen by program number. The three type-0 files also select bank 127 for their drums, and one of them uses bank 127 on another channel for a second drum part, which only an XG synthesizer plays as drums.
- The type-1 files hold two markers, 'Setup' at the start and 'Start' one bar in; their first notes come two beats in, inside that bar. The player ignores the markers: when the last track ends, every track starts again from the beginning of the file, so each pass replays the silence before the first note (one and a half to four beats). Every file's last note ends within a few hundredths of a second of its end of track.
