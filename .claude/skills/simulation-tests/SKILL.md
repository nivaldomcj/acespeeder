---
name: simulation-tests
description: Test the game's simulation as a whole: played games, recorded fingerprints and the same bits on every platform. Use when adding or changing state in src/game, when "a played game goes the same way on every platform" fails, when two builds or machines disagree, or when a test needs a whole race.
---

# Test the simulation as a whole

The simulation gives the same bits on every platform (AGENTS.md, "Code"), so a whole game can be boiled down to one number and compared exactly. Unit tests say what a rule does; these say that nothing else changed and that no build differs.

## The parts

- `game::Game` runs without SDL, files or real time: `Advance` once for each tick with the controls held, `GiveCourse` when `NeededCourse` asks.
- `Game::StateFingerprint()` stands for everything that decides how the game goes on. Each class with state has an `AddTo(Fingerprint&)`.
- `game::GameRunner` turns real time into ticks, controls and loaded courses. The app and the tests share it.
- `tests/game/GamePlayer.hpp`: a `Script` of controls, tick by tick, and `Play`, which runs it through a `GameRunner` at a given frame length and returns one fingerprint of the state before every tick, and the kinds of screen it came to.
- `tests/game/PlayedGameTest.cpp` holds the recorded game. `tests/game/MadeCourse.hpp` is a course of our own; `PlayerCourses()` reads the 36 real ones and skips without the player's copy.
- `tests/game/Scout.hpp` drives the real courses, looking a little ahead; `StageTest.cpp` finishes every stage with it, from the menu to the closing.
- `scripts/compare-builds.sh` plays the same games in the debug build on the Mac's own processor, in an optimized build for Intel, in one for the iPhone simulator, with Wine in the one for Windows and with Docker in the one for Linux, and compares them. `scripts/check.sh` runs it.

## When you add state

1. Add every new field to its class's `AddTo`, one by one. Never add raw memory: the gaps between fields hold anything. Leave out only what merely shows (nothing the simulation reads). A field forgotten here is a difference nobody sees.
2. Put tests of simulation code in `ace_game_tests`, not `ace_tests`: it builds without SDL, which is what makes the Intel build quick.
3. Extend the script in `PlayedGameTest.cpp` so that the new logic runs in it, and check that it does (`Played::screens`, or a check of your own). A recording that never reaches the new code proves nothing.

## When the recorded fingerprint changes

1. Say why before touching the number. Expected: the game's logic, the state or the script changed. Anything else (a refactoring, a compiler update) is a bug: find the first tick that differs by printing `StateFingerprint()` at every tick in both versions, then the field.
2. If it is expected, run `scripts/compare-builds.sh` first, then record the new number. Never record a number that only one build gives.
3. Never record from a build with a failing unit test.

A recording guards against drift; it doesn't say the game is right. What is right comes from the original: use its measured values (`docs/original.md`, "Feel") with their tolerances, as `FeelTest.cpp` does.

## When two builds disagree

The usual causes, most likely first: a function outside the allowlist in AGENTS.md (`std::sin`, `std::pow`, `std::hypot`), a `<random>` distribution, an uninitialized field, the order of an unordered container or of two calls in one expression, a conversion from a float too large for the integer, a fused multiply-add. Compare tick by tick as above.

## Frame rate

A frame rate must never reach the simulation. `GameRunner` turns time into ticks, so anything that depends on real time belongs there and not in the app, where no test sees it. Pictures between two ticks come from `Motion::At`, which only reads. Every tick calls `MoveTo` or `JumpTo` on everything that moves, even when it stands still. Use `JumpTo` for a cut: a new camera view, a car put back on the road.

## Catch2

- Don't put `SECTION` in a loop: only the first round runs all of them. Use `GENERATE`.
- In a loop, write `CHECK(!x)`, not `CHECK_FALSE(x)`: clang-tidy's analyzer reports Catch2's own code there.
- A test tagged `[.name]` is hidden: it runs only when asked for by its tag. `[.fingerprints]` prints what `compare-builds.sh` compares. Tests run in random order: give `--order decl` when the order of what they print matters.

## Next to the original

`tests/game/CarReferenceTest.cpp` compares the car with the original's own, down to the last bit. Its references are local files in `analysis/phase2/car/`, skipped without them; `analysis/phase2/tracer/car.py` makes them and says how.

- `recorded.bin`: pairs of ticks from recordings of the running game. `emulated.bin`: the same from the original's code in an emulator, with the car thrown about on all 36 courses, for what no recording shows (falls, gaps, odd hits). Each pair is a test of one tick, so a difference can't grow: the first pair that differs says where to look.
- `races.bin`: whole races with the inputs of the shipped replays, the player's car alone. `fleet.bin`: the same with all eight cars. `port.bin`: the same for 36 races driven in the port; after a change to what a race records, write them anew with `ace_game_tests "[.replays]"`, then run `car.py port`.
- `camera.bin`, `shots.bin` and `endings.bin`: the cameras, through whole races, replays and endings, from `camera.py write` (`camera.py check` proves the emulator against the recordings). The cameras are compared to within a tenth of a unit, not to the last bit.
- `sounds.bin`, from `sounds.py write`: every sound the player's car starts in the 36 shipped replays, for `SoundReferenceTest.cpp`.
- In `analysis/phase2/screens/`: `menu.bin`, random walks through the menu; `opening.bin`, `demo.bin` and `closing.bin`, those screens from start to end; all from `screens.py write` (`screens.py check` proves the emulator). `ScreenReferenceTest.cpp` compares what they decide tick for tick, and where their models stand closely. `glow.bin`, from `glow.py write`: the big glowing words, for `tests/app/GlowingWordsTest.cpp`.
- When a change to the car makes pairs differ, look at the rounding first: which values the original keeps in `double` and which it stores as `float`, and in which order it adds.
- For new code that moves cars, let `car.py` run that code too and write pairs for it before porting it.
