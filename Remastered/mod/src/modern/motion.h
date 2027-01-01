#pragma once

#include <cstdint>

// Movement of the hero, try-out T5: a layer on the finished pose just before it is drawn. The simulation never sees it.
// Settings: usm_modern.ini, section [Motion]. How it works: motion.cpp.
extern void motion_patch();

namespace motion {

// Bone matrix in the world as it is drawn, null = the layer is not at work
const float *drawn_bone(int bone);

// After a high fall: down on one knee and a fist, the other arm behind him. He stays like this for so many seconds unless he
// moves. Only the drawn figure. False = this figure cannot do it. Called by spider_moves.cpp
bool land_like_a_hero(float seconds);
void end_heroic();
bool heroic();

// Tricks in the air: 0 = two somersaults, 1 = backwards and stretched, 2 and 3 = a screw to the left and to the right. Held, he
// stays in a pose at the end. "stop" ends one quickly, for a web or a blow. False = one is still running
bool trick(int which);
void trick_hold(bool held);
void trick_stop();
bool trick_running();

// Legs while he hangs on a web: posture 0 to 3, -1 = as before; weight 0 = as the game has them
void swing_legs(int posture, float weight);
void loop_legs(float bend);  // both together, 0 = stretched, 1 = drawn up; swing_legs ends it

// The whole figure in a fighting pose until it is called with "false": 0 = both feet in front while he hangs on the web, 1 = a leap
// with one foot in front
// tilt = radians by which his front has to sink to point at the enemy
bool strike(int which, bool on, float tilt = 0);

// Head first towards the ground; "tilt" turns the whole pose, below 0 = flatter. And the fast run, drawn over the run of the game
bool dive(bool on, float tilt = 0);
bool sprint(bool on);

// Cloth, called by suits.cpp for a piece of clothes: another vertex buffer for this picture, or null
struct cloth_request {
    const void *key;             // the piece, as long as it exists
    const uint8_t *vertices;     // 64 bytes each, see suits.cpp
    uint32_t count;
    const uint16_t *bones;
    uint32_t bone_count;
    const float *inverse_bind;   // 16 floats per bone of the mesh
    const uint16_t *indices;     // triangles, tell which corners are one connected piece
    uint32_t index_count;
};
void *cloth_buffer(const cloth_request &request);  // IDirect3DVertexBuffer9
const float *cloth_corners(const void *key, uint32_t &count);  // the same corners in main memory, 16 floats each; null if this piece was not moved for this picture
void forget_cloth(const void *key);

}  // namespace motion
