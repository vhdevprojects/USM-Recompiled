#pragma once

#include <cstdint>

struct controller {
    std::intptr_t m_vtbl;
    bool field_4;
    bool field_5;

    controller();

    void *operator new(size_t size);

    //virtual
    void kill();

    //virtual
    void resurrect();

    //virtual
    bool is_controller() const;
};

extern void controller_patch();
