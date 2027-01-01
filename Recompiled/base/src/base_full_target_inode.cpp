#include "base_full_target_inode.h"

#include "common.h"
#include "func_wrapper.h"

namespace ai {
VALIDATE_SIZE(base_full_target_inode, 0x84);

//0x006A1910
base_full_target_inode::base_full_target_inode()
{
    THISCALL(0x006A1910, this);
}

//0x006A1990
base_full_target_inode::base_full_target_inode(from_mash_in_place_constructor *a2)
{
    THISCALL(0x006A1990, this, a2);
}

//0x004405D0
vhandle_type<actor> base_full_target_inode::quick_targeting()
{
    return this->field_34;
}

//0x00440620
bool base_full_target_inode::is_target_known()
{
    return this->field_38 <= 5;
}

}  // namespace ai
