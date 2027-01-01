#pragma once

namespace ui {
class canvas;
}

// Loading screens in the look of the new menus, see LoadingSkin in [Menu] of usm_modern.ini. Replaces the red sign
// "LOADING" of the mission manager, which was made for 4:3: after "continue" and "load", before missions (there the
// comic cover stays) and when a picture faded to black has to wait for data.
extern void load_screen_patch();  // before all modules that draw into the finished picture

namespace load_screen {

// The small animated sign at the bottom right, for the covers of other modules
// symbol: ui::symbol_id of the hero, -1 = the one who was played last
void draw_sign(ui::canvas &c, int symbol = -1);

}  // namespace load_screen
