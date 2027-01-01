# Building

Everything goes through one program:

```
node build.js all
```

| Command | Makes | Needs |
|---|---|---|
| `base` | the base, a 32 bit DLL, and the lists for the translator | Docker |
| `launcher` | `usm-launcher.exe` and the launcher for Linux. Add `windows` or `linux` for only one | Visual Studio Build Tools; Zig for Linux |
| `translator` | the small program that runs the scripts of the translator, for both systems | Zig |
| `package` | `out/windows` and `out/steamdeck`: the finished folders | the three above |
| `sdk` | `out/sdk`: what a mod in C++ needs to be built | `base` |
| `check` | looks through the packages and compares them with a game: no file of the original may be in them | a game folder |
| `first` | works out `engine/src/tr/first.json` anew. Only after changes in `engine/src/tr` or in the base | a game folder |

## Once, before the first build

1. Windows 10 or 11 with Node.js, Docker, and the Build Tools of Visual Studio (C++).
2. The Docker image `openusm:alpine`: Alpine Linux with CMake, Ninja and MinGW-w64 for 32 bit. `base/README.md` says more about building the base.
3. Copy `settings.example.json` to `settings.json` and put in your folders.
4. `third_party` has the programs of others. If it is missing: `third_party/README.md` says which versions and where from.

The first build of the base takes up to an hour. After that only changed files are built.

## Single parts

- **Launcher:** `launcher/build.cmd` can be started alone too. The Linux version comes from the same sources.
- **Engine (`engine/src`):** nothing to build. The launcher runs the scripts in `tr` and compiles `rt` and `sys` on the player's PC.
- **Mod kit (`modkit`):** nothing to build. Open `index.html`. After a change in `modkit/templates` run `node modkit-tests/make_templates.js`.
- **Version:** `version.json`.

## The way to a mod in C++

A mod that uses C++ of the base has to come from the same base. `out/sdk` holds its headers, its import library and a checksum of both (`base_abi`). The launcher refuses a mod whose checksum does not fit. Mods in C with `usm_mod_api.h` do not need this.
