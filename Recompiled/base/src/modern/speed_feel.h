#pragma once

// Speed you can feel: a wider view, wind and a softer edge of the picture, a kick for the boost while swinging
// and the good release. Settings: usm_modern.ini, section [SpeedFeel].
extern void speed_feel_patch();

namespace speed_feel {

// For camera.cpp while [Camera] SpeedFov is 0: widening of the view, 0 = none
float field_of_view();

// For look.cpp: how much softer the outermost edge of the picture is, 0 = not at all, 1 = as intended
float edge_blur();

// For feedback.cpp, true once for every event
bool take_boost();
bool take_release();

}  // namespace speed_feel
