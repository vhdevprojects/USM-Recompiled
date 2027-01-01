// Native part of a mod: a 64 bit library beside the translated game (proposal of try-out T1, version 1).
//
// mods\NAME\mod.json:   "native": { "windows": "native\\ultra.dll", "linux": "native/libultra.so", "api": 1 }
// The host loads it after the DLLs of the mods are mapped and before the game starts. The library has memory of its own (all of the 64 bit
// space); it reads the game through guest() and never keeps such a pointer longer than one call unless the game keeps the object.
// All calls come from the thread of the game (the one that owns Direct3D), except where noted.
#pragma once
#include <stdint.h>
#include <d3d9.h>
#ifdef __cplusplus
extern "C" {
#endif
#define USM_NATIVE_API 1

typedef struct usm_frame {
    uint32_t size;           // of this structure
    uint32_t number;         // picture
    double time;             // seconds since the start
    uint32_t width, height;  // of the picture of the world
    float view[4][4];        // world -> camera, rows, row vectors (v * M); row 3 = place of the world's origin
    float clip[4][4];        // world -> clip space of Direct3D (0 <= z <= w), without the offset below
    float offset[2];         // edge smoothing over time: add offset * w to clip x, y
    float near_z, far_z;
    float eye[3];            // camera in the world
    float hero[3];           // place of the hero, 0 0 0 without one
    uint32_t daytime;        // 0 day, 1 night, 2 rain, 3 sunset
    uint32_t style;          // 0 original, 1 modern, 2 comic
    uint32_t scene;          // guest address of the scene of the game (nglScene)
    uint32_t more;           // 1: only the parts taken so far, the game goes on with something that lies on them; 0: the solid world is finished
    uint32_t panel;          // 0: the whole picture. 1 and more: a world scene in a part of the picture (black bars, comic panels), number of it in this picture. Only meshes of 'scene' belong to it
    int32_t rect[4];         // of the panel in points: left, top, right, bottom. Its place is already in clip
    uint32_t panels;         // how many of them this picture has
} usm_frame;

typedef struct usm_targets {
    uint32_t size;
    IDirect3DDevice9* device;
    IDirect3DSurface9* color;  // no reference is handed over
    IDirect3DSurface9* depth;
    IDirect3DSurface9* light;  // read only if size covers it. passes(1) with HDR: picture of the world, alpha how much brighter than white. Else 0
} usm_targets;

typedef struct usm_host {
    uint32_t size, api;
    void (*log)(const char* text);
    void* (*guest)(uint32_t address);          // memory of the game
    double (*now)(void);
    uint32_t (*call)(uint32_t address, uint32_t ecx, int count, const uint32_t* arguments);  // a function of the game, only from its thread
    const char* game_folder;
    const char* mod_folder;
    const void* (*look)(void);     // struct usm_look_state_block of the mod (openusm-main/src/modern/render_choice_api.h), 0 = the mod has none. Only from the game's thread, inside the calls below. May be 0
    const void* (*choice)(void);   // struct usm_render_choice_block, the same way
    void (*hero)(int drawn);       // 1: the player's figure of this picture is ours (usm_city_frame.hero), the host sets it back at Present
    void (*lost)(const char* why); // the picture card is lost, nothing can be drawn any more: tells the player and ends the program. From any thread, does not return
} usm_host;

// One draw of the solid world, before the game makes it. Try-out only: the final interface should ask one step earlier, at the scene list
// (nglListAddMesh, 0x770360, needs that address in live.json), so that a whole mesh costs one question and no states are set for it.
typedef struct usm_draw {
    uint32_t primitive, indexed;
    int32_t base;
    uint32_t min, vertices, start, count;   // as in DrawIndexedPrimitive
    uint32_t stride, offset;                // of stream 0
    IDirect3DVertexBuffer9* vb;
    IDirect3DIndexBuffer9* ib;
    IDirect3DBaseTexture9* texture;         // stage 0
    IDirect3DVertexShader9* vs;
    IDirect3DPixelShader9* ps;
    IDirect3DVertexDeclaration9* declaration;
    const float (*constants)[4];            // vertex shader constants c0 .. c95 as the game set them, with the smoothing offset in them
    const float (*clip)[4];                 // as in usm_frame
    IDirect3DDevice9* device;
} usm_draw;

// One mesh the game puts into its scene list (nglListAddMesh 0x770360, FastListAddMesh 0x507690), before culling and choice of the level of detail.
// This is the place for the next stage: one question for a whole house, car or figure, and nothing of it is prepared for drawing if it is taken.
// The host needs no place in live.json for it: the game is translated with "gen2.js .. hooks=770360,507690", so the check of the code bytes by the mods still fits.
typedef struct usm_mesh {
    uint32_t mesh;                          // guest address of nglMesh: +0 name, +4 flags, +8 sections, +14 bones, +1C levels, +24 centre, +30 radius, +34 file
    const char* name;
    const float (*world)[4];                // mesh -> world, rows
    uint32_t params, shader_params;         // guest addresses, may be 0: scale, bones, flags; tint and the like
    uint32_t caller, scene;                 // guest addresses: who asks, into which scene
    uint32_t fast;                          // 1 = 0x507690: the game has culled it already
} usm_mesh;

// Written by the mod Remastered, read by the host: what no native part can find out itself. Exported by remastered.dll as variable "usm_look_state",
// all fields 4 bytes, in the memory of the game. Valid from the first BeginScene of a picture (look_temporal::frame) until Present.
//   size, version (1)
//   picture         counts up with every write; the host takes the numbers only if it has changed since the last Present
//   style           g_look.style: 0 original, 1 modern, 2 comic
//   flags           1 = this picture is moved by the offset (g_moving), 2 = the picture passes run over the world (style != 0 and not failed),
//                   4 = shadow maps ready (look_scene::has_sun), 8 = the hero is inside a building (look_scene::interior), 16 = photo mode, 32 = menu page over the world
//   offset[2]       look_temporal::g_offset in clip space, add offset * w to x and y; 0 0 without flag 1
//   mip_bias        look_temporal g_settings.mip_bias, valid for textures of the world while flag 1 is set (else 0)
//   sun[4]          direction to the sun or moon in the world, strength
//   sun_colour[4], ambient[4], haze[4]     as the passes use them (haze: colour, density)
//   exposure        factor from the picture to white of the screen (1 without HDR)
//   wet, rain       0 .. 1
typedef struct usm_look_state {
    uint32_t size, version, picture, style, flags;
    float offset[2], mip_bias, sun[4], sun_colour[4], ambient[4], haze[4], exposure, wet, rain;
} usm_look_state;

typedef struct usm_native {
    uint32_t size, api;
    void (*device)(IDirect3DDevice9* device);  // a new device; 0: it goes away
    void (*reset)(int after);                  // 0 before a Reset (let go of everything of the device), 1 after a successful one
    // The solid world is in color and depth, blended things, picture passes and HUD come later
    void (*world)(const usm_frame*, const usm_targets*);
    void (*present)(uint32_t number);          // before Present
    int (*draw)(const usm_draw*);              // 1: the native part draws it, the game leaves it out; 2: both draw it (comparison); 0: only the game. May be 0
    void (*stop)(void);
    int (*mesh)(const usm_mesh*);              // 1: the native part draws it, the game does not even put it on the list. May be 0
    void (*passes)(int over, const usm_targets*); // picture passes of the mod: 0 before the first, 1 after the last, with the same targets. May be 0
    int (*far_city)(void);                     // 1: the game leaves out its simplified far city (0x540380) in this picture. May be 0
} usm_native;

// The only export. Returns 0 if the library cannot work with this host.
typedef const usm_native* (*usm_native_start_t)(const usm_host*);
#define USM_NATIVE_START "usm_native_start"
#ifdef __cplusplus
}
#endif
