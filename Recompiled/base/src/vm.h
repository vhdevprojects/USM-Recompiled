#pragma once

#include <cstdint>

#include "script_library_class.h"
#include <vm_stack.h>

#include <vector.hpp>

struct mString;
struct script_instance;

struct slf__set_mission_text__num__t : script_library_class::function {
    //virtual
    bool operator()(vm_stack &stack, script_library_class::function::entry_t a2);
};

struct slf__bring_up_dialog_box_title__num__num__num__t {
    std::intptr_t m_vtbl;

    //virtual
    bool operator()(vm_stack &stack, script_library_class::function::entry_t a2);
};

struct slf__set_mission_text_box_flavor__num__t {
    //virtual
    bool operator()(vm_stack &stack, script_library_class::function::entry_t);
};

extern mString *generate_pack_name(mString *out, const char *a2, vm_stack &stack);

extern void vm_patch();
