#include "entity_mash.h"

#include "actor.h"
#include "ai_cover_marker.h"
#include "anchor_marker.h"
#include "animation_interface.h"
#include "beam.h"
#include "collision_capsule.h"
#include "colmesh.h"
#include "conglom.h"
#include "conglomerate_clone.h"
#include "damage_interface.h"
#include "decal_data_interface.h"
#include "entity.h"
#include "entity_base.h"
#include "facial_expression_interface.h"
#include "func_wrapper.h"
#include "grenade.h"
#include "gun.h"
#include "handheld_item.h"
#include "item.h"
#include "lensflare.h"
#include "light_source.h"
#include "line_anchor.h"
#include "manip_obj.h"
#include "marker.h"
#include "melee_item.h"
#include "neolight.h"
#include "parse_generic_mash.h"
#include "parking_marker.h"
#include "pfx_entity.h"
#include "physical_interface.h"
#include "polytube.h"
#include "rectangle_marker.h"
#include "script_data_interface.h"
#include "signaller.h"
#include "skeleton_interface.h"
#include "sound_and_pfx_interface.h"
#include "switch_obj.h"
#include "tentacle_interface.h"
#include "time_interface.h"
#include "trace.h"
#include "thrown_item.h"
#include "utility.h"
#include "variables.h"
#include "variant_interface.h"
#include "visual_item.h"
#include "water_exit_marker.h"

#include <cassert>

#if !STANDALONE_SYSTEM

uint32_t (&ent_v_table_lookup)[28] = var<uint32_t[28]>(0x0095A5F0);
uint32_t (&ent_size_lookup)[28] = var<uint32_t[28]>(0x0095A2A0);

static auto &v_table_lookup_initted = var<bool>(0x0095A6F0);

std::array<int, 13> &ifc_v_table_lookup = var<std::array<int, 13>>(0x0095A66C);

#else

uint32_t (&ent_v_table_lookup)[28] = []() -> auto & {
    static uint32_t g_ent_v_table_lookup[28]{};
    return g_ent_v_table_lookup;
}();

uint32_t (&ent_size_lookup)[28] = []() -> auto & {
    static uint32_t g_ent_size_lookup[28]{};
    return g_ent_size_lookup;
}();

static auto &v_table_lookup_initted = []() -> auto & {
    static bool g_v_table_lookup_initted{false};
    return g_v_table_lookup_initted;
}();

std::array<int, 13> &ifc_v_table_lookup = []() -> auto & {
    static std::array<int, 13> g_ifc_v_table_lookup{};
    return g_ifc_v_table_lookup;
}();

#endif

void fix_entity_v_table(char *addr, eEntityMashTypeEnum type)
{
    assert(addr[0] == ((const char *)&MASH_V_TABLE_VAL)[0] || addr[0] == ((char *)&ent_v_table_lookup[type])[0]);

    assert(addr[1] == ((const char *)&MASH_V_TABLE_VAL)[1] || addr[1] == ((char *)&ent_v_table_lookup[type])[1]);

    assert(addr[2] == ((const char *)&MASH_V_TABLE_VAL)[2] || addr[2] == ((char *)&ent_v_table_lookup[type])[2]);

    assert(addr[3] == ((const char *)&MASH_V_TABLE_VAL)[3] || addr[3] == ((char *)&ent_v_table_lookup[type])[3]);

    std::memcpy(addr, &ent_v_table_lookup[type], 4);
}

void fix_ifc_v_table(char *addr, eEntityMashIFCTypeEnum ifc_type)
{
    assert(addr[0] == ((const char *)&MASH_V_TABLE_VAL)[0] || addr[0] == ((char *)&ifc_v_table_lookup[ifc_type])[0]);

    assert(addr[1] == ((const char *)&MASH_V_TABLE_VAL)[1] || addr[1] == ((char *)&ifc_v_table_lookup[ifc_type])[1]);

    assert(addr[2] == ((const char *)&MASH_V_TABLE_VAL)[2] || addr[2] == ((char *)&ifc_v_table_lookup[ifc_type])[2]);

    assert(addr[3] == ((const char *)&MASH_V_TABLE_VAL)[3] || addr[3] == ((char *)&ifc_v_table_lookup[ifc_type])[3]);

    std::memcpy(addr, &ifc_v_table_lookup[ifc_type], 4);
}

//@orig
//0x004FE6A0
void construct_v_table_lookup()
{
    TRACE("construct_v_table_lookup");

    if constexpr (1) {
        if (!v_table_lookup_initted) {
            g_generating_vtables = true;
            v_table_lookup_initted = true;

            std::memset(ent_v_table_lookup, 0, sizeof(ent_v_table_lookup));

            auto *v1 = new conglomerate{ANONYMOUS, 0};

            uint32_t ent_lookup_idx{0};

#define create_ent_type(type, ...)                       \
    do {                                                 \
        auto *v3 = new type{ANONYMOUS, __VA_ARGS__};     \
        ent_v_table_lookup[ent_lookup_idx] = v3->m_vtbl; \
        ent_size_lookup[ent_lookup_idx] = sizeof(type);  \
        v3->finalize(true);                              \
        ++ent_lookup_idx;                                \
    } while (0)

            create_ent_type(entity_base, 0, 0);
            create_ent_type(signaller, 0, 0);
            create_ent_type(entity, 0);
            create_ent_type(actor, 0);
            create_ent_type(beam, 0);
            create_ent_type(conglomerate, 0);
            create_ent_type(conglomerate_clone, 0);
            create_ent_type(grenade, 0);
            create_ent_type(item, 0);
            create_ent_type(handheld_item, 0);
            create_ent_type(gun, 0);
            create_ent_type(melee_item, 0);
            create_ent_type(thrown_item, 0);
            create_ent_type(lensflare, 0);
            create_ent_type(light_source, 0);
            create_ent_type(manip_obj, 0);
            create_ent_type(marker, 0);
            create_ent_type(parking_marker, 0);
            create_ent_type(water_exit_marker, 0);
            create_ent_type(rectangle_marker, 0);
            create_ent_type(anchor_marker, 0);
            create_ent_type(line_anchor, 0);
            create_ent_type(neolight, 0);
            create_ent_type(pfx_entity, 0);
            create_ent_type(polytube, 0);
            create_ent_type(switch_obj, 0);
            create_ent_type(visual_item, 0);
            create_ent_type(ai_cover_marker, 0);

#undef create_ent_type

            if (!v1->has_animation_ifc()) {
                v1->create_animation_ifc();
            }

            ifc_v_table_lookup[0] = v1->animation_ifc()->m_vtbl;

            if (!v1->has_damage_ifc()) {
                v1->create_damage_ifc();
            }

            ifc_v_table_lookup[1] = v1->damage_ifc()->m_vtbl;
            if (!v1->has_physical_ifc()) {
                v1->create_physical_ifc();
            }

            ifc_v_table_lookup[2] = v1->physical_ifc()->m_vtbl;

            if (!v1->has_script_data_ifc()) {
                v1->create_script_data_ifc();
            }

            ifc_v_table_lookup[3] = v1->script_data_ifc()->m_vtbl;

            if (!v1->has_sound_and_pfx_ifc()) {
                v1->create_sound_and_pfx_ifc();
            }

            ifc_v_table_lookup[4] = v1->my_sound_and_pfx_interface->m_vtbl;

            if (!v1->has_time_ifc()) {
                v1->create_time_ifc();
            }

            ifc_v_table_lookup[5] = v1->time_ifc()->m_vtbl;

            if (!v1->has_skeleton_ifc()) {
                v1->create_skeleton_ifc();
            }

            ifc_v_table_lookup[6] = v1->skeleton_ifc()->m_vtbl;

            if ((!v1->has_sound_and_pfx_ifc() || v1->my_sound_and_pfx_interface->field_28 == nullptr) &&
                v1->my_sound_and_pfx_interface == nullptr) {
                v1->create_sound_and_pfx_ifc();
            }

            ifc_v_table_lookup[7] = v1->my_sound_and_pfx_interface->m_vtbl;

            if (!v1->has_tentacle_ifc()) {
                v1->create_tentacle_ifc();
            }

            ifc_v_table_lookup[8] = v1->tentacle_ifc()->m_vtbl;

            if (!v1->has_decal_data_ifc()) {
                v1->create_decal_data_ifc();
            }

            ifc_v_table_lookup[9] = v1->decal_data_ifc()->m_vtbl;

            if (!v1->has_variant_ifc()) {
                v1->create_variant_ifc();
            }

            ifc_v_table_lookup[10] = v1->variant_ifc()->m_vtbl;

            if (!v1->has_facial_expression_ifc()) {
                v1->create_facial_expression_ifc();
            }

            ifc_v_table_lookup[11] = v1->facial_expression_ifc()->m_vtbl;

            if (!v1->has_sound_and_pfx_ifc()) {
                v1->create_sound_and_pfx_ifc();
            }

            ifc_v_table_lookup[12] = v1->sound_and_pfx_ifc()->m_vtbl;

            {
                auto *mem = mem_alloc(sizeof(collision_capsule));
                auto *v71 = new (mem) collision_capsule{};

                collision_capsule_v_table = v71->m_vtbl;
                v71->finalize(true);
            }

            {
                auto *mem = mem_alloc(sizeof(cg_mesh));
                auto *v73 = new (mem) cg_mesh{};

                collision_mesh_v_table = v73->m_vtbl;
                v73->finalize(true);
            }

            delete v1;

            g_generating_vtables = false;
        }
    } else {
        CDECL_CALL(0x004FE6A0);
    }
}

bool mash_was_allocated(void *a1)
{
    auto *address = static_cast<uint8_t *>(a1);

    auto *header = bit_cast<generic_mash_header *>(address - sizeof(generic_mash_header));
    if (static_cast<int>(header->safety_key) != header->generate_safety_key()) {
        return true;
    }

    if (header->is_flagged(0x40000000) && header->class_id == 0xFFFF) {
        return true;
    }

    return !header->is_flagged(0x40000000) && header->class_id != 0xFFFF;
}

//0x004C2060
void release_generic_mash(void *a1)
{
    auto *address = static_cast<uint8_t *>(a1);

    auto *header = bit_cast<generic_mash_header *>(address - sizeof(generic_mash_header));

    assert((static_cast<int>(header->safety_key) == header->generate_safety_key()) && "Safety keys do not match!");

    assert(!mash_was_allocated(address) && "Mash appears to be a dynamically allocated clone...");

    assert(header->is_flagged(_MASH_FLAG_IN_USE) && "Uh-oh header is not in use!");

    header->field_4 &= 0x7FFFFFFFu;
}

//0x004FF610
entity_base *parse_entity_mash(_std::vector<entity *> *ent_vec_ptr, _std::vector<item *> *item_vec_ptr, void *a3,
                               const string_hash *a7, void *a8, bool a9)
{
    TRACE("parse_entity_mash");

    if constexpr (1) {
        assert(ent_vec_ptr != nullptr && "MUST specify an entity vector to push entities into");
        assert(item_vec_ptr != nullptr && "MUST specify an item vector to push entities into");

        construct_v_table_lookup();

        auto *header = static_cast<generic_mash_header *>(a3);

        if (!a9) {
            header->field_4 |= _MASH_FLAG_IN_USE;
        }

        entity_base *ent_ptr = nullptr;

#if !STANDALONE_SYSTEM
        bool (*func)(entity_base **, void *, void *, uint32_t *, uint32_t *, unsigned int, unsigned int, void *) =
            CAST(func, 0x00509D70);
        auto v6 = func(&ent_ptr, a3, bit_cast<void *>(a7), ent_v_table_lookup, ent_size_lookup, 0x1Cu, 4u, a8);
#else
        auto v6 = parse_generic_object_mash(
            ent_ptr, a3, bit_cast<void *>(a7), ent_v_table_lookup, ent_size_lookup, 0x1Cu, 4u, a8);
#endif
        assert(ent_ptr != nullptr);

        if (v6) {
            ent_ptr->m_ext_flags |= 0x400u;
        } else {
            ent_ptr->m_ext_flags &= ~0x400u;
        }

        return ent_ptr;
    } else {
        return (entity_base *)CDECL_CALL(0x004FF610, ent_vec_ptr, item_vec_ptr, a3, a7, a8, a9);
    }
}

void entity_mash_patch()
{
    if constexpr (1) {
        REDIRECT(0x0055A8D9, parse_entity_mash);
        REDIRECT(0x005E0AE9, parse_entity_mash);
    }
}
