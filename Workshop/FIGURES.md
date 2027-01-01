# Figures, people, cars, web shooters, films

First do the steps in [`README.md`](README.md). If you only want to change the shape of one figure or passer-by, the pages "Figures" and "Passers-by" of the mod kit are quicker: save as a 3D file, change it in Blender, load it back.

All figures here begin with the mesh in your own copy of the game. The tools refine it and paint new pictures.

## Other figures (enemies, citizens of the story, bosses)

In `work/ultra/characters/tools`:

| Command | Result |
|---|---|
| `node make.js peter` | the refined figure with its moods, only as a test with numbers |
| `node fig.js peter` | `game/figs/peter.fig`, `looks/peter.look`, `pictures/*.dds`, as the renderer reads them |
| `node fig.js show peter 0 OUT` | back into the format of the tools, to look at it |
| `node faces.js` | faces for the torn masks |
| `node suits.js classic` | a costume as a figure |

The names of all figures and their settings are in `cfg.js`. The colours and lines of each one are in its own file beside it. Format: `work/ultra/characters/FORMAT.md`. Into the game: `characters` of the mod, or `replace/mods/remastered/characters` of your own mod.

## Passers-by

In `work/ultra/people/tools`: `people.js` describes the 17 people, `node make.js NAME` makes one, `node all.js` all of them. `work/ultra/city/render/tools/people_pack.js` packs them into `people.bin`. Format: `work/ultra/people/FORMAT.md`. Clothes and colours can be changed without any tool in `world/people_colours.txt` of the mod.

## Cars and special vehicles

In `work/ultra/cars`: each car is drawn in code in `src`, without any pictures. In `tools`:

| Command | Result |
|---|---|
| `node bake.js taxi` | the whole car with soft shade in the corners |
| `node export.js taxi` | the loose parts, as the game moves them |
| `node bakespecial.js`, then `node assemble.js` | helicopters, motorcycle and the like, refined from the meshes of the game |
| `node drive.js` | wheels and lamps of all vehicles |

Format: `work/ultra/cars/FORMAT.md`.

## Web shooters

In `work/webshooters/tools`: `devices.js` has the shapes, `node models.js` counts them, `node export.js all` fits them to all costumes. Only our own geometry.

## Poses in the costume menu

In `work/ultra/menuposes/tools`: `poses.js` has the angles of all joints. `node make.js crouch` builds one pose and warns about joints that bend the wrong way, `node assign.js` decides which costume stands how.

## Films

In `work/helper/movies/tool` are the parts of our film tool: `dump.c` reads the pictures of a film with the film library of your own game (put it beside the program as `bink_orig.dll`), Real-ESRGAN with the model `realesr-animevideov3` enlarges them, `vid2.cpp` joins and steadies them. These are only the sources, without a script that does it all.

## What cannot be made again with this folder

- **Poses of the finishing attacks and gestures.** They were worked out with the skeletons of the game. The finished numbers are in the mod.
- **The shared picture of a torn face** for Battle Damage. Its drawing is no longer there, the finished file is in the mod.
- **The city.** It is not made by tools: the renderer builds it from the data of the game while you play, see `Remastered/renderer`.
