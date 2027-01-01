#include "entity_base_vtable.h"

#include "common.h"
#include "vtbl.h"

VALIDATE_SIZE(entity_base_vtable, 0x4);

entity_base_vtable::entity_base_vtable() {}

void entity_base_vtable::finalize(bool a1)
{
    void(__fastcall * func)(void *, void *edx, bool) = CAST(func, get_vfunc(m_vtbl, 0x0));
    func(this, nullptr, a1);
}
