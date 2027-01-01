#pragma once

#include "prompt_glyphs.h"

#include <string>
#include <vector>

// Movement and abilities that tell Venom and Carnage apart, see [Symbiote] in usm_modern.ini.
extern void symbiote_moves_patch();

// Venom's hunger. 0..1: fills with hits and eating, runs empty while the hunger lasts. 0 when he is not played.
extern float venom_hunger_level();
extern bool venom_hunger_active();
// Takes a part (0..1) of the bar. false = not that much there, nothing taken
extern bool venom_hunger_spend(float part);

// For the HUD: the bar of the rampage belongs to Venom now, and what starts the hunger.
extern bool venom_hunger_shown();
extern std::vector<std::string> venom_hunger_keys(pad_style style);

// For the list of moves: 0 = dive with blades, 1 = tentacles to a wall, 2 = up the wall with claws is on, see [Carnage]
extern bool carnage_way(int which);
