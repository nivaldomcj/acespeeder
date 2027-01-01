# Changelog

Every finished task of the port, by its number. Commit messages and notes name tasks this way ("Board step 11.29"). A longer number is a step of a task: 3.2.2 belongs to 3.2. The board with all the steps is a local file and not in this repository. A number that is missing here is a task that isn't finished.

There are no releases, so the dates say when a task was finished.

## Phase 0: the repository

- **0.1** (2026-12-14) A first look at the installer and at what earlier ports had taught.
- **0.2** (2026-12-14) The repository's first files: README, license, authors, rules and docs.
- **0.3** (2026-12-14) The installer the port follows, recorded by its SHA-256.
- **0.4** (2026-12-14) Code standards, the checks, and the guard that keeps game files out of git.
- **0.5** (2026-12-14) Skills for agents: porting a function, and comparing the feel.
- **0.6** (2026-12-14) A window on macOS and iOS with SDL3's GPU API.
- **0.7** (2026-12-15) Notes about our own machines moved to a local file.
- **0.8** (2026-12-15) Skills for commits, verification, debugging and test-first work.
- **0.9** (2026-12-20) The skills come from the shared kit, now `nivas-game-port-kit`.
- **0.10** (2026-12-21) Every task is reviewed with the kit's `review` skill.
- **0.11** (2026-12-21) Every task is worked with the kit's `workon` skill.
- **0.12** (2026-12-22) `src/` and `tests/` divided into folders by subject.
- **0.13** (2026-12-23) The guard also refuses file names as a CD writes them, and packed programs.
- **0.14** (2026-12-24) Every build for iPhone and iPad is signed anew.
- **0.15** (2026-12-25) The kit's `wrapup` skill ends a task.
- **0.16** (2026-12-26) The README names the supported installers' hashes and has a table of contents.
- **0.17** (2026-12-27) A picture of a race by touch in the README.
- **0.18** (2026-12-27) The decisions as a table of what still holds.
- **0.19** (2026-12-27) The scripts sorted into folders by purpose.
- **0.20** (2026-12-27) The README and the docs made easier to read.
- **0.21** (2026-12-28) The viewer moved from `src/` to `tools/`, for programs that only development needs.
- **0.22** (2026-12-28) The viewer has a panel: a list to search in, switches for the look, sliders, details and a button that saves a picture.
- **0.23** (2026-12-28) The repository made ready for the public: the source alone, this changelog, a before and after in the README, and notices for what is by others.
- **0.24** (2026-12-31) The guide for players says how a stage's rank comes about.

## Phase 1: studying the original

- **1.0** (2026-12-15) Which of the two installers is ported: `acespeeder.exe`, with 36 courses.
- **1.1** (2026-12-15) The installer's packed files and the game's file formats.
- **1.2** (2026-12-15) What the two programs and the two DLLs are built from.
- **1.3** (2026-12-15) The main loop, the clock and the random numbers.
- **1.4** (2026-12-15) How far the original relies on Direct3D Retained Mode.
- **1.5** (2026-12-15) The formats of replays, saves, courses and models.
- **1.6** (2026-12-15) How sounds and music are played.
- **1.7** (2026-12-16) How text is drawn and the language picked.
- **1.8** (2026-12-16) The summary of the study, and an estimate of the work.
- **1.9** (2026-12-16) Decisions: English only, and a game that each player builds from their own copy.

## Phase 2: the original on Windows XP

- **2.1** (2026-12-16) A clean Windows XP to run the original on.
- **2.2** (2026-12-16) What the original does there.
- **2.3** (2026-12-17) Its feel, measured: speeds, times, handling, cameras and menus.
- **2.4** (2026-12-17) How exactly it calculates, and what the zones on its tracks do.

## Phase 3: the game's data and its picture

- **3.1** (2026-12-17) The extractor, which makes the game's data from the player's installer.
- **3.2** (2026-12-17) Models, pictures, courses and effects read and drawn, with a viewer for them.

## Phase 4: the game itself

- **4.1** (2026-12-17) The game's loop at the original's tick, and its screens.
- **4.2** (2026-12-17) The player's car moves as the original's does.
- **4.3** (2026-12-18) Seven opponents that drive themselves.
- **4.4** (2026-12-18) Race rules, ranks, records and saves.
- **4.5** (2026-12-18) Races are recorded, and replays played back.
- **4.6** (2026-12-19) The original's cameras.
- **4.7** (2026-12-19) The menu, the opening, the course demo and the closing.

## Phase 5: playable on macOS

- **5.1** (2026-12-19) Words and effects, keyboard, window and fullscreen.
- **5.2** (2026-12-19) Sound effects, the engine and the music.
- **5.3** (2026-12-19) The keys are seen one picture sooner, and tests play all six stages.

## Phase 6: iPhone and iPad

- **6.1** (2026-12-19) Touch controls on iPhone and iPad, and an app for the Mac.
- **6.2** (2026-12-19) The look at the game on an iPhone, simulated at first.

## Phase 7: Windows

- **7.1** (2026-12-20) The game on Windows.
- **7.2** (2026-12-20) The game waits while a PC is locked or asleep.

## Phase 8: Linux

- **8.1** (2026-12-20) The game on Linux.

## Phase 9: Android

- **9.1** (2026-12-20) The game on Android.
- **9.2** (2026-12-20) The look at the game on Android, on a virtual phone at first and on a real tablet on 2026-12-24.

## Phase 10: gamepads

- **10.1** (2026-12-20) Gamepads on every system.

## Phase 11: improvements

- **11.1** (2026-12-21) Sparks at walls start where the original's do.
- **11.2** (2026-12-21) The menu opens on the last race, and every setting is in `settings.ini`.
- **11.3** (2026-12-21) The game draws with the graphics processor that drives the screen.
- **11.4** (2026-12-22) The music plays with one free sound bank on every system.
- **11.5** (2026-12-21) The game's words in Tektur, and the start message in a VGA font.
- **11.6** (2026-12-22) Gamepads and phones vibrate in the player's race.
- **11.7** (2026-12-22) The picture fills the window, however wide it is.
- **11.8** (2026-12-23) Smooth edges, a calm distance and the whole course in sight.
- **11.9** (2026-12-20) Dropped: keys of the player's choice. Most actions have two keys already.
- **11.10** (2026-12-22) The remix's stages, for a player who has both installers.
- **11.11** (2026-12-23) Rows in the settings for the wide picture, the smooth edges and the vibration, made with 11.6 to 11.8.
- **11.12** (2026-12-21) Dropped as a task of its own: the words' new font became part of 11.5.
- **11.13** (2026-12-22) Landscape only on phones and tablets.
- **11.14** (2026-12-23) A soft glow, and searchlights that no longer shine through the road.
- **11.15** (2026-12-23) The credits play once, after all six stages.
- **11.16** (2026-12-24) Machines 5 to 8 open as Stages 1 to 4 are finished.
- **11.17** (2026-12-24) A small map in the race, and a dark edge on all words.
- **11.18** (2026-12-24) The race's display keeps clear of the touch buttons in small windows.
- **11.19** (2026-12-24) The counter of pictures is for developers, and on a keyboard only Esc pauses.
- **11.20** (2026-12-24) Textures enlarged with AI, made by the player from their own copy.
- **11.21** (2026-12-25) The course and the machines stand in the light of their sky.
- **11.22** (2026-12-25) The machines' paint mirrors the sky.
- **11.23** (2026-12-26) A sense of speed: the road smears, and a boost widens the view.
- **11.24** (2026-12-24) The settings can delete the saved game.
- **11.25** (2026-12-24) No map while the game is paused.
- **11.26** (2026-12-24) The power left, in percent, on the power bar.
- **11.27** (2026-12-24) The black hole in the evening's sky is closed.
- **11.28** (2026-12-24) The app is called AceSpeeder! on every system.
- **11.29** (2026-12-26) Soft and real shadows on the course.
- **11.30** (2026-12-26) The settings in pages, with presets for the graphics.
- **11.31** (2026-12-26) Exit ends the game also when its window is covered.
- **11.32** (2026-12-26) The camera's view is a setting, and C goes on to the next.
- **11.33** (2026-12-26) Machines no longer sink into the road where it twists.
- **11.34** (2026-12-26) The README compares both looks, and how to play has a page of its own.
- **11.35** (2026-12-27) The README's races are sharper, without the comparison.
- **11.36** (2026-12-28) The settings can skip the intro.
- **11.37** (2026-12-28) The game is silent while another window has the focus.
- **11.38** (2026-12-28) The machines' values stand as numbers beside their bars.
- **11.39** (2026-12-29) The machines steer as differently as their numbers say; replays keep the steering they were driven with.
- **11.40** (2026-12-31) W pushes in a race, so that A, W and D drive the machine.
- **11.41** (2026-12-31) A brake, with S, Down or a gamepad's left trigger; replays keep it.
- **11.42** (2026-12-31) The player's machine smokes when it is damaged, the more the less power it has.
- **11.43** (2027-01-01) Machines closer to each other: thrust, boost and jump of the port's own, so that each can win, and bars in the menu that say so. A replay keeps the strength it was driven with.
- **11.44** (2027-01-01) The game pauses while another window has the focus, a race in any part of it, and stays paused until the player goes on. A pause stops all that moves, the searchlights too.
