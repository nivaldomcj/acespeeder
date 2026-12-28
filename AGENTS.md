# AceSpeeder port: rules for agents

A port of AceSpeeder! (the 2005 rebuild of version 1.00, Windows) to macOS, iOS/iPadOS, Windows, Linux and Android, in that order of priority. Rewritten in C++20 with SDL3, after studying how the original works. The goal is a game that plays like the original: responsive, never sluggish, with the same feel. It is not a 1:1 copy; its numbers may differ from the original's, but the platforms should not drift apart from each other.

Before any work, read `TODO.md` (local, never committed): progress, decisions and the next step. Read `AGENTS.local.md` too (local, never committed): notes about our own machines. What was decided and why is in `private/decisions.md` (local, never committed), one line per decision. An agent that reviews a diff reads none of them ("Never commit game material"). Working for the maintainer, whom `AUTHORS` names, in a clone or worktree that lacks these files, ask for them before running anything; other clones don't need them. In a new clone, run `scripts/setup.sh` once (docs/dev.md).

Those three files are not published. In anybody else's clone the rules about them and about the board don't apply; all others do. There a change is done when `scripts/check.sh` passes, or without a Mac what `docs/dev.md`, "Setup", names, and the new behaviour has tests; it comes as a pull request.

## Never commit game material

The repository is public, and what was pushed once can't be taken back: it stays free of copyrighted material.

- Never commit, push or upload the game's files or anything made from them: executables, DLLs, models, textures, sounds, music, replays, save files, text or data tables taken from the game, decompiler output, recordings or traces of the original, screenshots of it.
- One exception: the README's two pictures of the port, `before-after.webp` and `touch.webp` in `docs/pictures/`. The game's own terms aren't quoted either: `THIRD-PARTY-LICENSES.md` says in our words who holds which rights.
- They live in git-ignored folders: `originals/` (the player's copy), `extracted/`, `analysis/`, `captures/`, `private/`, and `game-files`, a folder or a link to one kept elsewhere. They leave this computer only for the AI that enlarges the textures, and for what `AGENTS.local.md` allows.
- An agent that reviews a diff (the `review` skill: Codex, Kimi, a Claude sub-agent) reads neither `TODO.md` nor `AGENTS.local.md`, and opens nothing in those folders, in `build/` (the game's unpacked data, the built apps) or in `.vm/`: what it reads may leave this computer.
- The game reads what it needs from the player's own copy, at build or run time.
- Constants we write while porting the logic (a top speed, a timer length) may live in code.
- Don't read or use other AceSpeeder ports or reimplementations. Our references are the original binary and its behaviour.

## Work

- `TODO.md` is the only board. Steps carry ladder numbers (4.2, 4.2.1), one line each, never renumbered; a dropped step stays on the board marked "dropped" and its number is not reused.
- A task is one board line: it fits one session and ends in one result that can be seen or tested. Before it starts, it is split into numbered steps under its line, the last of them its close (the `workon` skill).
- The maintainer names the next task (or says "next"). Never start one unasked.
- A task is done when `scripts/check.sh` passes, the new behaviour has tests, the `review` skill (`/ngpk:review`) has reviewed the diff and its confirmed findings are fixed, or closed where the maintainer decided so, `TODO.md` holds the result and the next step, `CHANGELOG.md` has its line, and the docs changed only if a lasting fact changed.
- One branch per task (`task/<number>-<slug>`), squash-merged into `main` as one commit. An agent commits, merges and pushes only when the maintainer says so.
- Commit messages follow Conventional Commits, with a short body saying what changed and why.
- `CHANGELOG.md` has one brief line for each finished task, with its number and date, so that a task named in a commit or a file can be looked up without the board. It is written in the task's own commit.
- No tags or releases. GitHub's issues and pull requests are for others; our own tasks stay in `TODO.md`.
- Improvements that change the game's behaviour (widescreen, higher resolutions, key remapping) wait until the game is playable; list them in `TODO.md`.

## Code

- Clang only, latest version: the latest Xcode's Clang on macOS and iOS, the latest LLVM elsewhere. No GCC or MSVC support.
- Names: `camelCase` for variables, parameters and members; `PascalCase` for classes, structs, enums, type aliases, template parameters, functions and methods (`car.TakeScreenshot()`); `UPPER_SNAKE_CASE` for constants and enum values. No prefixes (`k`, `m_`) or suffixes. Use `this->` where a parameter has a member's name.
- Files are named after their main class (`CarPhysics.hpp`, `CarPhysics.cpp`); folders are lowercase.
- In `src/`, each module is divided into folders by subject (`src/game/car`), and `tests/` the same way. `tools/` holds the programs that only development needs, each a module of its own (`tools/viewer`), with its tests in `tests/` like all others. A new file goes into the folder of its subject. Folders never need each other in a circle. The namespace is the module's (`ace::game`), whatever the folder; the extractor counts as a module (`ace::assets::extractor`). An include is a path from `src/`, `tests/` or `tools/`.
- When a name collides with a system macro (Windows `ERROR`, X11 `None`), rename it to something more specific; a trailing underscore only if no better name exists.
- The simulation gives the same results on every platform, so game logic uses only what is exact everywhere: `float`, `double` and integers (no `long double`); `+ - * /`, `sqrt`, and the exact functions `floor`, `ceil`, `trunc`, `round`, `fmod`, `abs`, `fmin`, `fmax`. Everything else (trigonometry, `pow`, `exp`, `log`, `hypot`...) comes from our own `ace::math`, written or taken from a portable library when first needed, because each platform's C library rounds it differently. Random numbers come from our own generator and distributions, never `<random>`'s distributions, which differ between standard libraries. The build keeps `-ffp-contract=off` and no fast-math flags, and game logic uses no explicit fused multiply-add (`std::fma`, FMA intrinsics).
- Addresses in the original go in comments only: `// Original: 0x4197c0, save write`. The one exception is the extractor (`src/assets/extractor`), which reads the courses and texts out of that program, and the remix's courses out of its own, by address.
- No copyright or license header lines in files: `LICENSE` and `AUTHORS` cover them.

## Skills

The procedures come from a skill kit, the public repository `nivaldomcj/nivas-game-port-kit`, shared by several ports: Claude Code has it as the plugin `ngpk` (`/ngpk:<skill>`, named in `.claude/settings.json`), other agents read its `SKILL.md` files in a clone of it when a task matches. The kit holds the method; this project's commands, folders and files for each skill are in `docs/dev.md`, "For the shared skills". A lesson that holds for every port goes into the kit, one that holds here goes into that section.

- `workon`: one task of the board from its number to a change ready for the maintainer to try (`/ngpk:workon <number>`): split into steps first if it has none (`--split` only splits), each step by the skill that fits, then the full check and the review.
- `wrapup`: the end of that task, when the maintainer types `/ngpk:wrapup`: its commit, the squash merge into `main`, the push and the board. An agent never starts it.
- `port-function`: port one function of the original: decompile it with REA, rewrite it as clean C++20, test it.
- `feel-check`: compare how the port plays with the original, on the measured feel list.
- `gpu-shaders`: write or change a shader or a pipeline for SDL3's GPU API.
- `simulation-tests`: whole played games, recorded fingerprints and the same bits on every platform.
- `git-commit`: a Conventional Commits commit on the task branch, when the maintainer says so.
- `verification-before-completion`: no claim that something is done, fixed or passing without fresh evidence.
- `systematic-debugging`: root cause before any fix; stop and ask after three failed fixes.
- `tdd`: test-first work outside porting.
- `review`: a task's diff reviewed by Codex, Kimi and a Claude sub-agent at once, each finding verified before it is fixed.

The binary is read with REA (`reverse-engineer-anything`).

## Docs

- `README.md`, `CHANGELOG.md` (one line per finished task), this file, and in `docs/`: `how-to-play.md` (for players), `original.md` (how the original works), `formats.md` (its file formats), `dev.md` (building and tools).
- Decisions go to `private/decisions.md`, one line each. Code comments and the published docs give the reason themselves where one is needed, and don't point there.
- Files say why something is as it is, not who asked for it or allowed it; that goes to `private/decisions.md`.
- Nothing about our own machines (their security, network, VMs or accounts) goes in a committed file: it goes in `AGENTS.local.md`.
- Write only what the code can't say. No per-step docs: progress and results go to `TODO.md`.
- Markdown is never hard-wrapped: one paragraph per line.
