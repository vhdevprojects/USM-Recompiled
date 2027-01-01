#include "generic_interface.h"

#include "common.h"
#include "vtbl.h"

VALIDATE_SIZE(generic_interface, 0x4);

generic_interface::generic_interface() {}

void generic_interface::finalize(bool a2)
{
    void(__fastcall * func)(void *, void *edx, bool) = CAST(func, get_vfunc(m_vtbl, 0x0));
    func(this, nullptr, a2);
}

#ifndef TARGET_XBOX
void generic_interface::un_mash(generic_mash_header *a1, void *a2, void *a3, generic_mash_data_ptrs *a4)
{
    void(__fastcall * func)(void *, int, generic_mash_header *, void *, void *, generic_mash_data_ptrs *) =
        CAST(func, get_vfunc(m_vtbl, 0x1C));
    func(this, 0, a1, a2, a3, a4);
}
#endif
