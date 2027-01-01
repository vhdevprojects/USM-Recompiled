#pragma once

#include "look_scene.h"

#include <windows.h>

#include <d3d9.h>

#include <initializer_list>

// Smooth edges without flicker for the picture style ([Look] Temporal in usm_modern.ini).
//
// The world is drawn with an offset of a part of a pixel that changes with every picture, and the pictures are summed up
// along the motion of the camera, the figures and the cars. look.cpp owns the device table and calls this module.
namespace look_temporal {

void attach(const IDirect3DDevice9Vtbl &original);

// Calls of the game
void vertex_shader_created(IDirect3DVertexShader9 *shader, const DWORD *code);
void vertex_shader_set(IDirect3DVertexShader9 *shader);
void constants_set(UINT start, const float *data, UINT count);

// Before every draw. world: the draw belongs to the picture of the world. Moves it by the offset of this picture
void before_draw(IDirect3DDevice9 *dev, bool world);

// The offset of this picture in clip space (x, y), 0 while nothing is moved
const float *offset();

// Is the picture that is being drawn smoothed over time?
bool active();

bool create_targets(IDirect3DDevice9 *dev, UINT width, UINT height);
void release_targets();

struct inputs {
    IDirect3DTexture9 *picture;  // alpha: printed dots, see ps_compose
    IDirect3DTexture9 *depth;
    IDirect3DTexture9 *figures;  // look_scene::figure_mask()
    IDirect3DTexture9 *glow;
    IDirect3DTexture9 *wide_glow;
    float dots;                  // strength, 0 = none
};

// Motion of figures and moving parts. The depth buffer of the world is needed as it is
void draw_motion(IDirect3DDevice9 *dev, IDirect3DSurface9 *depth);

// Sums up and writes the finished picture. States as for the picture passes
void resolve(IDirect3DDevice9 *dev, const inputs &in, const look_scene::camera &cam, IDirect3DSurface9 *to);

// Before Present. world: the style was put on a view of the city in this picture
void frame(IDirect3DDevice9 *dev, bool world);

}  // namespace look_temporal
