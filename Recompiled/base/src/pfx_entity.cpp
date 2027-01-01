#include "pfx_entity.h"

#include "aeps.h"
#include "common.h"
#include "parse_generic_mash.h"
#include "variables.h"

VALIDATE_SIZE(pfx_entity, 0x6C);
VALIDATE_OFFSET(aeps::PfxStruct, field_10, 0x10);

//@unchecked
//0x004FABA0
pfx_entity::pfx_entity(const string_hash &a2, unsigned int a3) : entity(a2, a3)
{
    TRACE("pfx_entity::pfx_entity");

    this->m_vtbl = 0x00885338;
    this->field_68 = nullptr;

    if (!g_generating_vtables) {
        this->set_flag(static_cast<entity_flag_t>(0x100u), true);
        aeps::s_currentEntity = this;
    }
}

//@unchecked
//0x004F0E10
void pfx_entity::_un_mash(generic_mash_header *a2, void *a3, generic_mash_data_ptrs *a4)
{
    entity::un_mash(a2, a3, a4);
    auto *v5 = aeps::PfxStruct::Load((char **)a4, (char **)&a4->field_4, 0x10000u, this);
    this->field_68 = v5;
    if (v5 != nullptr) {
        auto *v6 = v5->field_10;
        if (v6 != nullptr) {
            assert(0);
            //(*(void (__thiscall **)(int))(*(_DWORD *)v6 + 12))(v6);
        }

        this->set_fade_distance(96.0f);
    }
}
