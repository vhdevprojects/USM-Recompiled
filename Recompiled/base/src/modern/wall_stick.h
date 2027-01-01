#pragma once

// Holding on to walls without a button, see WallStick in [Controller] of usm_modern.ini. Called by gamepad_patch().
extern void wall_stick_patch();

// The hero of the player clings to a wall or ceiling. The dodge button lets go there, so it must not dodge.
extern bool wall_stick_on_wall();
