#pragma once

namespace ui {
class canvas;
}

// Arena: boss fights and waves of enemies from the main menu, see [Arena] in usm_modern.ini.
extern void arena_patch();

namespace arena {

// The current session belongs to the arena: nothing of it may be stored, neither by the game nor by other modules.
bool is_session();

// --- For the main menu (menu_skin.cpp). The entry stands between "load" and "options"; for the game "load" stays
// selected while it is chosen.
inline constexpr int MENU_PLACE = 3;

// Call it when the list is drawn. false = no entry.
bool menu_entry();
bool menu_selected();
// Pointer: place in the shown list -> number for the game, -1 = none
int menu_pointer(int place);

// For the pause menu: back to the main menu, nothing is stored. false = not possible
bool return_to_main_menu();

// --- For main_menu_return.cpp
// Starts the game again and ends this process. false = not possible
bool restart_process();
// The way to the main menu begins, and the city is empty: the session is over, the next one starts from the main menu.
void leave_for_menu();
void left_for_menu();

// --- For story_tour.cpp: a session without a fight. The copy of the data stands at a step of the story
// (gv_num_current_story), the city is free and nothing is stored.
enum class tour_state { off, loading, playing, failed };
tour_state tour_now();
bool tour_load(int story);  // from the main menu or during a session. false = not possible now
// Main menu: presses the key of the start page, true = the list is free and no savegame is being read
bool menu_is_ready();

// --- For load_screen.cpp
// The data or the mission of a fight is being loaded
bool is_loading();
// The cover of the fight. false = no session with a fight
bool draw_loading(ui::canvas &c);

}  // namespace arena
