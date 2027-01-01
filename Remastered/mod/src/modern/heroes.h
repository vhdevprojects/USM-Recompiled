#pragma once

// When Venom can be chosen in the free city: from the end of the mission "The Great Escape" on instead of only after the
// story. Carnage stays for the time after the story. Settings: usm_modern.ini, section [Heroes].
//
// Before the end of the story the scripts of the game turn the player back into Spider-Man after every change and every
// race. Only while Venom was chosen in the menu, that one line is skipped in the loaded script. As soon as a mission of
// the story begins everything is as in the original again. The savegame is not touched.
namespace heroes {

bool venom_is_free();

// Story finished
bool carnage_is_free();

// Before the end of the story: only in the free city. Afterwards always true, the game has its own rules then.
bool may_change();

// "Change Hero" is missing in the pause menu
bool is_entry_hidden();

// For story_tour.cpp: what "Change Hero" does after the page of the menu. false = not possible
bool change_by_hand();
// Starts a function of the city script that has no parameters. false = not found
bool start_city_function(const char *name);

}  // namespace heroes

// After carnage_patch and gang_boss_patch, whose calls it continues
extern void heroes_patch();
