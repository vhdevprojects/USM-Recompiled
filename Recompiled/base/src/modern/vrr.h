#pragma once

// Displays with a variable refresh rate (G-SYNC, FreeSync, HDMI VRR). [Render] VRR in usm_modern.ini.
//
// Such a display shows a picture when it is finished, as long as the pictures come slower than its highest rate. The
// only thing the game has to do for that is to stay a little below that rate; vertical sync catches the rest.
// "auto" does this only if the graphics driver says that VRR is enabled for the display of the game. At the moment only
// NVIDIA's driver is asked. Nothing is changed in Windows, in the driver or in the display.
namespace vrr {

void start();

// The picture limit to use now. wanted: the one of the player, 0 = none
int limit(int wanted);

// Once per picture: has the window moved to another display, was the mode changed, was something switched on?
void frame();

}  // namespace vrr
