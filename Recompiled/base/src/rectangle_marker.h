#pragma once

#include "marker.h"

struct rectangle_marker : marker {
    int field_68;
    int field_6C;

    rectangle_marker(const string_hash &a2, unsigned int a3);
};
