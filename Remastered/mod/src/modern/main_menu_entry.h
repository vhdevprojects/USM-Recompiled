#pragma once

#include "menu_view.h"

// "Main menu" above "exit game" in the pause menu, see MainMenuEntry in [Menu] of usm_modern.ini.
// The way itself is that of main_menu_return.cpp. For the game "exit game" stays selected while the new entry is chosen.
namespace main_menu_entry {

inline constexpr int PLACE = 7;  // in the shown list, "exit game" follows

// After the pause menu got its new look, which shows the entry
void install();
bool is_installed();

// The question of the entry is open: other shortcuts of the pause menu have to wait.
bool is_asking();

// Adds the entry and the question to the model. root: pause_menu_root
void fill(void *root, menu_view::pause_model &model);

// Pointer: place in the shown list -> number for the game, -1 = none
int pointer(int place);
// Pointer over the question. button: 0 or 1, -1 = none. Result as above
int pointer_button(int button);

}  // namespace main_menu_entry
