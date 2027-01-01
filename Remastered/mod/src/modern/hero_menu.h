#pragma once

// Pause menu, "switch hero" after the end of the story: a small selection with Spider-Man, Venom and Carnage instead of
// the question. See [Carnage] HeroMenu in usm_modern.ini.
extern void hero_menu_patch();

// The selection is shown (or its keys are still held): other pages of the pause menu must not open.
extern bool hero_menu_is_open();
