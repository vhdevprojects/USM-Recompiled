# OpenUSM and our changes

`Recompiled/base` is a **modified version of OpenUSM** by MrMartinIden and contributors. `remastered.dll` is built on its headers as well. Without OpenUSM this project would not exist. Thank you!

| | |
|---|---|
| Original project | https://gitlab.com/MrMartinIden/openusm (on 1 January 2027 it could not be opened without signing in) |
| Public copy of it | https://gitlab.com/ultimatespiderman0202/openusm |
| Nearest public state | commit `143024d9` of 17 November 2026 |
| Licence | GNU General Public License, version 3: [`Recompiled/base/LICENSE`](Recompiled/base/LICENSE), unchanged |
| Modified | since December 2026, by the makers of Ultimate Spider-Man Recompiled. Not by the makers of OpenUSM, please do not send them bug reports about this version |

Compared with that commit, 1516 of its 1728 files are unchanged, 212 are changed and 162 are new. Its files have no copyright lines of their own, so none were removed.

**What we changed**

- `src/modern`: new modules for wide screen, high frame rates, controllers, languages, settings and repairs
- `src/modapi`, `template_mod`: a loader and an interface for mods
- `src`, `main.cpp`, `patches.cpp`: repairs, and places where the new modules are called
- `CMakeLists.txt`: how it is built

Everything in this repository that is built from OpenUSM is under the GPL 3 too, and so is our own code. Programs of others that are only used or passed on with the launcher keep their own licences: [`CONTENTS.windows.txt`](Recompiled/docs/CONTENTS.windows.txt), [`CONTENTS.linux.txt`](Recompiled/docs/CONTENTS.linux.txt).
