#pragma once

#include <cstdint>

// Spider-Man in a fight: a kick out of the swing, attacks that leap to an enemy further away, a landing that makes those
// around him stagger. See [SpiderMoves] in usm_modern.ini. Not part of the original.
namespace spider_combat {

// Every step from spider_moves.cpp: hash of his state, "hero" node, controller, and the change of state the game wants
void step(uint32_t state_name, uint32_t node, uint32_t pad, float dt, void *transition);

// He has landed here: whoever is close staggers, without damage. How many
// He is in the kick out of the swing: no wall run meanwhile
bool kicks();
// Round on the web: how far he draws up his legs, 0 = stretched, 1 = as in a somersault; below 0 = no loop
float loop_bend();
int stagger(float x, float y, float z);

}  // namespace spider_combat

extern void spider_combat_patch();
