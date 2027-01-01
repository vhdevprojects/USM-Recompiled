#include "pfx_interface.h"

#include "common.h"
#include "func_wrapper.h"
#include "variables.h"

VALIDATE_SIZE(pfx_interface, 0x40);

//@unchecked
//0x004DE0B0
pfx_interface::pfx_interface(entity_base *a2) : sound_interface(a2)
{
    this->m_vtbl = 0x00883944;

    this->field_28 = nullptr;
    this->field_2C = nullptr;
    this->field_34 = nullptr;
    this->field_38 = 0;
    this->field_3C = 0;
    if (!g_generating_vtables) {
        this->field_2C = a2;
    }
}

//@unchecked
//0x004D95C0
pfx_interface::~pfx_interface()
{
    TRACE("pfx_interface::~pfx_interface");

    if (this->field_34 != nullptr) {
        operator delete(this->field_34);
    }

    this->field_34 = nullptr;
    this->field_38 = 0;
    this->field_3C = 0;
}

//0x004D9600
void pfx_interface::release_ifc()
{
    THISCALL(0x004D9600, this);
}
