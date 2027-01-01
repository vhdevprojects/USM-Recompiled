#pragma once

bool wardrobe_is_open();

// The player controls the hero and sees him with the normal camera: no menu, no cutscene. For awards.cpp
bool wardrobe_in_normal_play();

extern void wardrobe_patch();
