#include "visual_item.h"

#include "common.h"
#include "variables.h"

VALIDATE_SIZE(visual_item, 0xC8u);

//@unchecked
//0x004FAB50
visual_item::visual_item(const string_hash &a2, unsigned int a3) : actor(a2, a3)
{
    TRACE("visual_item::visual_item");

    this->m_vtbl = 0x00885098;
    this->field_C0 = false;

    if (!g_generating_vtables) {
        this->field_C0 = false;
        this->field_C4 = 0;
    }
}
