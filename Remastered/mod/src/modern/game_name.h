#pragma once

// The name "Ultimate Spider-Man Remastered" wherever the game writes its name as text: title of the window, error
// messages, credits. The logo and the covers of the missions are pictures, see mods\textures.
//
// Names of folders and registry keys ("Activision\Ultimate Spider-Man") are never touched: the savegames are there.
namespace game_name {

// Texts of data\usm_lt?.usm: "KEY=text"
void add_to_file(const char **lines, int count);

// Texts of GLOBALTEXT_*
void add_to(const char **texts, int count);

}  // namespace game_name

extern void game_name_patch();
