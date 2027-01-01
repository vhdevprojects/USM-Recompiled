#pragma once

// The whole city as a map: the pictures of all districts, taken from the replacement textures or from the packs of the
// game. Axes: east = -x, north = -z of the world.

#include "ui_canvas.h"

#include <vector>

namespace world_map {

struct tile {
    IDirect3DTexture9 *texture = nullptr;
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;  // lowest and highest corner in metres
};

// Reads the pictures in the background. The city has to be loaded, later calls do nothing.
void prepare();

// Creates some of the textures per call, only from the thread that draws. Share that is ready, 0 to 1.
float update(IDirect3DDevice9 *dev);

const std::vector<tile> &tiles();

}  // namespace world_map
