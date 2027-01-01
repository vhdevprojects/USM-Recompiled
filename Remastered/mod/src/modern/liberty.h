#pragma once

// Liberty Island: the statue as a landmark that can be reached, with ships in the harbour as a way to it.
// Settings: usm_modern.ini, section [Liberty].
extern void liberty_patch();

// Called while the world is drawn, adds the own meshes to the scene.
extern void liberty_render();

struct IDirect3DTexture9;

namespace liberty {

// The island can be reached
bool has_island();
// The hero has been on the island in this savegame. Always true if that could not be stored
bool visited();

// Island and ships seen from above, one more picture like those of the districts. nullptr = switched off
struct map_picture_t {
    IDirect3DTexture9 *texture;
    float x0, z0, x1, z1;  // lowest and highest corner in metres
};
const map_picture_t *map_picture();

// Sixteenth landmark, the token on the torch
bool has_landmark();
bool landmark_found();
// Picture for the gallery, belongs to liberty.cpp
IDirect3DTexture9 *landmark_picture(bool icon);

}  // namespace liberty
