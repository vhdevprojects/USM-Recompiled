# Building

Everything goes through one program:

```
node build.js all
```

| Command | Makes | Needs |
|---|---|---|
| `sdk` | takes over the SDK of the project `Recompiled` into `sdk`. Another place: `node build.js sdk FOLDER` | a built `Recompiled` |
| `mod` | `remastered.dll`, 32 bit. It is translated on the player's PC | Docker |
| `renderer` | `remaster64.dll` and the shaders | Visual Studio Build Tools |
| `linux` | `remaster64.so` and `citystore` for the Steam Deck | Zig |
| `tools` | `citystore.exe` (prepares the city) and `prepare_graphics.exe` (prepares the graphics card) | Zig |
| `package` | `out/windows/remastered` and `out/steamdeck/remastered`, ready for "Mods", "Add a mod" in the launcher | all above and `assets` |
| `check` | looks through both packages | |

## Once, before the first build

1. Windows 10 or 11 with Node.js, Docker (image `openusm:alpine`), and the Build Tools of Visual Studio (C++).
2. Copy `settings.example.json` to `settings.json` and put in your folders.
3. `node build.js sdk`. This is the only thing that comes from the other project.

## Good to know

- **Base and mod belong together.** The mod uses C++ of the base. `base_abi` in `mod.json` is a checksum of the base; the launcher refuses a pair that does not fit. After a new SDK build `mod` again.
- **The launcher knows our two setup programs** by their checksums and runs them without asking. If they change, `package` still works, but the player is asked once. `node build.js setup` shows the checksums; they belong into the recipes of `Recompiled`.
- **`assets`** is only copied. How it was made: `assets/README.md`.
- **Version:** `version.json`.
- `C:/usm-dev/` in the sources is only a default of test programs.
