# Building everything

The repository has all of our source code. Three things are not in it, because they are big, belong to others or were made from the game:

| Missing | Where you get it |
|---|---|
| Programs of others (Zig, SDL, DXVK, Vulkan headers and so on) | the script `third_party.js`, see step 2 |
| `Remastered/assets`: pictures, figures, films, poses | the mod download, see step 4 |
| The game | your own copy |

## What you need

- Windows 10 or 11, 64 bit. Packages for Linux and Steam Deck are built on Windows too.
- [Node.js](https://nodejs.org) 20 or newer, [Docker Desktop](https://www.docker.com), and the Build Tools of Visual Studio with C++.
- About 60 GB of free space for both projects.

## Step by step

**1. Docker image.** In the main folder:

```
docker build -t openusm:alpine -f Recompiled/base/ci/docker/Dockerfile.alpine Recompiled/base
```

**2. Programs of others.** Download both launcher packages from [Releases](https://github.com/vhdevprojects/USM-Recompiled/releases) and unpack them into two folders. Then:

```
node third_party.js "C:/.../launcher for Windows/USM-Recompiled" "C:/.../launcher for Linux/USM-Recompiled"
```

It takes some finished libraries from the packages, gets the rest from the official pages, and compares everything with `third_party.json`. `OTHER` for `stb` or `glslang` only means that the official page has a newer file.

**3. Recompiled.** Copy `Recompiled/settings.example.json` to `settings.json` and put in your folders. Then, in `Recompiled`:

```
node build.js all
```

The first build of the base takes up to an hour and needs the internet. Result: `out/windows` and `out/steamdeck`.

**4. The assets of the Remaster.** Unpack the [mod download](https://archive.org/details/ultimate-spider-man-recompiled-remaster). In the main folder:

```
node take_assets.js "C:/.../remastered"
```

It copies pictures, figures, films and poses into `Remastered/assets` and leaves out everything that the build makes itself.

**5. Remastered.** Copy `settings.example.json` to `settings.json` here too. Then, in `Remastered`:

```
node build.js sdk
node build.js all
```

Result: `out/windows/remastered` and `out/steamdeck/remastered`, ready for "Mods", "Add a mod".

More about single parts: [`Recompiled/BUILDING.md`](Recompiled/BUILDING.md), [`Remastered/BUILDING.md`](Remastered/BUILDING.md).

## After a change

| Changed | Build again |
|---|---|
| launcher | `node build.js launcher`, then `package`, in `Recompiled` |
| translator, run time, mod kit | `package` in `Recompiled` |
| base | `all` in `Recompiled`, then `sdk` and `mod` and `package` in `Remastered`. Base and mod have to fit together |
| moves, menus, jobs of the Remaster | `mod`, then `package`, in `Remastered` |
| renderer | `renderer` and `linux`, then `package`, in `Remastered` |
| pictures and figures | `package` in `Remastered` |

## What we tried

On 1 January 2027 we built both projects, for Windows and for Linux, in an empty folder out of this repository, the two launcher packages and the mod download. 27 minutes for Recompiled, 7 for the Remaster, no faults in `check`. That build was compared with the release file by file, but not played. Docker and the Build Tools were installed already, and the official downloads were on the disk already.
