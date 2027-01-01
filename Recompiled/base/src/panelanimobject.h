#pragma once

#include <cstdint>

#include "mash_virtual_base.h"
#include "float.hpp"
#include "panel_layer.h"

struct mash_info_struct;

struct PanelAnimObject : mash_virtual_base {
    float field_4;
    float field_8;
    int field_C;
    char field_10;

    PanelAnimObject();

    PanelAnimObject(int);

    //virtual
    void unmash(mash_info_struct *a1, void *a3);

    //virtual
    void Update(Float a2);

    /* virtual */ void StartAnim(bool a1);

    //virtual
    double GetZvalue();

    //virtual
    void SetZvalue(Float a1, panel_layer a2);

    //virtual
    bool IsShown();

    //virtual
    int get_mash_sizeof();

    //virtual
    void SetShown(bool a2);
};
