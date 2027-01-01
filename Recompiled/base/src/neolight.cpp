#include "neolight.h"

#include "common.h"
#include "variables.h"

VALIDATE_SIZE(neolight, 0xBCu);

//@unchecked
//0x00577730
neolight::neolight(const string_hash &a2, unsigned int a3) : entity(a2, a3)
{
    TRACE("neolight::neolight");

    this->m_vtbl = 0x0088BBE0;

    if (!g_generating_vtables) {
        this->init_defaults();
    }
}

void neolight::init_defaults()
{
    this->field_78 = 0;
    this->field_7C = 0;
    this->field_80 = {1.0f, 1.0f, 1.0f, 1.0f};
    this->field_90 = 0.0f;
    this->field_94 = 10.0f;
    this->field_98 = 1.0f;
    this->field_9C = 0.0f;
    this->field_A0 = 0;
    this->field_A4 = {1.0f, 1.0f, 10.0f};
    this->field_B4 = 0;
    this->field_B0 = 3;
    this->field_B8 = this->field_94;
    this->set_flag(static_cast<entity_flag_t>(0x100), true);
}
