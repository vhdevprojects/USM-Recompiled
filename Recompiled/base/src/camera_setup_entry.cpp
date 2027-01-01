#include "camera_setup_entry.h"

#include "common.h"
#include "func_wrapper.h"

VALIDATE_SIZE(camera_setup_entry, 0x38u);

camera_setup_entry::camera_setup_entry(from_mash_in_place_constructor *a2)
{
    THISCALL(0x00732680, this, a2);
}

void camera_setup_entry::destruct_mashed_class()
{
    this->field_0.destruct_mashed_class();
    this->field_10.destruct_mashed_class();
    this->field_20.destruct_mashed_class();
}
