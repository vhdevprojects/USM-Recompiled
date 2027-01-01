#include "signaller.h"

#include "common.h"
#include "func_wrapper.h"

VALIDATE_SIZE(signaller, 0x48);

//0x004F90D0
signaller::signaller(bool a2) : entity_base(a2) {}

//@unchecked
//0x004F90F0
signaller::signaller(const string_hash &a2, uint32_t a3, bool a4) : entity_base(a2, a3, a4)
{
    TRACE("signaller::signaller");

    this->m_vtbl = 0x00883E28;
}

//@unchecked
//0x004F9120
signaller::~signaller()
{
    TRACE("signaller::~signaller");

    if constexpr (1) {
        this->m_vtbl = 0x00883E28;
    } else {
        THISCALL(0x004F9120, this);
    }
}

bool signaller::sub_48AE20()
{
    bool result = THISCALL(0x0048AE20, this);
    return result;
}

//@done
//0x00443600
int signaller::_get_entity_size()
{
    return sizeof(signaller);
}

//0x004F9130
void signaller::release_mem()
{
    THISCALL(0x004F9130, this);
}
