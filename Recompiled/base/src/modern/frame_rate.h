#pragma once

// Steps per frame that the original counts instead of measuring them in seconds. The game was built for
// 30 simulation steps per second. Settings: usm_modern.ini, section [Render], HighFpsFixes.

extern void frame_rate_patch();

// Called by the frame limiter with the length of every simulation step.
extern void frame_rate_step(float seconds);

// Share that remains of a difference after this step if it is multiplied by 0.5 every 1/30 s
extern float frame_rate_half();

// value += seconds, without the rounding loss of a float after hours. clock: 0 or 1
extern void frame_rate_advance_clock(int clock, float &value, float seconds);
