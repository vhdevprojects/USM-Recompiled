#pragma once

// Picture style: 0 = Original, 1 = Modern, 2 = Spider-Verse, 3 = Noir, 4 = Sixties. Whether it is Original is decided by render_choice.h.
extern int modern_look_get_style();
extern void modern_look_set_style(int style);

// Strength of Spider-Verse, Noir and Sixties in percent, one value for all of them
extern int modern_look_get_strength();
extern void modern_look_set_strength(int percent);

// F8 and photo mode: all styles but Original in turns, nothing with Original. direction 1 or -1
extern void modern_look_next_style(int direction);

// Adds the picture style row to the video tab of the PC options dialog (pause menu and main menu).
extern void modern_look_menu_patch();
