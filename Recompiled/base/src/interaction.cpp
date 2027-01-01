#include "interaction.h"

#include "common.h"
#include "from_mash_in_place_constructor.h"
#include "func_wrapper.h"

VALIDATE_SIZE(interaction, 0x48);

//@orig
//0x004D5A30
interaction::interaction(from_mash_in_place_constructor *a2)
{
    THISCALL(0x004D5A30, this, a2);
}

//@orig
//0x004D5D10
interaction::interaction(interaction_type_enum a2, string_hash a3)
{
    THISCALL(0x004D5D10, this, a2, a3);
}

//@done
//0x004BF3F0
int interaction::get_approach()
{
    return this->field_40;
}

//@unchecked
//0x004BF440
void interaction::set_enabled(bool a2)
{
    this->field_44 = a2;
    if (!a2) {
        this->field_38 = 0;
    }
}

//@unchecked
//0x004D3CA0
void interaction::_destruct_mashed_class()
{
    this->field_4.destruct_mashed_class();
    this->field_18.destruct_mashed_class();
    this->field_2C.destruct_mashed_class();
}

//@unchecked
//0x004DADB0
void interaction::unmash(mash_info_struct *a1, void *)
{
    a1->unmash_class_in_place(this->field_4, this);
    a1->unmash_class_in_place(this->field_18, this);
    a1->unmash_class_in_place(this->field_2C, this);
}

//@done
//0x004BF2B0
int interaction::get_virtual_type_enum()
{
    return 547;
}

int interaction::get_mash_sizeof() const
{
    return 0x48;
}
