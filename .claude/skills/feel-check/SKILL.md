---
name: feel-check
description: Compare how the port plays with the original, item by item on the measured feel list (top speed, time to top speed, braking, turning, AI lap times, camera, menu timing). Use after changing physics, input, AI, camera or timing, and at the end of a game-core phase.
---

# Check the port's feel against the original

The goal is a game that feels like the original, responsive and never sluggish, not one with identical numbers. The feel list, how each item was measured in the original and its tolerance live in `docs/original.md` ("Feel").

1. Read the feel list, the measuring method and the tolerances.
2. Run `build/dev/ace_game_tests "[feel]"`. It measures each item in the port the same way, without a window (`tests/game/FeelTest.cpp`), and prints item, original, port and difference; a row out of tolerance says OUT. Some rows need the player's copy or our local recordings and are skipped without them. A new item gets its row there. The cameras in motion, the menu's pages and the steps of the results are in the tests it names at its top: run the whole of `ace_game_tests`.
3. Run it on every platform at hand: macOS, iOS, Windows and Linux must not drift apart. `scripts/compare-builds.sh` runs it on the builds for an Intel Mac, for the iPhone simulator, for Windows and for Linux.
4. For an item out of tolerance, find the cause in the ported logic before touching numbers. A tuning factor that exists only to hit a number needs the user's OK.
5. Write the results in `TODO.md`. The user's own play is the final judge: ask for it at the end of a phase.
