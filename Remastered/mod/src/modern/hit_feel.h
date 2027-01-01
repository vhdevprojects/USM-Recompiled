#pragma once

// Weight for heavy hits: a short stop, ink strokes, vibration and, very rarely, a comic word. See [HitFeel] in
// usm_modern.ini. Damage, moves and opponents are not touched.
extern void hit_feel_patch();

// Ends the stop at once, for whoever changes the speed of the world (slow motion of dodge.cpp).
extern void hit_feel_end_stop();
