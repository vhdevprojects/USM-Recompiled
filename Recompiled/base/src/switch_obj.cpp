#include "switch_obj.h"

#include "common.h"

VALIDATE_SIZE(switch_obj, 0xDCu);

//@unchecked
//0x004FB8E0
switch_obj::switch_obj(const string_hash &a2, unsigned int a3) : actor(a2, a3)
{
    TRACE("switch_obj::switch_obj");

    this->m_vtbl = 0x00885AD8;

    this->field_D4 = 0;
    this->field_D8 = false;
}
