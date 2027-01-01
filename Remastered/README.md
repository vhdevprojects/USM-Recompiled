# Ultimate Spider-Man Remastered

A mod for "Ultimate Spider-Man Recompiled": a new renderer for the city, comic styles, 119 more costumes, new moves, side jobs, an arena, photo mode, and much more. The whole list: `docs/FEATURES.md`.

**Free fan project.** The finished mod contains pictures, figures and films that were made from the original game. You need your own copy of the game.

## What is where

| Folder | Contents |
|---|---|
| `mod/src/modern` | The modules of the mod (C++20): moves, fights, costumes, jobs, menus, comic styles |
| `mod/src/start` | What makes one DLL of them: start, settings, list of the modules |
| `mod/usm_modern.ini` | All settings with their explanations |
| `renderer` | The new renderer for the city and the figures (C++20, Vulkan 1.3, GLSL) |
| `bridge` | Connects the renderer with the game: positions, light, people, cars |
| `shared`, `linux` | Headers for several parts; what the renderer needs on Linux |
| `tools/citystore` | Prepares the city on the player's PC from the player's game files |
| `tools/prepare_graphics` | Prepares the graphics for the player's graphics card |
| `assets` | The finished pictures, figures and films. Not in this repository |
| `docs` | Guides, features, changes, formats of costumes, figures and jobs |
| `sdk` | From the project `Recompiled`, taken over with `node build.js sdk` |
| `third_party` | Programs of others |
| `build.js` | Builds everything: `node build.js all` |

How to build: `BUILDING.md`. Where the parts come from: `ORIGINS.txt`.

The mod kit is **not** a part of this mod. It belongs to the project `Recompiled`.
