#pragma once

#include <cstdint>

// Carnage as a playable figure. For the game he is Venom with changed pack data (carnage_pack.h): the savegame,
// missions and scripts only ever see "venom". Every hero change that is not requested here loads the real Venom.
namespace carnage {

// Story finished (or [Carnage] Force=1) and the data files are usable. Needs a loaded level.
bool is_available();

// The hero selection can be used. Before the end of the story it offers Venom, but not Carnage, see heroes.h.
bool has_selection();

// Carnage is the current player figure.
bool is_active();

// true if request_switch would be accepted now: a figure is there, no mission runs, no other change is under way.
bool can_switch();

// on: to Carnage, off: back to the figure before him. The change happens in the next frames of the running game
// (not while it is paused). false = not possible now, nothing happens.
bool request_switch(bool on);

// For the hero selection of the pause menu (hero_menu.h), which is only shown when has_selection().
enum hero_t { SPIDER_MAN, VENOM, CARNAGE, HERO_COUNT };
hero_t current_hero();

// false = not during the mission or race that runs now, or not free yet
bool can_choose(hero_t hero);

// menu: pause_menu_root without a question. Closes the menu and changes to that figure. false = nothing happened
bool choose_in_menu(void *menu, hero_t hero);

// Called with the changed pack before the game unpacks it, for adjusting AI and animation data of Carnage only.
using pack_hook = void (*)(uint8_t *pack, uint32_t size);
void set_pack_hook(pack_hook hook);

}  // namespace carnage

extern void carnage_patch();
