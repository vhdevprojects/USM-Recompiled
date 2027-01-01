#include "nugget.h"

#include "common.h"
#include "vtbl.h"

//@unchecked
//0x005BF560
nugget::nugget() : field_4(false)
{
    this->m_vtbl = 0x00873708;
}

bool nugget::is_from_mash() const
{
    bool(__fastcall * func)(const void *) = CAST(func, get_vfunc(m_vtbl, 0x8));
    return func(this);
}

bool nugget::_is_from_mash() const
{
    return this->field_4;
}
