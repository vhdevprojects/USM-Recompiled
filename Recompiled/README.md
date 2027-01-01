# Ultimate Spider-Man Recompiled

Makes a native 64 bit program from the PC game of 2005, on the player's own computer, from the player's own `USM.exe`. For Windows and Linux (Steam Deck).

**You need the original game.** No program file, picture, model or sound of it is in here.

Without a mod the result is the original game with wide screen, a high frame rate, controllers, five languages, repaired faults, and a loader for mods.

## What is where

| Folder | Contents |
|---|---|
| `launcher` | The program the player starts: set up, build, play, mods, settings (C++20, SDL3) |
| `engine/src/tr` | The translator: reads the machine code and writes C (JavaScript, runs in QuickJS) |
| `engine/src/rt`, `engine/src/sys` | The run time: memory, Windows functions, sound, graphics, controllers |
| `engine/recipe.windows.txt`, `engine/recipe.linux.txt` | The steps from `USM.exe` to the finished game |
| `translator-program` | The small program that runs the scripts |
| `base` | The part that is always on: OpenUSM with our changes, 32 bit, is translated together with the game |
| `base/src/modapi/usm_mod_api.h` | The interface for code mods |
| `modkit` | The mod kit: pages for the browser, guide, templates, three examples |
| `modkit-tests` | Tests of the mod kit |
| `film` | Plays the films of the game (FFmpeg) |
| `docs` | Guides for players, and what is in the packages |
| `tools` | Makes lists and tables for the translator |
| `third_party` | Programs of others, see its `README.md` |
| `build.js` | Builds everything: `node build.js all` |

## How it works

1. The launcher checks that `USM.exe` is the edition the recipe was written for.
2. The translator finds all functions, about 44,000, and writes C that does the same as the machine code.
3. Zig compiles this C on the player's computer. The base and the DLLs of mods go the same way.
4. The finished game starts. The original folder is only read.

How to build all this: `BUILDING.md`. Where the parts come from, with their licences: `docs/CONTENTS.windows.txt` and `docs/CONTENTS.linux.txt`.

## Licence

GPL 3, see `LICENSE-GPL3.txt`. `base` is a fork of [OpenUSM](https://gitlab.com/MrMartinIden/openusm). Some short texts of the game (hints, names of functions) are in `base` and in `engine/src/rt/imports.inc`.
