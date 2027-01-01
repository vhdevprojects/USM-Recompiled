#include "lensflare.h"

#include "common.h"
#include "variables.h"

VALIDATE_SIZE(lensflare, 0x274u);

//@unchecked
//0x005773D0
lensflare::lensflare(const string_hash &a2, unsigned int a3) : entity(a2, a3)
{
    TRACE("lensflare::lensflare");

    this->m_vtbl = 0x0088B9D0;

    if (!g_generating_vtables) {
        this->init_defaults();
    }
}

void lensflare::init_defaults()
{
    this->field_68 = 0.0f;
    this->field_6C = 10000.0f;
    this->field_70 = 0;

    this->set_flag(static_cast<entity_flag_t>(256), true);
}
