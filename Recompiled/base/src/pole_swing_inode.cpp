#include "pole_swing_inode.h"

#include "common.h"
#include "func_wrapper.h"

namespace ai {

VALIDATE_SIZE(pole_swing_inode, 0x2C);

string_hash &pole_swing_inode::default_id = var<string_hash>(0x009584AC);

//0x004815A0
pole_swing_inode::pole_swing_inode() {}

bool pole_swing_inode::is_eligible(string_hash) const
{
    return false;
}

//@orig
//0x0045D190
bool pole_swing_inode::can_go_to(string_hash arg0)
{
    TRACE("pole_swing_inode::can_go_to");

    if constexpr (0) {
    } else {
        return (THISCALL(0x0045D190, this, arg0) & 0xFF) != 0;  // bool result: only al is valid
    }
}

}  // namespace ai


void pole_swing_inode_patch()
{
    {
        FUNC_ADDRESS(address, &ai::pole_swing_inode::can_go_to);
        REDIRECT(0x004892D2, address);
    }
}
