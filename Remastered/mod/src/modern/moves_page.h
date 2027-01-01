#pragma once

#include "menu_view.h"
#include "prompt_glyphs.h"
#include "rich_text.h"

// Page "Moves": everything the character of the moment can do and what to press for it. Opened from the pause menu (F1 or
// square) and from Options, Controls. See [Moves] in usm_modern.ini. The moves themselves: moves_data.cpp.
extern void moves_page_patch();

// Text with marks such as ~grab or ~punch: they become the button or key that is bound right now
extern rich_text::paragraph moves_page_text(const char *text, pad_style style);

// Hint for the bar of the pause menu. False = page is switched off.
extern bool moves_page_hint(menu_view::hint &out, pad_style style);
