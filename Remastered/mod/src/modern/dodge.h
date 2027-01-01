#pragma once

// Dodging with a button, see [Dodge] in usm_modern.ini.
extern void dodge_patch();

// The hero is in the middle of a dodge.
extern bool dodge_is_active();

// Dodges at the right moment since the start of the game (focus.cpp).
extern unsigned dodge_in_time_count();

// Called while a hit is reported: it is the strengthened counter after a dodge at the right moment.
extern bool dodge_counter_hit();

// The speed the world should have right now: 1, or that of the slow motion.
extern float dodge_world_speed();
