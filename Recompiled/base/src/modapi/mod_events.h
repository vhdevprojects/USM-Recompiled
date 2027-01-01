#pragma once

#include "usm_mod_api.h"

// Events for mods and for modules of the base, so that the base never has to name one of them.
namespace mod_events {

// A smaller order comes first. Same order = who came first. False: there is no such event
bool subscribe(uint32_t event, int order, usm_event_fn function, void *user, const char *owner);

void send(uint32_t event, const void *data = nullptr);

// Texts of the game were read, see usm_event_texts
void texts(usm_texts_kind kind, const char **lines, int count);

// Number of the playthrough whose savegame stands in the slot, 0 = no savegame there. At any time, also in the main menu.
uint32_t playthrough_of(int slot);
// Behind the saving: the number of the running playthrough, which owns the slot now. 0 while hold_savegames is on.
uint32_t playthrough_saved(int slot);
// See save_lineage::list::first
uint32_t first_playthrough_of(int slot);

// See hold_savegames in usm_mod_api.h
void hold_savegames(bool on);

// Group of patches, behind all others: step, picture, savegames, level, main menu. The device sends its own (device.cpp).
void patch();

}  // namespace mod_events
