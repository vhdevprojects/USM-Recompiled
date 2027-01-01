#include "conglom.h"

#include "advanced_entity_ptrs.h"
#include "app.h"
#include "als_res_data.h"
#include "animation_interface.h"
#include "base_ai_data.h"
#include "beam.h"
#include "camera.h"
#include "collision_geometry.h"
#include "common.h"
#include "custom_math.h"
#include "cut_scene_player.h"
#include "debug_render.h"
#include "decal_data_interface.h"
#include "entity_mash.h"
#include "entity_subclasses_mac.h"
#include "facial_expression_interface.h"
#include "femanager.h"
#include "func_wrapper.h"
#include "game.h"
#include "geometry_manager.h"
#include "light_manager.h"
#include "light_source.h"
#include "ngl.h"

#ifdef TARGET_XBOX
#include "mashable_interface.h"
#endif

#include "memory.h"
#include "ngl_dx_scene.h"
#include "ngl_mesh.h"
#include "ngl_scene.h"
#include "oldmath_po.h"
#include "os_developer_options.h"
#include "parse_generic_mash.h"
#include "potential_shadow.h"
#include "script_data_interface.h"
#include "region.h"
#include "render_text.h"
#include "skeleton_interface.h"
#include "tentacle_interface.h"
#include "trace.h"
#include "utility.h"
#include "variables.h"
#include "variant_interface.h"
#include "vector2di.h"
#include "vtbl.h"
#include "wds.h"

#include <cmath>

VALIDATE_SIZE(conglomerate, 0x130);

static constexpr auto MAX_BONES = 64u;
static constexpr auto MAX_MEMBERS = 16u;
static constexpr auto MAX_BONES_AND_MEMBERS = MAX_MEMBERS + MAX_BONES;

//@unchecked
//0x004F9570
conglomerate::conglomerate(const string_hash &a2, unsigned int a3) : actor(a2, a3)
{
    TRACE("conglomerate::conglomerate");

    this->m_vtbl = 0x008846D0;

    this->init_member_data();
}

//@unchecked
//0x004F96B0
conglomerate::~conglomerate()
{
    TRACE("conglomerate::~conglomerate");

    this->m_vtbl = 0x008846D0;

    auto *skeleton_ifc = this->m_skeleton_ifc;
    if (skeleton_ifc != nullptr) {
        if (skeleton_ifc->dynamic) {
            skeleton_ifc->finalize(true);
        } else {
            skeleton_ifc->release_ifc();
        }

        this->m_skeleton_ifc = nullptr;
    }

    auto *animation_ifc = this->m_animation_ifc;
    if (animation_ifc != nullptr) {
        if (animation_ifc->dynamic) {
            animation_ifc->finalize(true);
        } else {
            animation_ifc->release_ifc();
        }

        this->m_animation_ifc = nullptr;
    }

    auto *script_data_ifc = this->m_script_data_ifc;
    if (script_data_ifc != nullptr) {
        if (script_data_ifc->dynamic) {
            script_data_ifc->finalize(true);
        } else {
            script_data_ifc->release_ifc();
        }

        this->m_script_data_ifc = nullptr;
    }

    auto *tentacle_interface = this->m_tentacle_interface;
    if (tentacle_interface != nullptr) {
        if (tentacle_interface->dynamic) {
            delete tentacle_interface;
        } else {
            tentacle_interface->release_ifc();
        }

        this->m_tentacle_interface = nullptr;
    }

    auto *v6 = this->my_decal_data_interface;
    if (v6 != nullptr) {
        if (v6->dynamic) {
            v6->finalize(true);
        } else {
            v6->release_ifc();
        }

        this->my_decal_data_interface = nullptr;
    }

    auto *v7 = this->m_variant_interface;
    if (v7 != nullptr) {
        if (v7->dynamic) {
            v7->finalize(true);
        } else {
            v7->release_ifc();
        }

        this->m_variant_interface = nullptr;
    }

    auto *v8 = this->lightmgr;
    if (v8 != nullptr) {
        if (v8->field_0-- == 1) {
            auto *v10 = this->lightmgr;
            if (v10 != nullptr) {
                this->lightmgr->remove_from_list();
                mem_dealloc(this->lightmgr, sizeof(light_manager));
            }
        }
    }
}

//@unchecked
//0x004C1900
void conglomerate::init_member_data()
{
    this->m_skeleton_ifc = nullptr;
    this->m_animation_ifc = nullptr;
    this->m_script_data_ifc = nullptr;
    this->m_tentacle_interface = nullptr;
    this->my_decal_data_interface = nullptr;
    this->m_variant_interface = nullptr;
    this->collision_members = nullptr;
    this->light_members = nullptr;
    this->field_104 = nullptr;
    this->field_108 = -1.0;
    this->field_10C = -1.0;
    this->set_flag_recursive(static_cast<entity_flag_t>(4u), true);
    this->field_110 = 3;
}

//@orig
//0x004E55E0
void conglomerate::create_parentage_tree()
{
    TRACE("conglomerate::create_parentage_tree");

    if constexpr (1) {
        for (int i = 0; i < this->members.size(); ++i) {
            assert(this->members[i]->get_bone_idx() < 0);

            uint8_t v4 = this->member_parents.at(i);
            if (v4 == 0xFF) {
                this->members.at(i)->set_parent(this);
            } else {
                auto *v5 = (v4 >= this->members.size() ? this->skin_bones.at(v4 - this->members.size())
                                                       : this->members.at(v4));

                this->members.at(i)->set_parent(v5);
            }
        }

        for (int i = 0; i < this->skin_bones.size(); ++i) {
            assert(this->skin_bones[i]->get_bone_idx() >= 0);
            assert(this->skin_bones[i]->is_ext_flagged(EFLAG_EXT_DOES_NOT_MANAGE_ABS_PO));

            uint8_t v7 = this->skin_bone_parents.at(i);
            if (v7 == 0xFF) {
                this->skin_bones.at(i)->set_parent(this);
            } else {
                auto v9 = (v7 >= this->members.size() ? this->skin_bones.at(v7 - this->members.size())
                                                      : this->members.at(v7));

                this->skin_bones.at(i)->set_parent(v9);
            }
        }
    } else {
        THISCALL(0x004E55E0, this);
    }
}

//0x004D2610
void conglomerate::create_variant_ifc()
{
    TRACE("conglomerate::create_variant_ifc");

    assert(this->m_variant_interface == nullptr);

    auto *mem = mem_alloc(sizeof(variant_interface));
    this->m_variant_interface = new (mem) variant_interface{this};
}

void conglomerate::destroy_variant_ifc()
{
    auto *variant_ifc = this->m_variant_interface;
    if (variant_ifc->dynamic) {
        if (variant_ifc != nullptr) {
            void(__fastcall * finalize)(void *, void *edx, bool) = CAST(finalize, get_vfunc(variant_ifc->m_vtbl, 0x0));
            finalize(m_variant_interface, nullptr, true);
        }
    } else {
        variant_ifc->release_ifc();
    }

    this->m_variant_interface = nullptr;
}

void conglomerate::destroy_script_data_ifc()
{
    auto *v9 = this->m_script_data_ifc;
    if (v9->dynamic) {
        if (v9 != nullptr) {
            void(__fastcall * finalize)(void *, void *edx, bool) = CAST(finalize, get_vfunc(v9->m_vtbl, 0x0));
            finalize(v9, nullptr, true);
        }
    } else {
        v9->release_ifc();
    }

    this->m_script_data_ifc = nullptr;
}

void conglomerate::destroy_animation_ifc()
{
    auto *v8 = this->m_animation_ifc;
    if (v8->dynamic) {
        if (v8 != nullptr) {
            void(__fastcall * finalize)(void *, void *edx, bool) = CAST(finalize, get_vfunc(v8->m_vtbl, 0x0));
            finalize(v8, nullptr, true);
        }
    } else {
        v8->release_ifc();
    }

    this->m_animation_ifc = nullptr;
}

void conglomerate::destroy_skeleton_ifc()
{
    auto *skeleton_ifc = this->m_skeleton_ifc;
    if (skeleton_ifc->dynamic) {
        if (skeleton_ifc != nullptr) {
            void(__fastcall * finalize)(void *, void *, bool) = CAST(finalize, get_vfunc(skeleton_ifc->m_vtbl, 0x0));
            finalize(skeleton_ifc, nullptr, true);
        }
    } else {
        skeleton_ifc->release_ifc();
    }

    this->m_skeleton_ifc = nullptr;
}

//@done
//0x004D2790
void conglomerate::add_member_lights_to_region(region *)
{
    ;
}

//@orig
//0x004D27A0
void conglomerate::remove_member_lights_from_region(region *a2)
{
    if constexpr (0) {
        for (auto &v1 : (*this->light_members)) {
            a2->remove(v1);
        }
    } else {
        THISCALL(0x004D27A0, this, a2);
    }
}

//@orig
void conglomerate::sub_4D0E00()
{
    if constexpr (1) {
        this->set_ext_flag(EFLAG_EXT_ABS_PO_DIRTY_FLAG, true);
        auto *child = this->get_first_child();
        for (; child != nullptr; child = child->get_next_sibling()) {
            child->dirty_family(true);
        }

        auto it = this->members.begin();
        auto end = this->members.end();

        if (it == end) {
            it = this->skin_bones.begin();
            end = this->skin_bones.end();
        }

        while (it != end) {
            auto *ent = *it;
            if (ent->rel_po_idx - 1 < this->all_model_po.size()) {
                this->set_ext_flag(static_cast<entity_ext_flag_t>(0x100u), false);

                [](entity_base *self, bool a2) {
                    if (a2) {
                        assert(self->is_conglom_member());

                        self->set_ext_flag(static_cast<entity_ext_flag_t>(0x8000000u), true);
                    } else {
                        self->set_ext_flag(static_cast<entity_ext_flag_t>(0x8000000u), false);
                    }
                }(ent, true);
            }

            ++it;

            auto v11 = this->members.end();
            if (it == v11) {
                it = this->skin_bones.begin();
                end = this->skin_bones.end();
            }
        }
    } else {
        THISCALL(0x004D0E00, this);
    }
}

//0x004C1EA0
als::animation_logic_system *conglomerate::get_my_als()
{
    auto *v1 = this->field_114;
    if (v1 != nullptr) {
        return v1->field_8;
    }

    return nullptr;
}

constexpr auto _ENTM_TYPE_MAX = 28u;

//0x004FC830
void conglomerate::_un_mash(generic_mash_header *a2, void *a3, generic_mash_data_ptrs *a4)
{
    TRACE("conglomerate::un_mash", this->field_10.to_string());

    if constexpr (1) {
        this->field_110 = *a4->get_from_shared<int>();
        if (this != (conglomerate *)-248) {
            this->lightmgr = nullptr;
        }


#ifndef TARGET_XBOX
        if ((a2->field_E & 0x40) != 0) {
            a4->rebase(4);

            this->m_skeleton_ifc = a4->get<skeleton_interface>();
            fix_ifc_v_table((char *)this->m_skeleton_ifc, (eEntityMashIFCTypeEnum)6);

            this->m_skeleton_ifc->un_mash(a2, this, this->m_skeleton_ifc, a4);
        } else {
            this->m_skeleton_ifc = nullptr;
        }
#endif

        this->member_abs_po.custom_un_mash(a2, &this->member_abs_po, a4, nullptr);
        this->all_rel_po.custom_un_mash(a2, &this->all_rel_po, a4, nullptr);
        this->all_model_po.custom_un_mash(a2, &this->all_model_po, a4, nullptr);

        {
            auto *header = a2;
            assert(((int)header) % 4 == 0);
        }

#ifdef TARGET_XBOX
        mashable_interface<skeleton_interface> tmp_skeleton_ifc;
        tmp_skeleton_ifc.custom_un_mash(a2, &tmp_skeleton_ifc, a4);

        if (tmp_skeleton_ifc.exists()) {
            auto *skel_ifc = tmp_skeleton_ifc.get_interface();
            skel_ifc->field_4 = this;
        }

        skeleton_ifc = tmp_skeleton_ifc.get_interface();
#endif

#ifndef TARGET_XBOX
        if ((a2->field_E & 4) != 0) {
            a4->rebase(4);

            this->m_animation_ifc = a4->get<animation_interface>();

            fix_ifc_v_table((char *)this->m_animation_ifc, (eEntityMashIFCTypeEnum)0);

            this->m_animation_ifc->un_mash(a2, this, this->m_animation_ifc, a4);
        } else {
            this->m_animation_ifc = nullptr;
        }

        if ((a2->field_E & 0x20) != 0) {
            a4->rebase(4);

            this->m_script_data_ifc = a4->get<script_data_interface>();

            fix_ifc_v_table((char *)this->m_script_data_ifc, (eEntityMashIFCTypeEnum)3);

            this->m_script_data_ifc->un_mash(a2, this, this->m_script_data_ifc, a4);
        } else {
            this->m_script_data_ifc = nullptr;
        }

        if ((a2->field_E & 0x2000) != 0) {
            a4->rebase(4);

            this->m_tentacle_interface = a4->get<tentacle_interface>();

            fix_ifc_v_table((char *)this->m_tentacle_interface, static_cast<eEntityMashIFCTypeEnum>(8));
            this->m_tentacle_interface->un_mash(a2, this, this->m_tentacle_interface, a4);
        } else {
            this->m_tentacle_interface = nullptr;
        }

        if ((a2->field_E & 0x1000) != 0) {
            a4->rebase(4);

            this->my_decal_data_interface = a4->get<decal_data_interface>();

            fix_ifc_v_table((char *)this->my_decal_data_interface, (eEntityMashIFCTypeEnum)9);
            this->my_decal_data_interface->un_mash(a2, this, this->my_decal_data_interface, a4);

            assert(!my_decal_data_interface->is_dynamic());
        } else {
            this->my_decal_data_interface = nullptr;
        }

        assert(((int)a2) % 4 == 0);

        if ((a2->field_E & 0x4000) != 0) {
            a4->rebase(4);

            this->m_variant_interface = a4->get<variant_interface>();

            fix_ifc_v_table((char *)this->m_variant_interface, static_cast<eEntityMashIFCTypeEnum>(10));

            this->m_variant_interface->un_mash(a2, this, this->m_variant_interface, a4);
        } else {
            this->m_variant_interface = nullptr;
        }
#endif

        assert(((int)a2) % 4 == 0);

        this->member_parents.custom_un_mash(a2, &this->member_parents, a4, nullptr);
        this->skin_bone_parents.custom_un_mash(a2, &this->skin_bone_parents, a4, nullptr);
        this->members.custom_un_mash(a2, &this->members, a4, nullptr);

        assert(members.size() == member_abs_po.size());

        auto *v87 = this->member_abs_po.m_data;
        this->field_110 &= 0xFFFFFFF3;
        this->collision_members = nullptr;
        this->light_members = nullptr;
        this->set_flag_recursive(static_cast<entity_flag_t>(4), true);

        this->set_flag_recursive(static_cast<entity_flag_t>(2), false);
        this->set_flag_recursive(static_cast<entity_flag_t>(1), false);

        this->my_conglom_root = this;

        for (auto &member : this->members) {
            uint16_t __ENT_TYPE = *a4->get_from_shared<uint16_t>();

            assert(__ENT_TYPE <= _ENTM_TYPE_MAX);

            actor *tmp_ptr = nullptr;

            if (__ENT_TYPE != _ENTM_TYPE_MAX) {
                a4->rebase_shared(4);

                auto *header = a4->get_from_shared<generic_mash_header>();
                assert(((int)header) % 4 == 0);

                assert(__ENT_TYPE == header->get_class_id());

                a4->rebase(sizeof(generic_mash_header));

                entity_base *__ENT_ptr = CAST(__ENT_ptr, a4->get<char>(ent_size_lookup[header->get_class_id()]));

                {
                    eEntityMashTypeEnum v11 = (eEntityMashTypeEnum)header->get_class_id();
                    fix_entity_v_table((char *)__ENT_ptr, v11);
                }

                assert(__ENT_ptr->rel_po_idx != 0xFF);
                assert(__ENT_ptr->rel_po_idx < all_rel_po.size());

                __ENT_ptr->my_rel_po = &this->all_rel_po.m_data[__ENT_ptr->rel_po_idx];
                __ENT_ptr->my_conglom_root = this;
                __ENT_ptr->un_mash_start(header, __ENT_ptr, a4, nullptr);

                __ENT_ptr->m_ext_flags |= 0x10u;
                __ENT_ptr->field_3E = 0;

                tmp_ptr = CAST(tmp_ptr, __ENT_ptr);
            }

            assert(tmp_ptr->is_conglom_member());

            assert(!tmp_ptr->manage_abs_po());

            tmp_ptr->my_abs_po = v87++;
            if (tmp_ptr->is_an_actor()) {
                if (tmp_ptr->get_colgeom() != nullptr) {
                    this->field_110 |= 4u;
                    this->set_flag_recursive(static_cast<entity_flag_t>(2), true);
                    if (tmp_ptr->possibly_collide()) {
                        if (this->collision_members == nullptr) {
                            auto *v31 = mem_alloc(sizeof(*this->collision_members));
                            this->collision_members = new (v31) _std::list<actor *>{};
                        }

                        this->collision_members->push_back(tmp_ptr);
                    }
                }

                if (tmp_ptr->get_ai_core()) {
                    this->field_110 |= 8u;
                    this->set_flag_recursive(static_cast<entity_flag_t>(1), true);
                }

                if (this->is_material_switching()) {
                    for (auto i = 0; i < 4; ++i) {
                        auto v20 = this->field_90.field_C[i];
                        tmp_ptr->field_90.field_C[i] = v20;
                    }
                }
            }

            if (tmp_ptr->is_a_light_source()) {
                if (this->light_members == nullptr) {
                    auto *v39 = mem_alloc(sizeof(*this->light_members));
                    this->light_members = new (v39) _std::list<light_source *>{};
                }

                this->light_members->push_back(bit_cast<light_source *>(tmp_ptr));
            }

            member = tmp_ptr;
        }

        this->skin_bones.custom_un_mash(a2, &this->skin_bones, a4, nullptr);

#ifdef TARGET_XBOX
        assert(skin_bones.empty() || tmp_skeleton_ifc.exists());
#endif

        for (auto &bone : this->skin_bones) {
            uint16_t __ENT_TYPE = *a4->get_from_shared<uint16_t>();

            assert(__ENT_TYPE <= _ENTM_TYPE_MAX);

            actor *tmp_ptr = nullptr;
            if (__ENT_TYPE != _ENTM_TYPE_MAX) {
                a4->rebase_shared(4);

                auto *header = a4->get_from_shared<generic_mash_header>();
                assert(((int)header) % 4 == 0);

                assert(__ENT_TYPE == header->get_class_id());

                a4->rebase(sizeof(generic_mash_header));

                entity_base *__ENT_ptr = CAST(__ENT_ptr, a4->get<char>(ent_size_lookup[header->get_class_id()]));

                {
                    auto v26 = static_cast<eEntityMashTypeEnum>(header->get_class_id());
                    fix_entity_v_table((char *)__ENT_ptr, v26);
                }

                assert(__ENT_ptr->rel_po_idx != 0xFF);
                assert(__ENT_ptr->rel_po_idx < all_rel_po.size());

                __ENT_ptr->my_rel_po = &this->all_rel_po.m_data[__ENT_ptr->rel_po_idx];
                __ENT_ptr->my_conglom_root = this;

                __ENT_ptr->un_mash_start(header, __ENT_ptr, a4, nullptr);

                __ENT_ptr->m_ext_flags |= 0x10u;
                __ENT_ptr->field_3E = 0;

                tmp_ptr = (actor *)__ENT_ptr;
            }

            {
                auto *tmp_handle = tmp_ptr;
                assert(tmp_handle->is_conglom_member());
            }

            this->m_skeleton_ifc->connect_bone_abs_po(tmp_ptr->get_bone_idx(), tmp_ptr);

            bone = tmp_ptr;
        }

        int v59 = *a4->get<int>();
        if (v59 != 0) {
            int v61 = *a4->get<int>();

            a4->rebase(16);

            a4->rebase(4);

            global_transfer_variable_the_conglom() = this;

            auto *v65 = a4->get<uint8_t>(v61);

#ifdef TARGET_XBOX
            mash_info_struct v92{mash::UNMASH_MODE, v65, v61, true};
#else
            mash_info_struct v92{v65, v61};
#endif

            this->field_114 = (als_res_data *)v92.read_from_buffer(
#ifdef TARGET_XBOX
                mash::NORMAL_BUFFER,
#endif
                sizeof(als_res_data),
                8);
            this->field_114->unmash(&v92, nullptr);
            mash_info_struct::construct_class(this->field_114);
        }

        actor::_un_mash(a2, a3, a4);

        if (this->has_skeleton_ifc()) {
            this->ifl_lock(0);
        }

        auto v70 = [](actor *self) -> int {
            if (self->field_90.get_mesh() != nullptr) {
                return self->field_90.get_mesh()->NBones;
            } else {
                return 0;
            }
        }(this);

        if (v70 != 0) {
            auto *v72 = mem_alloc(sizeof(light_manager));
            auto *v74 = new (v72) light_manager{0};

            auto *v75 = this->lightmgr;
            if (v75 != v74) {
                if (v75 != nullptr) {
                    auto v17 = (v75->field_0-- == 1);
                    if (v17) {
                        auto *v76 = this->lightmgr;
                        if (v76 != nullptr) {
                            this->lightmgr->remove_from_list();
                            mem_dealloc(v76, sizeof(*v76));
                        }
                    }
                }

                this->lightmgr = v74;

                if (v74 != nullptr) {
                    ++v74->field_0;
                }
            }

            this->lightmgr->field_C = this->my_handle.field_0;
            this->set_flag_recursive(static_cast<entity_flag_t>(0x2000u), true);
        }

        this->field_110 |= 3u;

        this->set_flag_recursive(static_cast<entity_flag_t>(2), this->possibly_collide());

        this->field_108 = -1.0;
        this->field_10C = -1.0;
        if (this->field_7C != nullptr) {
            this->field_7C->post_entity_mash();
        }

        if (this->has_tentacle_ifc()) {
            auto *v81 = this->tentacle_ifc();
            v81->initialize_polytubes();
        }

        if (this->has_variant_ifc()) {
            auto *v82 = this->variant_ifc();
            v82->field_28 = v82->my_conglomerate->get_mesh()->File;
            auto *v83 = v82->get_random_variant();
            v82->apply_variant(v83);
        }
    } else {
        THISCALL(0x004FC830, this, a2, a3, a4);
    }
}

//@orig
//0x004F9F10
void conglomerate::release_mem()
{
    if constexpr (0) {
        this->clear_adopted_children();
        this->remove_from_regions();

        auto *v3 = this->field_7C;
        if (v3 != nullptr) {
            v3->destruct_mashed_class();
        }

        this->field_7C = nullptr;

        if (this->has_damage_ifc()) {
            this->destroy_damage_ifc();
        }

        if (this->has_physical_ifc()) {
            this->destroy_physical_ifc();
        }

        if (this->has_sound_and_pfx_ifc()) {
            this->destroy_sound_and_pfx_ifc();
        }

        if (this->has_animation_ifc()) {
            this->destroy_animation_ifc();
        }

        if (this->has_script_data_ifc()) {
            this->destroy_script_data_ifc();
        }

        if (this->has_tentacle_ifc()) {
            this->destroy_tentacle_ifc();
        }

        if (this->has_decal_data_ifc()) {
            this->destroy_decal_data_ifc();
        }

        if (this->has_variant_ifc()) {
            this->destroy_variant_ifc();
        }

        for (auto &ent : this->members) {
            assert(ent->is_mashed_member());
            ent->release_mem();
        }

        for (auto &ent : this->skin_bones) {
            assert(ent->is_mashed_member());
            ent->release_mem();
        }

        auto *v19 = this->lightmgr;
        if (v19 != nullptr) {
            auto v20 = (v19->field_0-- == 1);
            if (v20) {
                auto *v21 = this->lightmgr;
                if (v21 != nullptr) {
                    v21->remove_from_list();
                    mem_dealloc(v21, sizeof(*v21));
                }
            }
        }

        if (this->has_skeleton_ifc()) {
            this->destroy_skeleton_ifc();
        }

        auto *v23 = this->collision_members;
        if (v23 != nullptr) {
            v23->clear();
            mem_dealloc(v23, sizeof(*v23));
        }

        this->collision_members = nullptr;

        auto *v27 = this->light_members;
        if (v27 != nullptr) {
            auto finalize = [](auto *self) -> void {
                self->clear();
            };

            finalize(v27);
            mem_dealloc(v27, sizeof(*v27));
        }

        this->light_members = nullptr;

        auto *v31 = this->field_104;
        if (v31 != nullptr) {
            v31->clear();
            mem_dealloc(v31, sizeof(*v31));
        }

        this->field_104 = nullptr;

        auto *v35 = this->field_114;
        if (v35 != nullptr) {
            v35->destruct_mashed_class();
            this->field_114 = 0;
        }

        actor::release_mem();
    } else {
        THISCALL(0x004F9F10, this);
    }
}

//@orig
//0x004D27E0
void conglomerate::apply_render_params(nglParamSet<nglShaderParamSet_Pool> &a2)
{
    if constexpr (0) {
    } else {
        void(__fastcall * func)(void *, void *edx, nglParamSet<nglShaderParamSet_Pool> *) = CAST(func, 0x004D27E0);
        func(this, nullptr, &a2);
    }
}

//@orig
//0x004E4CB0
void conglomerate::apply_variant_ifc(nglMeshParams &a2, nglParamSet<nglShaderParamSet_Pool> &shaderParams)
{
    if constexpr (0) {
    } else {
        void(__fastcall * func)(void *, void *edx, nglMeshParams *, nglParamSet<nglShaderParamSet_Pool> *) =
            CAST(func, 0x004E4CB0);
        func(this, nullptr, &a2, &shaderParams);
    }
}

void conglomerate::destroy_decal_data_ifc()
{
    auto *decal_data_ifc = this->my_decal_data_interface;
    if (decal_data_ifc->dynamic) {
        if (decal_data_ifc != nullptr) {
            void(__fastcall * finalize)(void *, void *, bool) = CAST(finalize, get_vfunc(decal_data_ifc->m_vtbl, 0x0));
            finalize(decal_data_ifc, nullptr, true);
        }
    } else {
        decal_data_ifc->release_ifc();
    }

    this->my_decal_data_interface = nullptr;
}

void conglomerate::destroy_tentacle_ifc()
{
    auto *tentacle_ifc = this->m_tentacle_interface;
    if (tentacle_ifc->dynamic) {
        if (tentacle_ifc != nullptr) {
            void(__fastcall * finalize)(void *, void *, bool) = CAST(finalize, get_vfunc(tentacle_ifc->m_vtbl, 0x0));
            finalize(tentacle_ifc, nullptr, true);
        }
    } else {
        tentacle_ifc->release_ifc();
    }

    this->m_tentacle_interface = nullptr;
}

fixed_vector<vhandle_type<light_source>, 10> *sub_544300(conglomerate *a1, const vector3d &a2)
{
    if constexpr (0) {
        struct local_t {
            local_t *field_0;
            conglomerate *field_4;
            int field_8;
            fixed_vector<vhandle_type<light_source>, 10> field_C;

            local_t(local_t *a2) : field_0(a2), field_4(nullptr), field_8(0) {}
        };

        int &dword_960AEC = var<int>(0x00960AEC);
        local_t *&dword_960AE8 = var<local_t *>(0x00960AE8);
        local_t *&dword_95C874 = var<local_t *>(0x0095C874);

        auto *v2 = dword_95C874;
        if (dword_95C874 != nullptr) {
            while (v2->field_4 != a1) {
                v2 = v2->field_0;
                if (!v2) {
                    goto LABEL_4;
                }
            }
        } else {
        LABEL_4:
            auto *lights = g_world_ptr->field_A0.find_lights(a2);
            auto *v4 = dword_960AE8;
            auto *v5 = lights;
            if (dword_960AE8 == nullptr) {
                if (dword_960AEC < 1) {
                    auto *v6 = (local_t *)tlMemAlloc(0x540, 4, 4u);
                    ++dword_960AEC;
                    local_t *v4 = v6 + 24;
                    local_t *v7 = nullptr;

                    do {
                        --v4;
                        v4->field_0 = v7;
                        v7 = v4;
                    } while (v4 != v6);
                } else {
                    v4 = nullptr;
                }
            }

            dword_960AE8 = v4->field_0;

            dword_95C874 = new (v4) local_t{dword_95C874};
            v4->field_8 = g_world_ptr->field_158.field_C;
            dword_95C874->field_4 = a1;

            for (uint32_t i = 0; i < v5->size(); ++i) {
                auto &light = v5->at(i);
                auto &v10 = dword_95C874->field_C.m_size;
                dword_95C874->field_C.at(dword_95C874->field_C.size()).field_0 = light->my_handle.field_0;
                ++v10;
            }

            v2 = dword_95C874;
        }

        return &v2->field_C;
    } else {
        fixed_vector<vhandle_type<light_source>, 10> *(*func)(conglomerate *a1, const vector3d *a2) =
            CAST(func, 0x00544300);
        return func(a1, &a2);
    }
}

//@orig
//0x004F9930
void conglomerate::_render(Float a2)
{
    TRACE("conglomerate::render");

    if (debug_render_get_ival(SKELETONS) <= 0) {
        if constexpr (0) {
            if (this->is_visible()) {
                auto *v4 = this->get_mesh();
                if (v4 != nullptr && this->skin_bones.size() > 0) {
                    nglMeshParams meshParams{};
                    nglParamSet<nglShaderParamSet_Pool> shaderParams{
                        static_cast<nglParamSet<nglShaderParamSet_Pool>::nglParamSetType>(1)};

                    auto &v6 = this->get_abs_po();
                    meshParams.Flags |= 0x40u;
                    if (not_equal<float>(a2, 1.0f) ||
                        (this->adv_ptrs != nullptr && this->adv_ptrs->field_8 != nullptr)) {
                        auto v42 = this->get_render_color();
                        auto *mem = nglListAlloc(sizeof(vector4d), 16);
                        auto *v9 = new (mem) vector4d{float(v42[2]), float(v42[1]), float(v42[0]), float(v42[3])};

                        float a2a = 0.0039215689f;
                        v9->sub_5034F0(a2a);
                        v9->w *= a2;
                        shaderParams.SetParam(nglTintParam{v9});
                    }

                    assert(this->get_render_scale() == vector3d(1, 1, 1));
                    assert(this->skeleton_ifc() != nullptr);

                    this->update_abs_po(false);
                    meshParams.Flags |= 4u;

                    auto *v11 = this->skeleton_ifc();
                    meshParams.NBones = v11->po_count;
                    meshParams.Bones = CAST(meshParams.Bones, v11->abs_po);
                    if (this->has_tentacle_ifc()) {
                        auto *v15 = this->tentacle_ifc();
                        v15->render(a2);
                    }

                    auto *v16 = g_cut_scene_player();
                    if (v16->is_playing()) {
                        meshParams.Flags |= 0x80u;
                        meshParams.field_C = 0;
                    }

                    if (this->has_variant_ifc()) {
                        this->apply_variant_ifc(meshParams, shaderParams);
                    } else if ((this->field_90.field_6 & 0x3FFF) != 0x3FFF) {
                        nglTextureFrameParam v44{this->field_90.field_6 & 0x3FFF};
                        shaderParams.SetParam(v44);
                    }

                    if (((this->field_110 & 0x80) != 0) || nglCurScene->field_404.IsSetParam<SMPanelParams>()) {
                        this->apply_render_params(shaderParams);
                    }

                    auto v17 = sub_544300(this, v6[3]);
                    if (v17 != nullptr) {
                        if (v17->size() > 0) {
                            auto *v1 = &v17->at(0);
                            auto *v18 = to_pointer(v1);
                            if (v18 != nullptr) {
                                USLightParam v44{v18};
                                shaderParams.SetParam(v44);
                            }
                        }
                    }

                    nglListAddMesh(v4, *bit_cast<math::MatClass<4, 3> *>(&v6), &meshParams, &shaderParams);
                }

                if (this->members.size() > 0) {
                    for (auto &eb : this->members) {
                        if (eb->is_flagged(0x100) && eb->is_flagged(0x200)) {
                            assert(eb->is_an_entity());

                            auto *ent = bit_cast<entity *>(eb);
                            ent->render(a2);
                        }
                    }
                }

                if (this->is_flagged(0x40000) && this->is_flagged(0x200)) {
                    auto *current_view_camera = g_game_ptr->get_current_view_camera(0);
                    auto v51 = current_view_camera->get_abs_position();
                    auto v48 = current_view_camera->get_abs_po().get_z_facing();
                    auto v45 = this->get_abs_position() - v51;
                    auto radius = this->get_visual_radius();
                    auto v33 = dot(v48, v45);
                    if (v33 <= 50.0f && -radius <= v33) {
                        v45 += v48 * radius;
                        auto v50 = dot(v48, v45);
                        if (v50 >= v45.length() * 0.5f) {
                            if (!this->is_flagged(0x8000000u) || !this->render_complex_shadow(v33)) {
                                this->render_simple_shadow(v33, a2);
                            }
                        }
                    }
                }
            }
        } else {
            THISCALL(0x004F9930, this, a2);
        }
    } else {
        this->debug_render();
    }
}

//0x004D0AA0
void conglomerate::_set_render_alpha_mod(Float a2)
{
    actor::set_render_alpha_mod(a2);

    for (auto &member : this->members) {
        auto *v5 = bit_cast<entity *>(member);
        if (v5->is_an_entity() && v5->get_bone_idx() < 0) {
            v5->set_render_alpha_mod(a2);
        }
    }
}

void conglomerate::debug_render()
{
    TRACE("conglomerate::debug_render");

    if (g_camera_link() == nullptr) {
        return;
    }

    auto &v1 = this->get_abs_po();
    auto v139 = this->get_abs_position() + v1.get_z_facing() + YVEC;
    [[maybe_unused]] auto v5 = this->get_abs_position() + YVEC;
    render_beam(v5, v139, color32{33, 134, 216, 128}, 0.1, false);

    auto &v6 = this->get_abs_po();
    auto v9 = this->get_abs_position() + v6.get_z_facing() + YVEC;
    render_debug_hemisphere(v9, 0.12, color32{242, 124, 6, 128});

    auto v12 = g_camera_link()->get_abs_position() - this->get_abs_position();
    auto v189 = v12.length2();
    auto v176 = this->get_visual_radius();
    auto v245 = (sqr(v176) > v189 && debug_render_get_ival(SKELETONS) == 1);
    if (v245) {
        auto v13 = this->get_id();
        auto *v177 = v13.to_string();

        color32 v141{255, 0, 0, 255};
        auto &v14 = this->get_abs_position();
        print_3d_text(v14, v141, 0.5, "%s", v177);
    }

    for (auto i = 0; i < this->members.size(); ++i) {
        auto &member = this->members.at(i);
        const color32 v165{33, 134, 216, 128};

        auto v18 = this->member_parents.at(i);
        if (int8_t(v18) < 0 || v18 >= this->skin_bones.size() + this->members.size()) {
            auto &v143 = this->get_abs_position();
            auto &v29 = member->get_abs_position();
            render_beam(v29, v143, v165, 0.02, 0);
        } else {
            entity_base *v21 =
                (v18 >= this->members.size() ? this->skin_bones.at(v18 - this->members.size()) : this->members.at(v18));

            auto &a2 = v21->get_abs_position();
            auto &v26 = member->get_abs_position();
            render_beam(v26, a2, v165, 0.02, 0);
        }

        color32 v178{242, 124, 6, 128};
        auto &v32 = member->get_abs_position();
        render_debug_hemisphere(v32, 0.02, v178);

        if (v245) {
            auto v35 = member->get_id();
            auto *v179 = v35.to_string();
            color32 v144{255, 0, 0, 255};
            auto &member_abs_pos = member->get_abs_position();
            print_3d_text(member_abs_pos, v144, 0.5, "%s", v179);

            color32 v166{255, 0, 0, 128};
            auto &member_rel_po = member->get_rel_po();
            auto &v42 = member_rel_po.get_x_facing();
            auto v145 = v42 * 0.050000001;
            auto v146 = member_abs_pos + v145;
            render_beam(member_abs_pos, v146, v166, 0.0099999998, 0);

            color32 v167{0, 255, 0, 128};
            auto &v52 = member_rel_po.get_y_facing();
            auto v147 = v52 * 0.050000001;
            auto v148 = member_abs_pos + v147;
            render_beam(member_abs_pos, v148, v167, 0.0099999998, 0);

            color32 v168{0, 0, 255, 128};
            auto &v62 = member_rel_po.get_z_facing();
            auto v149 = v62 * 0.050000001;
            auto v150 = member_abs_pos + v149;
            render_beam(member_abs_pos, v150, v168, 0.0099999998, 0);
        }
    }

    for (auto i = 0; i < this->skin_bones.size(); ++i) {
        auto &skin_bone = this->skin_bones.at(i);

        {
            const color32 v170{33, 134, 216, 128};
            auto v72 = this->skin_bone_parents.at(i);
            if (int8_t(v72) < 0 || (v72 >= this->skin_bones.size() + this->members.size())) {
                auto &v152 = this->get_abs_position();
                auto &v83 = skin_bone->get_abs_position();
                render_beam(v83, v152, v170, 0.02, false);
            } else {
                entity_base *parent = (v72 >= this->members.size() ? this->skin_bones.at(v72 - this->members.size())
                                                                   : this->members.at(v72));

                auto v151 = parent->get_abs_position();
                auto &v80 = skin_bone->get_abs_position();
                render_beam(v80, v151, v170, 0.02, false);
            }
        }

        color32 v180{6, 242, 6, 128};

        auto &v86 = skin_bone->get_abs_position();
        render_debug_hemisphere(v86, 0.02, v180);

        if (v245) {
            auto v89 = skin_bone->get_id();
            auto *v181 = v89.to_string();
            color32 v153{255, 0, 0, 255};

            auto &skin_bone_abs_pos = skin_bone->get_abs_position();
            print_3d_text(skin_bone_abs_pos, v153, 0.5, "%s", v181);

            color32 v171{255, 0, 0, 128};
            auto &skin_bone_abs_po = skin_bone->get_abs_po();
            auto v154 = skin_bone_abs_po.get_x_facing() * 0.050000001;

            auto v155 = skin_bone_abs_pos + v154;
            render_beam(skin_bone_abs_pos, v155, v171, 0.0099999998, false);

            color32 v172{0, 255, 0, 128};
            auto &v106 = skin_bone_abs_po.get_y_facing();
            auto v156 = v106 * 0.050000001;

            auto v157 = skin_bone_abs_pos + v156;
            render_beam(skin_bone_abs_pos, v157, v172, 0.0099999998, false);

            color32 v173{0, 0, 255, 128};
            auto &v116 = skin_bone_abs_po.get_z_facing();
            auto v158 = v116 * 0.050000001;

            auto v159 = skin_bone_abs_pos + v158;
            render_beam(skin_bone_abs_pos, v159, v173, 0.0099999998, false);
        }
    }

    if (debug_render_get_ival(SKELETONS) == 2) {
        static string_hash stru_1564240{"CAMERA_ROOT"};

        auto *v123 = this->get_member(stru_1564240, true);
        if (v123 != nullptr) {
            auto *v244 = this->get_member(stru_1564240, true);
            color32 v182{0, 255, 0, 255};
            auto &v125 = v244->get_abs_position();
            render_debug_hemisphere(v125, 0.1, v182);
            auto v126 = v244->get_id();
            auto *v183 = v126.to_string();

            color32 v160{255, 0, 0, 255};
            auto &v127 = v244->get_abs_position();
            print_3d_text(v127, v160, 0.5, "%s", v183);
        }
    }

    if (debug_render_get_ival(SKELETONS) == 3) {
        static string_hash stru_1564218{"BIP01 PROP"};

        auto *v128 = this->get_member(stru_1564218, true);

        if (v128 != nullptr) {
            auto *v243 = this->get_member(stru_1564218, true);
            color32 v184{0, 255, 0, 255};
            auto &v130 = v243->get_abs_position();
            render_debug_hemisphere(v130, 0.1, v184);

            auto v131 = v243->get_id();
            auto *v185 = v131.to_string();
            color32 v161{255, 0, 0, 255};
            auto &v132 = v243->get_abs_position();
            print_3d_text(v132, v161, 0.5, "%s", v185);
        }

        static string_hash stru_156410C{"BIP01 PROP2"};

        auto *v133 = this->get_member(stru_156410C, true);
        if (v133 != nullptr) {
            auto *v242 = this->get_member(stru_156410C, true);
            auto v186 = color32(0, 255, 0, 255);
            auto &v135 = v242->get_abs_position();
            render_debug_hemisphere(v135, 0.1, v186);

            auto v136 = v242->get_id();
            auto *v187 = v136.to_string();
            auto v162 = color32(255, 0, 0, 255);
            auto &v137 = v242->get_abs_position();
            print_3d_text(v137, v162, 0.5, "%s", v187);
        }
    }
}

//0x004D2670
float conglomerate::get_colgeom_radius()
{
    if constexpr (1) {
        if ((this->field_110 & 2) != 0) {
            float v1 = ((this->colgeom != nullptr) ? this->colgeom->get_bounding_sphere_radius() : 0.0f);

            auto *v4 = this->collision_members;
            this->field_10C = v1;
            if (v4 != nullptr && v4->size()) {
                for (auto &act : (*v4)) {
                    vector3d v8 = this->get_colgeom_center();

                    vector3d v9 = act->get_colgeom_center();

                    auto tmp = v9 - v8;

                    auto v10 = act->get_colgeom_radius() + tmp.length();

                    if (v10 > this->field_10C) {
                        this->field_10C = v10;
                    }
                }

                this->field_10C *= 1.1f;
            }

            this->field_110 &= 0xFFFFFFFD;
        }

        return this->field_10C;

    } else {
        float __fastcall (*func)(void *) = CAST(func, 0x004D2670);

        return func(this);
    }
}

//0x00509F10
vector3d conglomerate::get_colgeom_center()
{
    if (this->colgeom != nullptr) {
        auto &v3 = this->get_abs_po();
        auto v4 = this->colgeom->get_local_space_bounding_sphere_center();

        auto v7 = v3.m * v4;
        return v7;
    }

    return this->get_abs_position();
}

//0x004C1970
void conglomerate::radius_changed(bool a2)
{
    if (a2) {
        this->field_110 |= 3u;
        actor::radius_changed(a2);
    }
}

//@orig
//0x0059F910
bool render_drop_shadow(math::MatClass<4, 3> &a1, Float a2, Float a3, bool a4)
{
    TRACE("render_drop_shadow");

    return (CDECL_CALL(0x0059F910, &a1, a2, a3, a4) & 0xFF) != 0;  // bool result: only al is valid
}

//@orig
//0x004E5300
bool conglomerate::render_complex_shadow(Float camera_distance)
{
    assert(this->is_flagged(EFLAG_MISC_CAST_SHADOW) && this->is_flagged(EFLAG_MISC_HIRES_SHADOW));

    assert(camera_distance <= 50.0f);

    if constexpr (0) {
    } else {
        bool(__fastcall * func)(void *, void *edx, Float camera_distance) = CAST(func, 0x004E5300);
        return func(this, nullptr, camera_distance);
    }
}

//@orig
//0x004E4D80
void conglomerate::render_simple_shadow(Float arg0, Float arg4)
{
    assert(this->is_flagged(EFLAG_MISC_CAST_SHADOW) && this->is_flagged(EFLAG_GRAPHICS_VISIBLE));

    if constexpr (0) {
    } else {
        THISCALL(0x004E4D80, this, arg0, arg4);
    }
}

bool binary_search_conglom_member_array(const string_hash &a1, entity_base **a2, int size, int *index)
{
    bool v14 = false;
    int v13 = 0;
    auto v12 = size;
    while (v13 < v12) {
        auto v11 = (v12 + v13) >> 1;
        auto *v4 = a2[v11];
        auto v5 = v4->get_id();
        if (a1 < v5) {
            v12 = (v12 + v13) >> 1;
        } else {
            auto *v6 = a2[v11];
            auto v7 = v6->get_id();
            if (!(a1 > v7)) {
                v14 = true;
                if (index) {
                    *index = v11;
                }

                break;
            }

            v13 = v11 + 1;
        }
    }

    if (!v14 && index != nullptr) {
        if (v12 == size - 1) {
            auto *v8 = a2[v12];
            auto v9 = v8->get_id();
            if (a1 > v9) {
                ++v12;
            }
        }

        *index = v12;
    }

    return v14;
}

//0x004D0590
entity_base *conglomerate::get_member(const string_hash &a2, bool a3)
{
    TRACE("conglomerate::get_member");

    auto members_size = this->members.size();
    if (members_size != 0) {
        auto i = -1;
        auto **data = this->members.m_data;
        if (binary_search_conglom_member_array(a2, data, members_size, &i)) {
            return data[i];
        }
    }

    if (a3) {
        auto *bone = this->get_bone(a2, false);
        return bone;
    }

    return nullptr;
}

bool conglomerate::has_tentacle_ifc()
{
    bool(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x294));
    return func(this);
}

tentacle_interface *conglomerate::tentacle_ifc()
{
    tentacle_interface *(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x298));
    return func(this);
}

bool conglomerate::has_variant_ifc()
{
    bool(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x29C));
    return func(this);
}

variant_interface *conglomerate::variant_ifc()
{
    variant_interface *(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x2A0));
    return func(this);
}

//0x004CCC90
entity_base *conglomerate::get_bone(const string_hash &a2, bool a3)
{
    TRACE("conglomerate::get_bone");

    if constexpr (1) {
        auto skin_bones_size = this->skin_bones.size();
        if (skin_bones_size != 0) {
            auto i = -1;
            auto **data = this->skin_bones.m_data;
            if (binary_search_conglom_member_array(a2, data, skin_bones_size, &i)) {
                return data[i];
            }
        }

        if (a3) {
            return this->get_member(a2, false);
        }

        return nullptr;
    } else {
        return (entity_base *)THISCALL(0x004CCC90, this, &a2, a3);
    }
}

light_manager *conglomerate::get_light_set() const
{
    return this->lightmgr;
}

//unchecked
//0x004F9510
void conglomerate::create_decal_data_ifc()
{
    TRACE("conglomerate::create_decal_data_ifc");

    assert(this->my_decal_data_interface == nullptr);

    auto *mem = mem_alloc(sizeof(decal_data_interface));
    this->my_decal_data_interface = new (mem) decal_data_interface{this};
}

//unchecked
//0x004DBDD0
void conglomerate::create_tentacle_ifc()
{
    TRACE("conglomerate::create_tentacle_ifc");

    assert(this->m_tentacle_interface == nullptr);

    auto *mem = mem_alloc(sizeof(tentacle_interface));
    this->m_tentacle_interface = new (mem) tentacle_interface{this};
}

//@unchecked
//0x004CCBF0
void conglomerate::create_skeleton_ifc()
{
    TRACE("conglomerate::create_skeleton_ifc");

    assert(this->m_skeleton_ifc == nullptr);

    auto *mem = mem_alloc(sizeof(skeleton_interface));
    this->m_skeleton_ifc = new (mem) skeleton_interface{this};
}

//@unchecked
//0x004C1790
void conglomerate::create_script_data_ifc()
{
    TRACE("conglomerate::create_script_data_ifc");

    assert(this->m_script_data_ifc == nullptr);

    auto *mem = mem_alloc(sizeof(script_data_interface));
    this->m_script_data_ifc = new (mem) script_data_interface{this};
}

//@unchecked
//0x004EF920
void conglomerate::create_animation_ifc()
{
    assert(this->m_animation_ifc == nullptr);

    auto *mem = mem_alloc(sizeof(animation_interface));
    this->m_animation_ifc = new (mem) animation_interface{this};
}

//@unchecked
//0x004C0B00
void conglomerate::create_facial_expression_ifc()
{
    TRACE("conglomerate::create_facial_expression_ifc");

    assert(this->m_facial_expression_interface == nullptr);

    auto *mem = mem_alloc(sizeof(facial_expression_interface));
    this->m_facial_expression_interface = new (mem) facial_expression_interface{this};
}

void conglomerate_patch()
{
    {
        FUNC_ADDRESS(address, &conglomerate::get_bone);
        SET_JUMP(0x004CCC90, address);
    }

    {
        FUNC_ADDRESS(address, &conglomerate::get_member);
        SET_JUMP(0x004D0590, address);
    }

    {
        FUNC_ADDRESS(address, &conglomerate::create_parentage_tree);
        REDIRECT(0x004FBDC7, address);
    }

    REDIRECT(0x004E52D4, render_drop_shadow);

    {
        FUNC_ADDRESS(address, &conglomerate::_un_mash);
        set_vfunc(0x00884834, address);
    }

    {
        FUNC_ADDRESS(address, &conglomerate::_render);
        set_vfunc(0x0088487C, address);
    }

    {
        FUNC_ADDRESS(address, &mashable_vector<entity_base *>::custom_un_mash);
        REDIRECT(0x004FCAC8, address);
        REDIRECT(0x004FCE5A, address);
    }

    {
        FUNC_ADDRESS(address, &mashable_vector<int8_t>::custom_un_mash);
        REDIRECT(0x004FCAA6, address);
        REDIRECT(0x004FCAB6, address);
    }

    {
        FUNC_ADDRESS(address, &mashable_vector<po>::custom_un_mash);
        REDIRECT(0x004FC8D4, address);
        REDIRECT(0x004FC8E3, address);
        REDIRECT(0x004FC8F2, address);
    }

    return;

    FUNC_ADDRESS(address, &conglomerate::get_colgeom_radius);
    set_vfunc(0x00884924, address);

    {
        FUNC_ADDRESS(address, &conglomerate::get_colgeom_center);
        //set_vfunc(0x00884928, address);
    }
}
