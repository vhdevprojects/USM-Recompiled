#include "water_exit_marker.h"

#include "common.h"

VALIDATE_SIZE(water_exit_marker, 0x68u);

water_exit_marker::water_exit_marker(const string_hash &a2, unsigned int a3) : marker(a2, a3)
{
    TRACE("water_exit_marker::water_exit_marker");

    this->m_vtbl = 0x00885FC8;
}
