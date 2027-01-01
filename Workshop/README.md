# The workshop

These are the tools that the pictures, costumes, figures, cars and people of the Remaster were made with. They are small programs in JavaScript. They are not needed for playing, and not for building the launcher or the mod.

For a first costume the **mod kit** of the launcher is the easier way. Come here when you want to do it as we did.

**Nothing of the game is in this folder.** The tools read your own copy, and the results are made on your PC. What comes out is based on the game, so it is not under the GPL like the tools.

## Once, before you begin

You need Windows 10 or 11, [Node.js](https://nodejs.org) 20 or newer, your original game and the unpacked [mod download](https://archive.org/details/ultimate-spider-man-recompiled-remaster).

**1. Connect the game and the mod**

```
node setup.js "C:/Games/Ultimate Spider-Man" "C:/Downloads/remastered"
```

This makes the folder `test-game` with links to both. To take it away again, remove only the links with `rmdir test-game\data` and `rmdir test-game\mods` in the command prompt. Never delete `test-game` with a program that follows links.

**2. Two programs of others**

| Program | Put it here | For | Licence |
|---|---|---|---|
| [texconv](https://github.com/microsoft/DirectXTex/releases) | `tools/texconv/texconv.exe` | everything | MIT |
| [Real-ESRGAN, ncnn Vulkan](https://github.com/xinntao/Real-ESRGAN/releases/tag/v0.2.5.0), the package for Windows with its folder `models` | `tools/realesrgan/bin/` | only for enlarging textures and films | see its page |

**3. Prepare the figures**, for costumes and figures, a few minutes:

```
cd work/textures/pipeline && node extract.js
cd ../../suits/tools && node basemodels.js && node atlas.js spider --renew && node atlas.js venom --renew && node atlas.js carnage --renew
cd ../../.. && node poses.js
cd work/ultra/people/tools && node first.js
```

`poses.js` needs Docker and the image `openusm:alpine`, see [`BUILDING.md`](../BUILDING.md), step 1. It runs the pose code of your `USM.exe` without starting the game.

**4. The program that draws the preview pictures.** It needs the Build Tools of Visual Studio. Check the path in the second line of `work/ultra/figures/tools/make.bat`, then start that file.

## What is where

| You want to change | Guide | Folder |
|---|---|---|
| textures of the city, menus and things | [TEXTURES.md](TEXTURES.md) | `work/textures/pipeline` |
| costumes | [COSTUMES.md](COSTUMES.md) | `work/ultra/figures` |
| other figures, cars, people, web shooters, films | [FIGURES.md](FIGURES.md) | `work/ultra`, `work/webshooters`, `work/helper/movies` |

The folders keep the layout they had while the Remaster was made, because the tools find each other that way.

## What we tried

On 1 January 2027 we ran these tools in an empty folder, with only this repository, the game and the mod:

- **Works:** taking out textures, enlarging three of them (the same files as in the mod), all templates and atlases (the same), 118 poses, six costumes including Venom and Carnage, parts of six costumes, Battle Damage of one costume and one coat, menu pictures, one costume and one figure for the new graphics, faces, a car, all special vehicles, web shooters, one passer-by, one menu pose.
- **Not tried here:** all 4950 textures and all 125 costumes in one go, the film tool, packing all passers-by.
- **Known:** the pose `fid_VENOM_SPIDER` comes out slightly different from ours.

If something does not work, please open an [issue](https://github.com/vhdevprojects/USM-Recompiled/issues). Do not attach files of the game.
