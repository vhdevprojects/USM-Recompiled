#pragma once

#include "battle_damage.h"

#include <cstdint>

struct IDirect3DVertexBuffer9;

// Battle damage of the living suits: what differs from cloth. battle_damage.cpp asks it how far the openings should be,
// look_scene.cpp for the constants of look_shader_symbiote.h.
namespace battle_symbiote {

struct advice_t {
    int level = 0;
    float open = 0;       // seconds for one level, 0 = as in damage.ini
    float close = 0;
    bool whips = false;   // Carnage's rampage: whole, but his whips are out
};
// Venom: hunger is no wound, only hits open him, and he grows together by himself after a while.
// Carnage: draining a victim and the rampage close him. The black suits follow their health.
// fresh: loaded or changed, nothing may move
advice_t advise(const battle_damage::wearer_t &w, float health, float passed, bool fresh);

// difficulty.cpp: this much of the health was taken by hunger, 1 = all of it
void add_hunger(float share);
bool whips_out();  // as in the last advice

// Colours and movement for the shaders
struct look_t {
    float mass[4], mass_head[4], gloss[4], living[4];  // c217 (body, head), c218, c219 of the pixel shader
    float strands[4][4];                               // c210-c213 of the vertex shader, w of the third: see pixel
    bool light = false;                                // Anti-Venom
    bool carnage = false;
};
// pixel: height of a pixel at a distance of one metre
const look_t &look(float pixel);

// How far every strand of this piece is stretched at the moment, for c100 on. registers: c0-c91 of the game (bones from
// c11 on, factor and offset of the bone index in c90). Result: number of strands, 0 = not usable
constexpr int MAX_STRANDS = 96;
int stretch(IDirect3DVertexBuffer9 *vertices, uint32_t version, const float (*registers)[4], float (&out)[MAX_STRANDS][4]);

// Pieces of strands.mesh, bits of "levels": 20-21 level of the opening, 22 = only while it opens
bool is_piece_open(uint32_t levels);

}  // namespace battle_symbiote
