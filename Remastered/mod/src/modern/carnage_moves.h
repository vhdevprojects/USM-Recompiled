#pragma once

#include "prompt_glyphs.h"

#include <string>
#include <vector>

// Combat of the playable Carnage: own attack set and rampage mode, see [Carnage] in usm_modern.ini.
extern void carnage_moves_patch();

// True while the player controls Carnage. Asks carnage::is_active() of carnage.h (hero switch) as soon as
// that file lies next to this one, until then a provisional check of the hero object.
extern bool carnage_is_active();

// For the HUD. 0..1: fills with hits, runs empty while the rampage lasts. 0 when Carnage is not active.
extern float carnage_rampage_level();

// Takes a part (0..1) of the bar. false = not that much there, nothing taken
extern bool carnage_rampage_spend(float part);

// True while the rampage lasts. Level 1 and not active = ready, waits for the button.
extern bool carnage_rampage_active();

// His dive (symbiote_moves.cpp): everybody within reach is struck down, damage as in his own set of attacks. Returns how many,
// -1 while his set of attacks is off
extern int carnage_blow(float reach, float damage, float below, float above);

// True while he drains a victim
extern bool carnage_is_draining();

// What starts the rampage, for drawing: names of the buttons of the pad or of the key. Empty = nothing to press.
extern std::vector<std::string> carnage_rampage_keys(pad_style style);
