#pragma once

// Page "Cheats" of the options, available from the start. Replaces the five hidden button codes of the original page for
// the controller (0x00579041), whose switches at 0x00960E18 still open the galleries.
// Settings: usm_modern.ini, section [Cheats]; the ones for costumes, bosses and Carnage stay in their own sections.
namespace cheats {

// Once per picture of the game (settings_menu.cpp)
void step();

}  // namespace cheats

extern void cheats_patch();
