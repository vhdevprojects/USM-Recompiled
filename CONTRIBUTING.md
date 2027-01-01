# Working on this project

You want to change something, build your own version or start a mod? This page shows where to begin. You do not have to ask first: fork the repository and go.

## Pick your way

| You want to | You need | Start here |
|---|---|---|
| make a costume, a web, a side job or swap a picture | only the launcher | the mod kit: launcher, "Mods", "Make your own mod" |
| replace any file of the game or the Remaster | only the launcher | [`FORMAT.md`](Remastered/docs/FORMAT.md), "Replace anything" |
| write a mod in C | only the launcher, its compiler is enough | [the templates](Recompiled/modkit/templates) and [the examples](Recompiled/modkit/examples) |
| rework textures, costumes or figures with our tools | Node.js, your game, the mod download | [`Workshop/README.md`](Workshop/README.md) |
| change the launcher, the translator or the base | Windows, Node.js, Docker, Visual Studio Build Tools | [`BUILDING.md`](BUILDING.md) |
| change the moves, menus or graphics of the Remaster | the same | [`BUILDING.md`](BUILDING.md) |

No programming is needed for the first two.

## How the parts fit together

```
your USM.exe ──> translator ──> C code ──> Zig ──> native 64-bit program
                     ^
base (our DLL) ──────┤   repairs, wide screen, controllers, loader for mods
mods with code ──────┘   for example remastered.dll

remaster64.dll           the new renderer, 64 bit, loaded by the finished game
assets of the mod        textures, costumes, figures, films: only in the download
```

| Folder | What you change there |
|---|---|
| `Recompiled/launcher` | the program the player starts |
| `Recompiled/engine/src/tr` | the translator |
| `Recompiled/engine/src/rt`, `sys` | what the translated game runs on: memory, Windows functions, sound, input |
| `Recompiled/base` | repairs and options that are always on |
| `Recompiled/modkit` | the mod kit, plain web pages |
| `Remastered/mod/src/modern` | moves, fights, costumes, jobs and menus of the Remaster, one module per topic |
| `Remastered/mod/usm_modern.ini` | every setting with an explanation |
| `Remastered/renderer`, `bridge` | the new renderer, and what connects it with the game |
| `Workshop` | tools for textures, costumes, figures, cars and people |

## A mod of your own

1. Launcher, "Mods", "Make your own mod". The guide at the top right leads to a first mod in ten minutes.
2. The kit writes one folder with a `mod.json`. Everything of your mod is in it, nothing of the game is changed.
3. "Add a mod" takes that folder. Mods with code make the launcher build the game once more, that takes some minutes.

File formats: [costumes, webs, figures, people](Remastered/docs/FORMAT.md), [side jobs](Remastered/docs/JOBS-FORMAT.md).

## Testing a change

- **Use a copy.** Never test in the folder you play in: savegames are in its `userdata`.
- `node build.js check` in `Recompiled` and in `Remastered` looks through the finished packages.
- `node Recompiled/modkit-tests/jobs_test.js` and `lib_test.js` test the mod kit.
- Then build a game with the launcher and play the place you changed, with the Remaster and without it.
- If something fails: `userdata/run.log` is the game, `build/log` the building. Both contain folder paths with your user name. Replace it before you post them.

## Sending a change

1. Fork, make a branch, keep one topic per pull request.
2. Say what changes for the player, how you tested it, and on which system and graphics card.
3. Write texts in files in English.
4. Code is taken under the [GPL 3](LICENSE), like the rest.

**Never add:** files of the original game or parts of them, pictures, sounds or models taken from elsewhere, passwords, keys, or paths of your own PC. Write down where foreign code comes from and its licence.

Balancing and ideas are welcome as an [issue](https://github.com/vhdevprojects/USM-Recompiled/issues) too, without any code.

## Good to know

- The translator accepts exactly one edition of `USM.exe`. For another edition the addresses in the base, the mod and the recipes have to be found again. That is a large piece of work, and nobody has tried it.
- What nobody has tried by hand yet is marked in [`FEATURES.md`](Remastered/docs/FEATURES.md).
