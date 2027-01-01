# Programs of others

Unchanged files, only copied. Our own code is not in here. Licences: `licences-windows`, `licences-linux`, and the full list in `../docs/CONTENTS.windows.txt` and `../docs/CONTENTS.linux.txt`, with versions and addresses.

| Folder | Used for |
|---|---|
| `zig` | compiler for our build |
| `zig-package-windows`, `zig-package-linux` | the same compiler, reduced to what the launcher needs on the player's PC |
| `dxvk` | Direct3D 9 on Vulkan |
| `sdl3-windows`, `sdl3-linux` | window, sound, controllers |
| `film` | FFmpeg, plays the films |
| `quickjs` | runs the scripts of the translator |
| `vulkan-headers`, `stb`, `fonts` | launcher |
| `engine-include`, `engine-native` | headers and small libraries for the run time |

These files are linked with those in the work folder (the same data on the disk). Never write into them: replace a file, do not change it.
