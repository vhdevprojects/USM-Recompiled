#pragma once

// Pictures of the awards: mods/menu/award_icons.dds, a sheet of 9 x 6 own drawings. It is only loaded while the page
// or a notice is shown. Without the file everything here returns false and the old symbols are drawn.

#include "ui_canvas.h"

namespace award_icons {

// Call every frame that shows awards, before drawing. False: the pictures are not there
bool load();
// Call in all other frames, frees the pictures after a few seconds
void rest();

inline constexpr const char *MYSTERY = "mystery";  // secret award that is not reached yet
inline constexpr const char *TROPHY = "summary";   // several awards at once
const char *of_classic(int number);                // the 17 awards of the original

// Width of a picture on a card for the height h, at its upper edge. The right side is slanted
constexpr float card_width(float h) { return h * 1.097f; }
constexpr float notice_width(float h) { return h * 0.933f; }

// Left side upright, for the edge of a card. grey = not reached yet
bool draw_on_card(ui::canvas &c, const char *id, float x, float y, float h, bool grey);
// Both sides slanted, x as for canvas::panel with TILT
bool draw_on_notice(ui::canvas &c, const char *id, float x, float y, float h);

}  // namespace award_icons
