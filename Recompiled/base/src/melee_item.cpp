#include "melee_item.h"

#include "common.h"
#include "osassert.h"
#include "variables.h"

VALIDATE_SIZE(melee_item, 0x14Cu);

//@unchecked
//0x00529C30
melee_item::melee_item(const string_hash &a2, unsigned int a3) : handheld_item(a2, a3)
{
    TRACE("melee_item::melee_item");

    this->m_vtbl = 0x008884F8;
    this->field_11C = {0};
    this->field_120 = {0};
    this->field_124 = 0;
    this->field_128 = 0;
    this->field_148 = false;
    this->field_149 = false;

    if (!g_generating_vtables) {
        missing_function_error("melee_item::melee_item");
    }
}
