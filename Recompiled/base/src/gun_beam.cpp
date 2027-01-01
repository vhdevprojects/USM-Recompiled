#include "gun_beam.h"

#include "common.h"
#include "osassert.h"
#include "variables.h"

VALIDATE_SIZE(gun_beam, 0x30u);

gun_beam::gun_beam()
{
    this->field_0 = 0;
    this->field_4 = {};
    this->field_10 = {0};

    this->field_2C = false;
    this->field_2D = false;

    if (!g_generating_vtables) {
        missing_function_error("gun_beam::gun_beam");
    }
}
