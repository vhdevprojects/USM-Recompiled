#include "tentacle_interface.h"

#include "common.h"
#include "conglom.h"
#include "entity.h"
#include "event.h"
#include "event_manager.h"
#include "event_recipient_entry.h"
#include "func_wrapper.h"
#include "parse_generic_mash.h"
#include "trace.h"
#include "variables.h"
#include "wds.h"

VALIDATE_SIZE(tentacle_interface, 0x38u);
VALIDATE_SIZE(tentacle_info, 0x4Cu);

//@unchecked
//0x004DB000
tentacle_interface::tentacle_interface(conglomerate *a2) : conglomerate_interface(a2)
{
    this->m_vtbl = 0x008839A4;
    this->field_C = false;

    if (!g_generating_vtables) {
        this->field_34 = 0;
    }
}

tentacle_interface::~tentacle_interface()
{
    TRACE("tentacle_interface::~tentacle_interface");

    if (!g_generating_vtables) {
        this->cancel_zip();
    }
}

//0x004E0460
void tentacle_interface::initialize_polytubes()
{
    TRACE("tentacle_interface::initialize_polytubes");

    THISCALL(0x004E0460, this);
}

//0x004D1CA0
void zip_event_callback(event *the_event, entity_base_vhandle a2, void *params)
{
    assert(the_event != nullptr && params != nullptr);

    if (a2.get_volatile_ptr() != nullptr) {
        static_cast<tentacle_interface *>(params)->tentacle_zip_event_fired();
    }
}

//0x004F2B40
void tentacle_interface::begin_zip(const vector3d &a2)
{
    this->field_10 = a2;
    auto v3 = this->field_34;
    this->field_28 = 0;
    if (v3 == 0) {
        auto v4 = this->my_conglomerate->my_handle;
        this->field_34 = event_manager::add_callback(event::ANIM_ACTION, v4, zip_event_callback, this, false);
    }
}

//0x004CF6F0
void tentacle_interface::tentacle_zip_event_fired()
{
    void(__fastcall * func)(void *) = CAST(func, 0x004CF6F0);
    func(this);
}

void tentacle_interface::cancel_zip()
{
    auto v2 = this->field_34;
    if (v2 != 0) {
        event_manager::remove_callback(v2, event::ANIM_ACTION, this->my_conglomerate->get_my_vhandle());
    }

    this->field_34 = 0;
    this->field_28 = 3;
}

//@orig
//0x004F8B70
void tentacle_interface::render(Float a2)
{
    if constexpr (0) {
    } else {
        void(__fastcall * func)(void *, void *edx, Float a2) = CAST(func, 0x004F8B70);
        func(this, nullptr, a2);
    }
}

void tentacle_interface::_un_mash(generic_mash_header *a2, void *a3, void *, generic_mash_data_ptrs *a5)
{
    this->my_conglomerate = static_cast<conglomerate *>(a3);
    this->dynamic = false;
    this->field_1C.custom_un_mash(a2, &this->field_1C, a5, nullptr);

    a5->rebase(4);

    auto size = this->field_1C.m_size;
    this->field_24 = bit_cast<entity **>(a5->field_0);
    a5->field_0 += 4 * size;

    for (int v8 = 0; v8 < this->field_1C.m_size; ++v8) {
        this->field_24[v8] = nullptr;
    }

    this->field_34 = 0;
    this->cancel_zip();
}

void tentacle_interface::_release_ifc()
{
    TRACE("tentacle_interface::release_ifc");

    for (int i = 0; i < this->field_1C.size(); ++i) {
        if (this->field_24[i] != nullptr) {
            g_world_ptr->ent_mgr.destroy_entity(this->field_24[i]);
            this->field_24[i] = nullptr;
        }
    }

    this->cancel_zip();
}

//@unchecked
//0x00504E60
tentacle_info::~tentacle_info()
{
    TRACE("tentacle_info::~tentacle_info");

    if (!this->field_44.field_7 && this->field_44.m_data != nullptr) {
        operator delete[](this->field_44.m_data);
    }

    this->field_44.m_data = nullptr;
    this->field_44.m_size = 0;

    if (!this->field_3C.field_7) {
        auto *v2 = this->field_3C.m_data;
        if (v2 != nullptr) {
            delete[] v2;
        }
    }

    this->field_3C.m_data = nullptr;
    this->field_3C.m_size = 0;
}

//@orig
//0x004CF6A0
void tentacle_info::un_mash(generic_mash_header *a2, void *a3, generic_mash_data_ptrs *a4)
{
    if constexpr (0) {
    } else {
        void(__fastcall * func)(void *, void *edx, generic_mash_header *a2, void *a3, generic_mash_data_ptrs *a4) =
            CAST(func, 0x004CF6A0);
        func(this, nullptr, a2, a3, a4);
    }
}

void tentacle_interface_patch()
{
    {
        FUNC_ADDRESS(address, tentacle_interface::_release_ifc);
        set_vfunc(0x008839C8, address);
    }
}
