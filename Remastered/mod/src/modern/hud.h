#pragma once

// New game HUD: minimap, health bars, timer, race/chase meters, mission box. Settings: usm_modern.ini, section [Hud].
extern void modern_hud_patch();

// Theme of the player's health bar: portrait, name, colours.
enum class Held { spider, peter, venom, carnage };

// Stays until hud_set_hero_auto(). Without a call the HUD follows the game (Spider-Man or Venom).
extern void hud_set_hero(Held hero);
extern void hud_set_hero_auto();

// Second bar below the health: value 0 to 1, active = rampage running (bar glows). Call it whenever the value
// changes. Not shown before the first call; hud_hide_rampage() removes it again.
extern void hud_set_rampage(float value, bool active);
extern void hud_hide_rampage();

namespace ui {
class canvas;
}

// Additional part of the HUD (crimes.cpp), called while the picture is built. y = first free line at the top in the
// middle. Only called while the minimap is shown. One layer.
extern void hud_set_layer(void (*draw)(ui::canvas &canvas, float y));

// More of them, drawn one after the other (side_jobs.cpp, storm_race.cpp)
extern void hud_add_layer(void (*draw)(ui::canvas &canvas, float y));

// Below everything else of the HUD, also without the minimap (speed_feel.cpp). One layer.
extern void hud_set_under_layer(void (*draw)(ui::canvas &canvas));

// Asked once per picture: place of a small job on the minimap in world coordinates, false = none
extern void hud_set_job_marker(bool (*place)(float &x, float &z));

// Message in the mission box (bonus) for a while, in place of a text of the game. '\n' starts a new paragraph.
// Windows-1252. The time runs while the HUD is on screen. Nothing happens with the original HUD.
extern void hud_show_message(const char *text, float seconds);

// Health of the player from 0 to 1, below 0 = not shown yet
extern float hud_hero_health();
