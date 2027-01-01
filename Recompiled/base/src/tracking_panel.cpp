#include "tracking_panel.h"

#include "common.h"
#include "func_wrapper.h"

VALIDATE_SIZE(tracking_panel, 0x7Cu);

//@orig
//0x007327C0
tracking_panel::tracking_panel(from_mash_in_place_constructor *a2)
{
    THISCALL(0x007327C0, this, a2);
}

void tracking_panel::destruct_mashed_class()
{
    this->field_0.destruct_mashed_class();
    this->field_4.destruct_mashed_class();
    this->field_18.destruct_mashed_class();
}
