# Ultimate Spider-Man Recompiled

![Ultimate Spider-Man Recompiled, with the Remaster mod](images/banner.png)

Turns the PC game *Ultimate Spider-Man* (2005) into a native 64-bit program for Windows and Linux, on your own PC, from your own copy. The **Remaster** is a separate mod with new graphics, costumes and moves.

**This is a free fan project. You need your own copy of the original PC game.** No program file, model, texture or sound of it is in this repository, only screenshots.

| | |
|---|---|
| Trailer | https://youtu.be/pvnhxlTwnhw |
| Remaster mod v1.0.0 | [Internet Archive](https://archive.org/details/ultimate-spider-man-recompiled-remaster) ([direct download](https://archive.org/download/ultimate-spider-man-recompiled-remaster/USM_Remaster_v1.0.0.7z)) |
| Size and checksum of the mod | 1.84 GB, unpacked 12.2 GB, SHA-256 in [`versions.json`](versions.json) |

| Original, 2005 | Remastered |
|---|---|
| ![Times Square in the original game](images/02_original_2005.jpg) | ![The same place with the Remaster](images/03_remastered.jpg) |

## What you need

- **The PC version of Ultimate Spider-Man (2005), installed:** a folder with `USM.exe` and `data`. Disc images and console versions do not work.
- **The right edition of `USM.exe`.** The translator was written for exactly one edition. The launcher checks yours before it starts and says "This edition of USM.exe is not known yet" if it is a different one. A matching `USM.exe` of the PC version is needed. **The original disc version has not been tested** and may be refused.
- Windows 10 or 11 (64 bit), or Linux / Steam Deck.
- For the Remaster: a graphics card and driver with Vulkan 1.3, and about 20 GB of free space.

Please do not ask for the game here. Issues that ask for or link to copies of it will be closed.

## How to play

1. Download the launcher for Windows or Linux from [Releases](https://github.com/vhdevprojects/USM-Recompiled/releases), unpack it and start `usm-launcher`.
2. For the Remaster: download it from the Internet Archive and unpack it. On Linux and Steam Deck, also unpack `USM_Remaster_v1.0.0_Linux_files.zip` from Releases over it. Then choose "Mods", "Add a mod" and take the unpacked folder.
3. Choose "Set up game", select the folder of your original game, then "Set up now". This happens once and takes about ten minutes.
4. Choose "Start game".

Your original game is only read and never changed.

## How it works

1. The launcher checks your `USM.exe`.
2. The translator finds the functions in it, about 44,000, and writes C code that does the same as the machine code.
3. The [Zig](https://ziglang.org) compiler makes a native 64-bit program of it on your PC.

There is no emulator. The Remaster is one folder below `mods`. Switched off, you have the original game as a 64-bit program, with wide screen and controller support.

## The Remaster

- New renderer for the city with light, shadows, reflections, day, night and rain
- Four styles: Modern, Spider-Verse, Noir and Sixties
- 119 additional costumes for Spider-Man, Venom and Carnage, with battle damage
- New moves: wall running, sprint, dive, loop on the web, hero landing, dodging and finishers
- Arena with boss rush, side jobs, photo mode and 51 awards

![Original from 2005 on the left, remastered on the right](images/00_thumbnail.jpg)

![Battle damage on four costumes](images/09_battle_damage.jpg)

The whole list, including what nobody has tried by hand yet: [`Remastered/docs/FEATURES.md`](Remastered/docs/FEATURES.md)

## What is in this repository

| Folder | Contents |
|---|---|
| [`Recompiled`](Recompiled) | Launcher, translator, run time, base and mod kit |
| [`Remastered`](Remastered) | Source code of the mod. Its pictures, figures and films are only in the download |
| [`Workshop`](Workshop) | Our tools for textures, costumes, figures, cars and people |
| `images` | Screenshots |

**You want to change something?** Begin with [`CONTRIBUTING.md`](CONTRIBUTING.md). How to build everything: [`BUILDING.md`](BUILDING.md).

**Not included:** the finished pictures, figures, films and poses, which are in the mod download, and programs of others, which a script fetches. `BUILDING.md` says how to add both.

## Feedback and contributing

- **Bugs, balancing and ideas:** please open an [issue](https://github.com/vhdevprojects/USM-Recompiled/issues). There is a form for each.
- **Before you attach a log:** logs contain folder paths, often with your user name. Replace it first. Never attach files of the game.
- **Your own version:** fork the project and make it your own. The code, our tools and guides for both are here: [`CONTRIBUTING.md`](CONTRIBUTING.md).

## Thanks and licence

The source code is under the [GPL 3](LICENSE). **The base is a modified version of [OpenUSM](https://gitlab.com/MrMartinIden/openusm) by MrMartinIden and contributors**, also GPL 3. Our changes and a public copy of the original: [`NOTICE.md`](NOTICE.md). Other programs used are listed with their licences in [`Recompiled/docs/CONTENTS.windows.txt`](Recompiled/docs/CONTENTS.windows.txt).

Non-commercial fan project. Not affiliated with or endorsed by Marvel, Activision, Treyarch or Beenox. Spider-Man and all related characters are trademarks of their respective owners.
