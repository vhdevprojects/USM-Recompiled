#pragma once

#include "actor.h"

struct visual_item : actor {
    bool field_C0;
    int field_C4;

    visual_item(const string_hash &a2, unsigned int a3);
};
