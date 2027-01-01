# Textures

The Remaster has 4950 enlarged textures. They are the game's own pictures, made four times as wide and high (the largest twice) with Real-ESRGAN, and then corrected so that colours, edges and seams stay as in the original.

First do steps 1 and 2 in [`README.md`](README.md). All commands run in `work/textures/pipeline`.

| Step | Command | What happens |
|---|---|---|
| 1 | `node extract.js` | takes all textures out of your game into `work/textures/extracted` (`dds`, `png`, `manifest.json`), about ten seconds |
| 2 | `node upscale.js --only NAME,NAME` | enlarges single ones, good for a first try |
| 3 | `node upscale.js` | all of them. Can be stopped and started again, finished files are skipped. `--force` makes them anew |
| 4 | `node check.js` | measures which ones lost detail, writes `quality.json` |
| 5 | `node refine.js` | makes those again with another model, or softly without one |

Results: `work/textures/mods/textures/<hash>.dds`.

- **Names:** `manifest.json` lists name, hash and size of every texture.
- **Which model:** `realesrgan-x4plus-anime` for most. `models.json` lists the exceptions: `realesrgan-x4plus`, `realesr-animevideov3` for eyes and faces, and `soft` for light and glow, which must not get hard edges.
- **What is left out:** `classify.js` skips tiny pictures, plain areas and tables of colours.
- **Your own drawing:** save it as DDS with the same hash or name, width and height 64 to 4096 in steps of two.

## Into the game

Put the files into `textures` of your own mod, or into `mods/textures` beside the Remaster. They count more than those of the Remaster. The figures of the new graphics have pictures of their own, see [COSTUMES.md](COSTUMES.md) and [FIGURES.md](FIGURES.md).
