#include "rectangle_marker.h"

#include "common.h"

VALIDATE_SIZE(rectangle_marker, 0x70u);

//@unchecked
//0x0050A680
rectangle_marker::rectangle_marker(const string_hash &a2, unsigned int a3) : marker(a2, a3)
{
    TRACE("rectangle_marker::rectangle_marker");

    this->m_vtbl = 0x008861D8;

    this->field_68 = 0;
    this->field_6C = 0;
}
