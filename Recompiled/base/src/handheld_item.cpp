#include "handheld_item.h"

#include "common.h"
#include "vtbl.h"

VALIDATE_SIZE(handheld_item, 0x114);

//@unchecked
//0x004FD2A0
handheld_item::handheld_item(const string_hash &a2, unsigned int a3) : item(a2, a3)
{
    TRACE("handheld_item::handheld_item");

    this->m_vtbl = 0x00886A18;
    this->field_104 = {0};
    this->field_110 = false;
}

actor *handheld_item::get_owner()
{
    actor *(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x2DC));
    return func(this);
}

actor *handheld_item::_get_owner()
{
    return this->field_108;
}
