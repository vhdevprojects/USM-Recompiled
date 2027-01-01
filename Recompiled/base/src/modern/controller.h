#pragma once

#include "pad_bindings.h"

#include <string>
#include <vector>

// Native gamepad support (XInput, DualSense, DualShock 4 and Switch Pro Controller), see [Controller] in usm_modern.ini.
extern void gamepad_patch();

// For the button prompts (prompts.cpp).
struct gamepad_usage {
    double idle_seconds = 0.0;  // since the last input of any connected pad
    bool sony = false;          // neither sony nor nintendo: Xbox/XInput
    bool dualshock4 = false;
    bool nintendo = false;
};

// False when no pad was used yet or the pad support is switched off.
extern bool gamepad_last_used(gamepad_usage &out);

// Button bound to an action of [Controller] ("Jump", "WebSwing", ...) under its PlayStation name
// ("cross", "l2", "options", ...), nullptr = none. The first one if there are several.
extern const char *gamepad_binding(const char *ini_key);

// The same, but a trigger is preferred: L2 + R2 for the zip, although R1 shoots webs as well.
extern const char *gamepad_trigger_binding(const char *ini_key);

// True while a button of the action is held, as of the last poll of the game.
extern bool gamepad_action_down(const char *ini_key);

// Switch pad: the buttons count by their letters (A = cross) instead of their place (B = cross).
extern bool gamepad_nintendo_labels();

// Dodge ([Controller] Dodge: circle in the modern layout, r1 in the classic one). Never in menus.
// pressed: true for 0.15 s from the press on, or until it is consumed. On a wall the button lets go of it, so ask
// wall_stick_on_wall() (wall_stick.h) first and do not dodge there.
extern bool gamepad_dodge_down();
extern bool gamepad_dodge_pressed();
extern void gamepad_dodge_consume();

// He clings to walls without a button (WallStick).
extern bool gamepad_auto_wall();

// Layout and bindings, for the settings page. All changes count at once and are written to usm_modern.ini.
// Labels: pad_menu_texts.h, names of buttons: pad_names.h.
extern pad_bindings::layout_t gamepad_layout();
extern void gamepad_set_layout(pad_bindings::layout_t layout);  // custom: what the player had bound last
extern const pad_bindings::table_t &gamepad_table();            // the bindings in use
extern void gamepad_set_table(const pad_bindings::table_t &table);  // becomes the custom layout

// Change one button of the layout in use, which becomes the custom one. See pad_bindings::assign and ::conflicts.
extern bool gamepad_assign(int action, size_t slot, uint32_t source, pad_bindings::on_conflict mode);
extern bool gamepad_unassign(int action, size_t slot);

// "Press a button": the game sees no buttons until one was chosen and let go again. The state stays done (source is the
// button) or cancelled (time is up) until the next start.
extern void gamepad_capture_start(double timeout);
extern void gamepad_capture_cancel();
extern pad_bindings::capture::state gamepad_capture_state(uint32_t &source);

// Line for usm_modern_controller.log, only written with Log=1 or a test script
extern void gamepad_log(const char *text);

// Reads [Controller] anew after other values were changed. Device, Enabled and DisableDirectInputPads need a restart.
extern void gamepad_reload();

// True while the button ("l3", "cross", ...) is held on the active pad, as of the last poll of the game.
extern bool gamepad_button_down(const char *name);

// The same, but a button of the combination below only counts once it is clear that it was meant alone.
extern bool gamepad_click_down(const char *name);

// These buttons do not reach the game until the next call with an empty list and until they were let go once.
// gamepad_button_down() still sees them.
extern void gamepad_hold_back(const std::vector<std::string> &names);

// L3 and R3 pressed together (photo.cpp). The game then sees neither of them, a single one reaches it 0.12 s later.
// False: other buttons, they are not supported.
extern bool gamepad_set_combination(const std::vector<std::string> &names);
extern bool gamepad_combination_down();

// What the player can change in the options of the game (controller_menu.cpp). Written to usm_modern.ini.
struct gamepad_options {
    bool invert_x = false;   // right stick to the right turns the view to the left
    bool invert_y = false;   // right stick up lowers the view
    float vibration = 1.0f;  // 0 = off, 1 = normal, up to 3
};

// False when the pad support is switched off.
extern bool gamepad_get_options(gamepad_options &out);
extern void gamepad_set_options(const gamepad_options &options);

// Sticks (left x, y, right x, y: -1 to 1, right and up are positive) and triggers (0 to 1) of the last poll of the game.
// False when the pad support is switched off.
extern bool gamepad_axes(float (&sticks)[4], float &l2, float &r2);

// Back in the menus: circle (B) or as in the original triangle (Y).
extern bool gamepad_circle_is_back();

// For tests of other modules (city_people.cpp, TestWalk): instead of the pad. button: "cross", "square", ... or nullptr.
extern void gamepad_test_input(bool on, float lx = 0, float ly = 0, const char *button = nullptr);

// One short vibration, if the player has not switched it off. Strength 0 to 1.
extern void gamepad_pulse(float strong, float weak, double seconds);

// Reads the pad anew, for loops in which the game does not poll it.
extern void gamepad_refresh();
