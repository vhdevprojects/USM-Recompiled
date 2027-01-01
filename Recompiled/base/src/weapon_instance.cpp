#include "weapon_instance.h"

#include "common.h"
#include "func_wrapper.h"
#include "wds.h"

namespace ai {

VALIDATE_SIZE(weapon_instance, 0x8);

weapon_instance::weapon_instance(from_mash_in_place_constructor *)
{
    this->field_0 = {0};
    this->initialize(mash::FROM_MASH, nullptr, nullptr);
}

//@orig
//0x006C8D80
void weapon_instance::initialize(mash::allocation_scope a2, const combo_system_weapon *a3, actor *a4)
{
    THISCALL(0x006C8D80, this, a2, a3, a4);
}

//@unchecked
//0x006C55E0
void weapon_instance::destruct_mashed_class()
{
    auto *item = this->field_0.get_volatile_ptr();
    if (item != nullptr) {
        auto *v3 = item->get_owner();
        if (v3 != nullptr) {
            auto v4 = this->field_0;
            v3->remove_item(v4.field_0, false);
        }

        g_world_ptr->ent_mgr.destroy_entity(item);
    }
}

}  // namespace ai
