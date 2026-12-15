# File formats

How the original's files are stored, as far as we know. Each section says how it was checked.

## The installer

Static, from `acespeeder.exe` (2026-12-15).

- An EXEpress CX self-extractor: a Windows program with a Microsoft Cabinet (CAB) appended at the end. The CAB starts at byte 208,996 and runs to the end of the file. The program's own code is not needed to read it.
- The CAB has one CAB folder (`CFFOLDER`, a single compressed stream) holding all 205 files, compressed with LZX, window size 2 MiB (`typeCompress` 0x1503), in 229 blocks.
- Its header flags a next cabinet named `package.cab`, which doesn't exist, and so cabextract warns about it. No file continues into it (every file's folder index is 0), so nothing needs to be loaded from it, but a reader must still skip the header's two next-cabinet strings, which come before the folder table.

## The game's files

Static, from the 205 files extracted by cabextract (2026-12-15). Each format gets its own section when we read its contents.

| Files | Format |
|---|---|
| 57 `.x` models | DirectX text format: 36 version 3.2 (`xof 0302txt 0064`), 21 version 3.3 (`xof 0303txt 0032`) |
| 84 `.bmp` textures | Windows BMP, 40-byte header, 24 bits per pixel, uncompressed, bottom-up; from 8 x 8 to 420 x 180 pixels |
| 36 `.dat` files, named as replays | text with CRLF line ends |
| 12 `.wav` effects | PCM, mono, 22,050 Hz: 11 of 8 bits, 1 of 16 bits |
| 8 `.mid` tunes | Standard MIDI files, 480 ticks per quarter note: 5 of type 1 (18 tracks), 3 of type 0 |
