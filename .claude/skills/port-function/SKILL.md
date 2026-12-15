---
name: port-function
description: Port one function of the original AceSpeeder_window.exe to the C++ port. Use when a task ports game logic from the original binary: decompile it with REA, rewrite it as clean C++20, test it.
---

# Port a function from the original

The original is the windowed program extracted from the player's installer (`extracted/acespeeder/AceSpeeder_window.exe`, unpacked as `docs/dev.md` says). Everything REA and Ghidra produce stays in git-ignored `analysis/`; decompiler output never goes into the repo, a commit message or a doc.

1. Understand it. Open the program with REA (`open_binary`; a saved Ghidra checkpoint brings back earlier names). Read the function's pseudo-code, and its assembly where the pseudo-code is unclear. Follow callers and callees until you know what it does, when it runs and which state it reads and writes.
2. Name what you learned in Ghidra (functions, globals, struct fields), so the next session starts from it.
3. Place it: `src/game` for simulation and rules (no SDL, no files, no OS headers), `src/assets` for file formats, `src/render`, `src/audio`, `src/platform`. One class per file, named after the class.
4. Write it as clean C++20 in the project's style (AGENTS.md, "Code"): our own names and structure, not the decompiler's. Keep the original's constants and order of operations where they shape how the game plays; a cleaner structure is fine when the game plays the same. Note the source in a comment: `// Original: 0x4197c0, save write`. Note an intended difference from the original in a comment too.
5. Test it in `tests/`, mirroring the source path: the normal case and the edge cases the original's code handles. Tests that need the player's files skip when they are absent.
6. Run `scripts/check.sh` until it passes.
7. Update `TODO.md`: what was ported (address, class and function), what is still unclear, the next step. Only a lasting fact about the original goes to `docs/original.md` or `docs/formats.md`.
