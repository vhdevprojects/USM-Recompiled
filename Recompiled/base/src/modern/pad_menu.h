#pragma once

#include "controller_ini.h"

// Same behaviour of all menus and dialogs: one step when a direction is pressed, further ones while it is held.
// See MenuRepeat in [Controller] of usm_modern.ini.
extern void pad_menu_patch();

enum class menu_direction { up, down, left, right };

// Cross-shaped buttons or left stick of the pad. The stick has to come back some way before the direction counts as
// released, and a slanted one gives a single direction.
extern bool pad_menu_down(menu_direction direction);

// Seconds
extern double pad_menu_delay();
extern double pad_menu_interval();

// One for each page: true when the step is due. held: number of the direction that is held, -1 = none
struct pad_menu_repeat {
    int last = -1;
    double next = 0;

    bool step(int held, double now)
    {
        if (held != last) {
            last = held;
            next = now + pad_menu_delay();
            return held >= 0;
        }
        if (held < 0 || now < next || pad_menu_interval() <= 0) {
            return false;
        }
        next = now + pad_menu_interval();
        return true;
    }
};

// True once after a dialog with its own loop (options, questions) was open. The keys that are still held then belong
// to the dialog.
extern bool pad_menu_after_dialog();
