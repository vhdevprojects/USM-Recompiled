#include "manip_obj.h"

#include "common.h"
#include "func_wrapper.h"

VALIDATE_SIZE(manip_obj, 0x15Cu);

//@unchecked
//0x004FB7E0
manip_obj::manip_obj(const string_hash &a2, unsigned int a3) : actor(a2, a3)
{
    TRACE("manip_obj::manip_obj");

    this->m_vtbl = 0x00885840;
    this->field_E0 = false;
    this->field_E1 = false;
    this->field_E2 = false;
    this->field_E3 = false;
    this->field_E4 = false;
    this->field_E5 = false;
    this->field_158 = {0};
}

//@orig
//0x004DB4D0
void manip_obj::frame_advance_all_manip_objs(Float a1)
{
    CDECL_CALL(0x004DB4D0, a1);
}
