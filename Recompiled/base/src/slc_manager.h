#pragma once

#include "mstring.h"
#include "variable.h"

#include <vector.hpp>

#include <set>

struct script_library_class;

struct slc_manager {
    static void init();

    static void add(script_library_class *slc);

    static void kill();

    static script_library_class *get_class(int class_index);

    static script_library_class *get(const char *a1);

    static void un_mash_all_funcs();
};

extern _std::vector<script_library_class *> *&slc_manager_class_array;

extern void register_standard_script_libs();

extern void slc_manager_patch();
