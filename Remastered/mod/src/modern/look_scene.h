#pragma once

#include <windows.h>

#include <d3d9.h>

#include <cstdint>

// Second half of the picture style: watches what the game draws, shades the figures anew and builds shadow maps.
// look.cpp owns the device table and the picture passes and forwards the calls it is interested in.
namespace look_scene {

struct camera {
    float near_z = 0;
    float tan_x = 0;
    float tan_y = 0;
    float depth = 1;     // depth buffer: depth * (1 - near_z / distance), far / (far - near)
    float rows[4][4]{};  // world axes and world origin in view space
};

struct draw_call {
    D3DPRIMITIVETYPE type;
    bool indexed;
    INT base;
    UINT min, vertices, start, count;
};

enum shader_t { S_FIGURE_VS, S_FIGURE_PS, S_CASTER_VS, S_CASTER_FIGURE_VS, S_CASTER_PS, S_SMOOTH_VS, S_SMOOTH_PS,
                S_MOTION_VS, S_MOTION_FIGURE_VS, S_MOTION_PS,
                S_TORN_VS, S_TORN_PS, S_TORN_LINE_VS, S_TORN_LINE_PS, S_SCRAP_VS, S_SCRAP_PS,
                S_ARMOR_PS, S_ARMOR_LINE_PS, S_ARMOR_PARTS_PS, S_SPARK_VS, S_SPARK_PS,
                S_LIVING_PS, S_LIVING_LINE_PS, S_STRAND_VS, S_STRAND_PS, S_STRAND_LINE_PS, S_COUNT };
extern const char *const SHADER_NAMES[S_COUNT];

struct settings {
    float cel = 1;
    float shadows = 1;
    bool game_sun = true;  // direction of the light of the game instead of a fixed one
    bool log = false;
};

void attach(const IDirect3DDevice9Vtbl &original, const settings &s);
void change(const settings &s);  // while the game runs

// takes over the reference
void set_shader(shader_t which, IUnknown *shader);

// calls of the game
void vertex_shader_created(IDirect3DVertexShader9 *shader, const DWORD *code);
void pixel_shader_created(IDirect3DPixelShader9 *shader, const DWORD *code);
// True if the vertex shader that is set belongs to the body or the outline of a figure
bool is_figure();
void vertex_shader_set(IDirect3DVertexShader9 *shader);
void pixel_shader_set(IDirect3DPixelShader9 *shader);
void declaration_set(IDirect3DVertexDeclaration9 *declaration);
void constants_set(UINT start, const float *data, UINT count);
void stream_set(UINT stream, IDirect3DVertexBuffer9 *buffer, UINT offset, UINT stride);
void indices_set(IDirect3DIndexBuffer9 *buffer);
void texture_set(DWORD stage, IDirect3DBaseTexture9 *texture);
void state_set(D3DRENDERSTATETYPE state, DWORD value);

bool create_targets(IDirect3DDevice9 *dev, UINT width, UINT height);
void release_targets();

// Called for every draw of the world. True: the call is done, the game's version is not needed.
bool draw(IDirect3DDevice9 *dev, const draw_call &call, const camera &cam, const uint8_t *scene, int style);

// The style finds the surfaces of the city from the depth of the picture, so every triangle is flat. A mesh with round
// shapes can hand in its real normals: one float3 for each vertex of its vertex buffer, both buffers must stay alive.
// plain: the mesh shines by itself, no light and no shadow falls on it.
void add_smooth_mesh(IDirect3DVertexBuffer9 *vertices, IDirect3DVertexBuffer9 *normals, bool plain);

// Before the picture passes, states are saved by the caller. Continues the shadow maps.
void update_shadows(IDirect3DDevice9 *dev, const camera &cam);

bool interior();  // the hero is inside a building
bool has_sun();   // the shadow maps are ready

// Registers c8-c26 of the picture passes
void set_constants(IDirect3DDevice9 *dev, const camera &cam, float dots, float offset);

IDirect3DTexture9 *figure_mask();
IDirect3DTexture9 *shadow_map(int index);  // 0 near, 1 far, 2 figures, 3 and 4 near and far before the last change

// For look_temporal.cpp: remembers where figures and moving parts were in the last picture
void track_motion(bool on);
// Way of every visible point of them since the last picture, in texture space. z = 1. The targets are set by the caller
void draw_motion(IDirect3DDevice9 *dev, const float *offset);

// After the picture passes
void end_frame(IDirect3DDevice9 *dev);

// Style "Original": forget everything
void rest();

} // namespace look_scene
