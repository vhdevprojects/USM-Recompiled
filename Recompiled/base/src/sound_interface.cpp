#include "sound_interface.h"

#include "func_wrapper.h"
#include "common.h"
#include "trace.h"
#include "utility.h"
#include "variables.h"

VALIDATE_SIZE(sound_interface, 0x28);

#if !STANDALONE_SYSTEM

_std::vector<sound_interface *> *&all_sound_interfaces = var<_std::vector<sound_interface *> *>(0x0095A6A4);

#else

_std::vector<sound_interface *> *&all_sound_interfaces = []() -> auto & {
    static _std::vector<sound_interface *> *g_all_sound_interfaces{};
    return g_all_sound_interfaces;
}();

#endif

//@unchecked
//0x004D9AA0
sound_interface::sound_interface(entity_base *a2) : entity_base_interface(a2)
{
    TRACE("sound_interface::sound_interface");

    this->m_vtbl = 0x0088387C;

    this->field_C = {0};
    this->field_20 = 0.5;
    this->field_24 = 0;
    if (!g_generating_vtables) {
        this->field_C = {0};
        this->field_10 = nullptr;
        this->field_20 = 0.5f;
        this->field_14 = ZEROVEC;
        this->field_24 = 0;
        this->add_to_snd_ifc_list();
    }
}

//@orig
//0x004D5640
sound_interface::~sound_interface()
{
    TRACE("sound_interface::~sound_interface");

    if constexpr (0) {
    } else {
        void(__fastcall * func)(void *) = CAST(func, 0x004D5640);
        func(this);
    }
}

//@orig
//0x004D9B30
void sound_interface::_un_mash(generic_mash_header *a2, void *a3, void *a4, generic_mash_data_ptrs *a5)
{
    if constexpr (0) {
    } else {
        void(__fastcall *
             func)(void *, void *edx, generic_mash_header *a2, void *a3, void *a4, generic_mash_data_ptrs *a5) =
            CAST(func, 0x004D9B30);
        func(this, nullptr, a2, a3, a4, a5);
    }
}

//@orig
//0x004D56C0
void sound_interface::_release_ifc()
{
    TRACE("sound_interface::release_ifc");

    if constexpr (0) {
    } else {
        void(__fastcall * func)(void *) = CAST(func, 0x004D56C0);
        func(this);
    }
}

//@unchecked
//0x004D99D0
void sound_interface::add_to_snd_ifc_list()
{
    if constexpr (1) {
        if (all_sound_interfaces == nullptr) {
            all_sound_interfaces = new _std::vector<sound_interface *>{};
        }

        all_sound_interfaces->push_back(this);

    } else {
        void(__fastcall * func)(void *) = CAST(func, 0x004D99D0);
    }
}

//@orig
//0x004D5560
void sound_interface::remove_from_snd_ifc_list()
{
    if constexpr (0) {
    } else {
        void(__fastcall * func)(void *) = CAST(func, 0x004D5560);
        func(this);
    }
}

//@orig
//0x004D1910
void sound_interface::frame_advance_all_sound_ifc(Float a3)
{
    TRACE("sound_interface::frame_advance_all_sound_ifc");

    CDECL_CALL(0x004D1910, a3);
}

void sound_interface_patch()
{
    REDIRECT(0x005584FA, sound_interface::frame_advance_all_sound_ifc);

    {
        FUNC_ADDRESS(address, &sound_interface::_release_ifc);
        REDIRECT(0x004D9603, address);
        set_vfunc(0x008838A0, address);
    }
}
