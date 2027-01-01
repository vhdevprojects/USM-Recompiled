#include "anchor_marker.h"

#include "common.h"

VALIDATE_SIZE(anchor_marker, 0x68u);

anchor_marker::anchor_marker(const string_hash &a2, unsigned int a3) : marker(a2, a3)
{
    TRACE("anchor_marker::anchor_marker");

    this->m_vtbl = 0x008863E8;
}
