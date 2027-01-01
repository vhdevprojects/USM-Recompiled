#include "entity_base_interface.h"

#include "common.h"

VALIDATE_SIZE(entity_base_interface, 0xC);

entity_base_interface::entity_base_interface(entity_base *a2)
{
    this->field_4 = a2;
    this->dynamic = true;
}

const char *entity_base_interface::get_ifc_type_str() const
{
    return "entity_base";
}
