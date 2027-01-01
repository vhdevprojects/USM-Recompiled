#include "gun.h"

#include "common.h"
#include "osassert.h"
#include "simple_timer.h"
#include "variables.h"

VALIDATE_SIZE(gun, 0x374u);

//@unchecked
//0x004FD8B0
gun::gun(const string_hash &a2, unsigned int a3) : handheld_item(a2, a3), field_134(0.0f), field_138(0.0f)
{
    TRACE("gun::gun");

    this->m_vtbl = 0x00886D10;
    this->field_128 = false;
    this->field_129 = false;

    this->field_160 = 0;

    this->field_364 = false;
    this->field_365 = false;
    this->field_366 = false;

    if (!g_generating_vtables) {
        missing_function_error("gun::gun");
    }
}
