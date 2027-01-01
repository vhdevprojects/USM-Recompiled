#pragma once

struct nglFont;

enum class pad_style { keyboard, dualsense, dualshock4, xbox, nintendo };

// Copy of the button font of the game (i_button_icons, font 3) with symbols for the given pad. The characters are the same as
// in the original, so the text code of the game can use it unchanged. nullptr = not possible (yet).
extern nglFont *prompt_font(pad_style style, nglFont *original);
