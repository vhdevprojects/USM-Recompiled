#include "cut_scene_segment.h"

#include "camera_setup_entry.h"
#include "common.h"
#include "func_wrapper.h"
#include "tracking_panel.h"

VALIDATE_SIZE(cut_scene_segment, 0xB0u);

//@orig
//0x007425B0
cut_scene_segment::cut_scene_segment(from_mash_in_place_constructor *a2)
{
    THISCALL(0x007425B0, this, a2);
}

//@unchecked
//0x00741DC0
void cut_scene_segment::destruct_mashed_class()
{
    this->field_10.destruct_mashed_class();
    this->field_20.destruct_mashed_class();
    this->field_34.destruct_mashed_class();
    this->field_48.destruct_mashed_class();
    this->field_5C.destruct_mashed_class();
    this->field_70.destruct_mashed_class();
    this->field_84.destruct_mashed_class();
    this->field_94.destruct_mashed_class();
    this->field_98.destruct_mashed_class();

    if (this->field_C != nullptr) {
        this->field_C = nullptr;
    }
}
