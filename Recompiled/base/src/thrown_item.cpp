#include "thrown_item.h"

#include "common.h"
#include "osassert.h"
#include "variables.h"

VALIDATE_SIZE(thrown_item, 0x350u);

//@unchecked
//0x005297D0
thrown_item::thrown_item(const string_hash &a2, unsigned int a3) : handheld_item(a2, a3)
{
    TRACE("thrown_item::thrown_item");

    this->m_vtbl = 0x00889160;

    this->field_2C0 = 0;
    this->field_338 = false;

    if (!g_generating_vtables) {
        this->init_defaults();
    }
}

void thrown_item::init_defaults()
{
    missing_function_error("thrown_item::init_defaults");
}
