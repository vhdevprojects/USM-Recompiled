#pragma once

struct IDirect3DDevice9;

// Test help, off by default: starts the missions of the story one after another in one run and writes a line about each
// of them to usm_modern.log. See [StoryTest] in usm_modern.ini.
//
// It has no hooks of its own, arena.cpp calls it. Its sessions are those of the arena: a copy of the savegame is loaded and
// nothing is stored.
namespace story_tour {

// From arena_patch. child = this process was started by the one before, because the way to the main menu failed
void configure(bool child);
void cancel(const char *why);

// From the start of the game until the last mission is done. Always false with Tour=0.
bool is_running();

// Each step of the game, before it. Not while the main menu is being opened.
void advance(double dt);

// The picture is complete
void picture(IDirect3DDevice9 *dev);

}  // namespace story_tour
