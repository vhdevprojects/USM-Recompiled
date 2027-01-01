#pragma once

#include <cstdint>

struct IDirect3DDevice9;
struct IDirect3DTexture9;

// Flame on the head of a costume: Flame= in its suit.ini. Drawn in a picture only if the figure with this costume was drawn
// in it, so nothing can be left behind. Settings: usm_modern.ini, section [Suits], Flames=
namespace suit_flame {

struct style_t {
    bool on = false;
    uint32_t core = 0xF2FCFF;  // RRGGBB: middle, edge near the head, edge at the tips
    uint32_t edge = 0x2482FF;
    uint32_t tip = 0x5C3AEE;
    float height = 1;          // 1 = 0.27 m above the head
    // Head of its own instead of the mask (FlameHead=), in the standing figure: middle y z, half sizes x y z, left eye x y z,
    // lower back corner of the jaw x y z
    bool own_head = false;
    float head[11]{};
};

// "core edge tip height", every number may be left out from the end; "1" = the blue one, "" or "0" = none
style_t parse(const char *text);
void parse_head(style_t &style, const char *text);  // 11 numbers, anything else = the head below a mask

// From suits_patch(). false = unknown bytes, no flames
bool install();
bool is_installed();

// The picture style is done, target and depth of the world are still set (look.cpp)
void after_look(IDirect3DDevice9 *dev);

// The figure is being added to the picture. figure: 0 Spider-Man, 1 Venom, 2 Carnage. bones and place: 16 floats for each matrix.
// picture: the sheet of flames, it must stay alive for this and the next pictures. key: tells figures apart
void show(const style_t &style, int figure, const float *bones, int bone_count, bool world_bones, const float *place, IDirect3DTexture9 *picture, const void *key);

}  // namespace suit_flame
