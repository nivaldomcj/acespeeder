---
name: feel-check
description: Compare how the port plays with the original, item by item on the measured feel list (top speed, time to top speed, braking, turning, AI lap times, camera, menu timing). Use after changing physics, input, AI, camera or timing, and at the end of a game-core phase.
---

# Check the port's feel against the original

The goal is a game that feels like the original, responsive and never sluggish, not one with identical numbers. The feel list, how each item was measured in the original and its tolerance live in `docs/original.md` ("Feel") once Phase 2 has measured them. Until then this check cannot run: say so and stop.

1. Read the feel list, the measuring method and the tolerances.
2. Measure each item in the port the same way: same course, machine and inputs. Use the headless scenario runner when one exists; otherwise a scripted run.
3. Report a table: item, original, port, difference, within tolerance or not. Run the same measurement on every platform at hand: macOS, iOS and Windows must not drift apart.
4. For an item out of tolerance, find the cause in the ported logic before touching numbers. A tuning factor that exists only to hit a number needs the user's OK.
5. Write the results in `TODO.md`. The user's own play is the final judge: ask for it at the end of a phase.
