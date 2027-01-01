#pragma once

// The way from a running game back to the main menu inside this process, see MainMenuRestart in [Menu] of
// usm_modern.ini. What it rests on is described at the top of main_menu_return.cpp.
extern void main_menu_return_patch();  // after everything that has a place in the step of the game and in the picture

namespace main_menu_return {

// Nothing is stored. The pause menu may be open. With MainMenuRestart=1 or if something is not as expected the game is
// started again instead. false = neither is possible.
bool start();

// The picture is covered, the way back is not finished yet
bool is_active();

}  // namespace main_menu_return
