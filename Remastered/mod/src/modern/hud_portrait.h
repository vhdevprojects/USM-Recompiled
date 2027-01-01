#pragma once

struct IDirect3DDevice9;
struct IDirect3DTexture9;

// Portraits for the player's health bar that show what the figure wears: mods\suits\<figure>\<id>\portrait.dds,
// mods\suits\_base\portrait_<figure>.dds (original look) and portrait_<costume>.dds (costumes of the game).
// Made by work\hud\portrait\portrait.js. A missing file = null, then the HUD keeps its own drawing.
namespace hud_portrait {

enum figure { SPIDER, PETER, VENOM, CARNAGE };

// Call it once per picture, before anything that was returned earlier is drawn again. hero_name = name of the figure
// in the game. While a new file is being read the last picture stays, if it belongs to the same figure.
IDirect3DTexture9 *get(IDirect3DDevice9 *dev, figure who, const char *hero_name);

// Everybody else on the HUD: mods\suits\_base\portrait_<name>.dds, made by work\bossface\tools\portrait.js. Read once and
// kept, there are only a few. waiting = still being read; null without waiting = there is no such file.
struct face_t {
    IDirect3DTexture9 *texture = nullptr;
    bool waiting = false;
};
face_t face(IDirect3DDevice9 *dev, const char *name);

}  // namespace hud_portrait
