#include "item.h"

#include "base_ai_data.h"
#include "common.h"
#include "dynamic_rtree.h"
#include "func_wrapper.h"
#include "signaller.h"

VALIDATE_SIZE(item, 0x100u);

#if !STANDALONE_SYSTEM

item *&item::inactive_items = var<item *>(0x0095A730);

item *&item::active_items = var<item *>(0x0095A734);

#else

item *&item::inactive_items = []() -> auto & {
    static item *g_inactive_items{};
    return g_inactive_items;
}();

item *&item::active_items = []() -> auto & {
    static item *g_active_items{};
    return g_active_items;
}();

#endif

//@unchecked
//0x004FAA30
item::item(const string_hash &a2, uint32_t a3) : actor(a2, a3)
{
    TRACE("item::item");

    this->m_vtbl = 0x00884DC0;

    this->field_C8 = false;
    this->field_C9 = false;
    this->field_CA = false;
    this->field_CB = false;
    this->field_CC = false;
    this->field_F4 = 0.0f;
}

item::~item()
{
    this->field_D4.~mString();
}

//0x004CD9D0
void item::frame_advance_all_items(Float a3)
{
    CDECL_CALL(0x004CD9D0, a3);
}

//0x004CDA40
bool item::is_same_item(const item &a2)
{
    bool result;

    auto v2 = this->field_D0;
    if (v2 != a2.field_D0) {
        return false;
    }

    switch (v2) {
    case 1:
    case 2:
    case 9:
        return false;
    case 3:
    case 4:
        result = this->field_D4.operator==(a2.field_D4.c_str());
        break;
    default:
        result = true;
        break;
    }

    return result;
}

//0x004C3B30
void item::remove_from_list()
{
    auto *v1 = this->field_C4;
    if (v1 != nullptr) {
        v1->field_C0 = this->field_C0;
    } else if (inactive_items == this) {
        inactive_items = this->field_C0;
    } else if (active_items == this) {
        active_items = this->field_C0;
    }

    auto *v2 = this->field_C0;
    if (v2 != nullptr) {
        v2->field_C4 = this->field_C4;
    }

    this->field_C0 = nullptr;
    this->field_C4 = nullptr;
}

//0x004F7590
bool item::give_to_entity(actor *a2)
{
    return (bool)THISCALL(0x004F7590, this, a2);
}

//0x004FAB10
void item::release_mem()
{
    this->remove_from_list();
    this->field_D4.~mString();
    auto v2 = this->field_7C;
    if (v2 != nullptr) {
        v2->destruct_mashed_class();
    }

    collision_dynamic_rtree().remove_entity(this);
    actor::common_destruct();
    entity::release_mem();
}
