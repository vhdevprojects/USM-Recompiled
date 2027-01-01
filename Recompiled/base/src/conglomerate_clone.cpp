#include "conglomerate_clone.h"

#include "common.h"

VALIDATE_SIZE(conglomerate_clone, 0xD0);

//@unchecked
//0x004F9440
conglomerate_clone::conglomerate_clone(string_hash const &a2, uint32_t a3) : actor(a2, a3)
{
    TRACE("conglomerate_clone::conglomerate_clone");

    this->m_vtbl = 0x00884438;
}
