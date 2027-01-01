#pragma once

#include "controller_inode.h"

struct from_mash_in_place_constructor;

namespace ai {

struct player_controller_inode : controller_inode {
    int field_1C[52];

    player_controller_inode(from_mash_in_place_constructor *a2);

    float get_motion_force();

    //virtual
    [[nodiscard]] game_button _get_button(controller_inode::eControllerButton a3);
};

}  // namespace ai


extern void player_controller_inode_patch();
