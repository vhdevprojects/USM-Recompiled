#pragma once

#include "marker.h"

#include "msimpletemplates.h"

struct ai_cover_marker : marker {
    simple_list<ai_cover_marker *>::vars_t simple_list_vars;
    string_hash field_74;

    ai_cover_marker(const string_hash &a2, int a3);

    static simple_list<ai_cover_marker *> &all_cover_markers;
};
