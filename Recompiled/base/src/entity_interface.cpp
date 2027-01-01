#include "entity_interface.h"

#include "vtbl.h"

void entity_interface::un_mash(generic_mash_header *, void *a3, void *, generic_mash_data_ptrs *)
{
    this->field_4 = static_cast<entity *>(a3);
    this->field_8 = false;
}

const char *entity_interface::get_ifc_type_str() const
{
    return "entity";
}

void entity_interface::release_ifc()
{
    void(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x24));
    func(this);
}
