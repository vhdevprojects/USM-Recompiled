#pragma once

// The look of Carnage's own way of moving: poses of his own animations (CNG_ of the boss) over the pose of the game, and
// two of his tentacles as ropes to a wall or as blades on his arms. What he does and when is decided in symbiote_moves.cpp.
namespace carnage_travel {

// Order as in CLIPS of carnage_pack.cpp
enum clip { LAUNCH, FLY, LAND, POUNCE, STRIKE, GATHER, THROW, TUMBLE, CLIP_COUNT };

// Everything is there: his animations are in the pack and the game has given him a pose once.
bool ready();

// Plays a part of a clip (0 to 1) at a speed (1 = as made), then stays on the last pose or begins again.
// blend: seconds from the pose before to this one
void show(clip what, float from, float to, float speed, float blend, bool loop = false);
bool shows(clip what);
bool shown();         // any own pose is on
float progress();     // 0 to 1 within the part
void lean(float angle, float speed = 12);  // whole body, radians, positive = head forward and down
void leave(float seconds);                 // back to the pose of the game

struct point {
    float x, y, z;
};
void ropes(point left, point right, float grown);  // from the hands to two places in the world, grown 0 to 1
void blades(float length);                         // metres beyond the hands
void no_tubes();

void advance(float dt);  // once per frame while he is played
void off();              // at once

}  // namespace carnage_travel

extern void carnage_travel_patch();
