#include "conglomerate_interface.h"

#include "common.h"
#include "vtbl.h"

#include <cassert>

VALIDATE_SIZE(conglomerate_interface, 0xC);

conglomerate_interface::conglomerate_interface(conglomerate *a2) : generic_interface()
{
    this->my_conglomerate = a2;

    assert(this->my_conglomerate != nullptr);
    this->dynamic = true;
}

conglomerate_interface::~conglomerate_interface()
{
    this->my_conglomerate = nullptr;
}

//@done
//0x00501CD0
const char *conglomerate_interface::get_ifc_type_str() const
{
    return "conglomerate";
}

void conglomerate_interface::release_ifc()
{
    void(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x24));
    func(this);
}
