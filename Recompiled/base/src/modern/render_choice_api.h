// What the player chose for the new renderer, for the program that runs the game (the 64 bit host). Plain C, no pointers inside.
//
// Exported by binkw32.dll: const struct usm_render_choice_block *usm_render_choice(void). The address stays the same for the whole run.
// Everything is a little endian number of 32 bits. "changes" is raised last, after all other values.
//
// In the other direction the host sets two environment variables before the mods load and may change them while the game runs:
//   USM_RENDERER     = ready (the new renderer runs, or can be switched on at once; it stays "ready" when the player switches to Original
//                      while playing) / original (started with the original graphics, the new ones need a restart) / failed
//   USM_RENDERER_WHY = one line of text for "failed"
// Without USM_RENDERER there is no new renderer (32 bit version).
#pragma once

#include <stdint.h>

#define USM_RENDER_CHOICE_VERSION 1u

enum { USM_REFLECTIONS, USM_SHADOWS, USM_DISTANCE, USM_SMOOTHING, USM_ROOMS, USM_RAIN, USM_PEOPLE, USM_CARS, USM_RENDER_LEVELS };

struct usm_render_choice_block {
    uint32_t version;   // USM_RENDER_CHOICE_VERSION
    uint32_t size;      // of this block in bytes, new values are added at the end
    uint32_t changes;   // 0 = not filled yet
    int32_t remastered; // 1 = Remastered, 0 = Original
    int32_t style;      // 1 = Modern, 2 = Spider-Verse, 3 = Noir, 4 = Sixties
    int32_t strength;   // Spider-Verse, Noir, Sixties, all four in percent, 0 to 100
    int32_t dots;
    int32_t offset;
    int32_t ink;
    int32_t level[USM_RENDER_LEVELS]; // resolved ("auto" is never seen here), ranges as in city_levels
    int32_t open;       // 1 = the settings page is shown, more changes may follow. Does not raise "changes"
};

// Written by the host before the mod puts its look on the same picture, on the thread that draws. Read by look.cpp.
// Exported by binkw32.dll: struct usm_city_frame_block *usm_city_frame(void), fixed address.
struct usm_city_frame_block {
    uint32_t version;  // 1
    uint32_t size;
    uint32_t city;     // 1 = the city in this picture was drawn by the new renderer, it already has light, ink and haze
    uint32_t depth;    // IDirect3DTexture9 of the game's side, R32F, as large as the picture: depth of that city, counted as in the depth buffer of
                       // the game, 1 = nothing of the city there. Only good for this picture, never released by the mod. 0 = none:
                       // the mod works on the whole picture as without a new city
    // Read up to size only: older hosts end here
    uint32_t hero;     // 1 = the player's figure in this picture was drawn by the new renderer, with everything on it: no flames of the mod
};

// Written by look.cpp after every picture. Exported by binkw32.dll: struct usm_look_state_block *usm_look_state(void), fixed address.
struct usm_look_state_block {
    uint32_t version;  // 1
    uint32_t size;
    int32_t style;     // the look the mod puts on: 0 = none, 1 = Modern, 2 = Spider-Verse, 3 = Noir, 4 = Sixties
    int32_t moved;     // 1 = the next picture is drawn with the offset below (smooth edges over time)
    float offset_x;    // clip space, 0 while moved is 0
    float offset_y;
    // Read up to size only: older mods end here
    float hour;        // time of day shown, 0 to 24
    uint32_t wearing;  // the player's figure as last drawn: 1 = head without the mask, 2 = backpack, 4 = web shooters, 8 = flames
    char suit[32];     // figure/id of its costume ("spider/noir"), "" = the original look or a figure without costumes
    char shooters[32]; // id of the web shooters, "" = none
    // Read up to size only: older mods end here
    float rain;        // 0 to 1, daytime::now().rain
    // Only the player's figure, filled when it is put on the list of the game, 0 again after Present
    float torn;        // battle_damage::level(): how torn the costume looks, 0 to 3
    float torn_head;   // the same of the head
    uint32_t torn_flags; // 1 = closing, 2 = the face must not show, 4 = a jump, no movement in between, 8 = Carnage throws his whips
    float face[14];    // shares of the moods of a face without the mask or below a torn one, in the order of face_expression.cpp (S_CALM .. S_DOWN)
    // The two below are a pointer into the memory of the game and valid for this picture only
    const float *cloth; // clothes that hang loose: the corners as motion::cloth_buffer moved them, 16 floats each (place, normal, texture, 4 bones, 4 weights), 0 = none
    uint32_t cloth_n;  // number of corners
    // Read up to size only: older mods end here
    uint32_t face_marks; // grime, scratches and bruises on the bare face, step 0 to 6
    // Read up to size only: older mods end here. All 0 without [Hdr] and FlipOutput
    uint32_t hdr;        // 1 = real HDR output is in use
    uint32_t light;      // IDirect3DSurface9 of the game's side, only while the picture passes run: the picture of the world, alpha how much brighter than white
    uint32_t showing;    // 1 during one TestCooperativeLevel: the picture is finished and will be shown without Present of Direct3D 9
};

#ifdef __cplusplus
extern "C" const struct usm_render_choice_block *usm_render_choice();
extern "C" struct usm_city_frame_block *usm_city_frame();
extern "C" struct usm_look_state_block *usm_look_state();
#endif
