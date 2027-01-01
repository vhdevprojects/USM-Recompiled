#include "aeps.h"
#include "ai_find_best_swing_anchor.h"
#include "ai_interaction_data.h"
#include "ai_interact_resource_handler.h"
#include "ai_path.h"
#include "ai_player_controller.h"
#include "ai_state_graph_resource_handler.h"
#include "ai_state_jump.h"
#include "ai_state_run.h"
#include "ai_state_swing.h"
#include "ai_state_web_zip.h"
#include "als_animation_logic_system.h"
#include "als_animation_logic_system_interface.h"
#include "als_animation_logic_system_shared.h"
#include "als_basic_rule_data.h"
#include "als_inode.h"
#include "als_meta_anim_base.h"
#include "als_meta_anim_swing.h"
#include "als_meta_aimed_shot_vert.h"
#include "als_meta_anim_table_shared.h"
#include "als_mocomp.h"
#include "als_motion_compensator.h"
#include "als_resource_handler.h"
#include "als_res_data.h"
#include "als_simple_orientation.h"
#include "als_scripted_category.h"
#include "als_scripted_state.h"
#include "als_transition_group_base.h"
#include "alternate_costumes.h"
#include "anchor_query_visitor.h"
#include "animation_controller.h"
#include "animation_interface.h"
#include "anim_handle.h"
#include "anim_record.h"
#include "anim_resource_handler.h"
#include "app.h"
#include "arbitrarypocharcomp.h"
#include "base_ai_resource_handler.h"
#include "base_ai_core.h"
#include "base_ai_res_state_graph.h"
#include "base_ai_state_machine.h"
#include "base_tl_resource_handler.h"
#include "beam.h"
#include "box_trigger_resource_handler.h"
#include "camera_mode.h"
#include "camera_target_info.h"
#include "character_anim_controller.h"
#include "character_anim_inst.h"
#include "character_pose_skel.h"
#include "character_viewer.h"
#include "charcomponentbase.h"
#include "chuck_callbacks.h"
#include "city_lights.h"
#include "city_lod.h"
#include "collide_aux.h"
#include "collision_capsule.h"
#include "colmesh.h"
#include "combat_inode.h"
#include "combo_system.h"
#include "comic_panels.h"
#include "conglom.h"
#include "console.h"
#include "core_ai_resource.h"
#include "cut_scene_resource_handler.h"
#include "cut_scene_player.h"
#include "damage_interface.h"
#include "daynight.h"
#include "eligible_pack.h"
#include "eligible_pack_streamer.h"
#include "entity_mash.h"
#include "event_manager.h"
#include "fakerootentcompdecomp.h"
#include "fefloatingtext.h"
#include "femanager.h"
#include "femenuentry.h"
#include "femultilinetext.h"
#include "fe_dialog_text.h"
#include "fe_menu_nav_bar.h"
#include "fe_mini_map_widget.h"
#include "fe_mission_text.h"
#include "fe_timer_widget.h"
#include "flexiblecharcomp.h"
#include "frontendmenusystem.h"
#include "fx_cache.h"
#include "gab_database_resource_handler.h"
#include "game.h"
#include "game_data_meat.h"
#include "game_settings.h"
#include "genericcharcomp.h"
#include "generic_anim_controller.h"
#include "geometry_manager.h"
#include "ghetto_mash_file_header.h"
#include "glass_house_manager.h"
#include "glass_house_resource_handler.h"
#include "hero_base_state.h"
#include "hierarchical_entity_proximity_map.h"
#include "igofrontend.h"
#include "igozoomoutmap.h"
#include "info_node.h"
#include "info_node_desc_list.h"
#include "interaction_inode.h"
#include "interaction_state.h"
#include "input.h"
#include "inputsettings.h"
#include "interactable_interface.h"
#include "item_resource_handler.h"
#include "layer_state_machine_shared.h"
#include "localized_string_table.h"
#include "local_collision.h"
#include "lookat_target_controller.h"
#include "main_menu_keyboard.h"
#include "main_menu_options.h"
#include "material_file_resource_handler.h"
#include "mesh_file_resource_handler.h"
#include "message_board.h"
#include "meta_anim_interact.h"
#include "mission_manager.h"
#include "modapi/mod_events.h"
#include "modapi/mod_loader.h"
#include "modapi/patch_order.h"
#include "modapi/patch_registry.h"
#include "modern/audio_guard.h"
#include "modern/controller.h"
#include "modern/camera.h"
#include "modern/loading.h"
#include "modern/load_screen.h"
#include "modern/menu_speed.h"
#include "modern/language.h"
#include "modern/prompts.h"
#include "modern/frame_rate.h"
#include "modern/crash_log.h"
#include "modern/pool_guard.h"
#include "modern/pose_guard.h"
#include "modern/main_menu_return.h"
#include "modern/own_folder.h"
#include "modern/start_wish.h"
#include "modern/test_copy.h"
#include "modern/controller_menu.h"
#include "modern/settings_menu.h"
#include "modern/controller_ini.h"
#include "modern/render.h"
#include "modern/textures.h"
#include "morph_file_resource_handler.h"
#include "motion_effect_struct.h"
#include "mouselook_controller.h"
#include "moved_entities.h"
#include "multilinestring.h"
#include "nal_anim_controller.h"
#include "nal_pose_comp.h"
#include "oldmath_po.h"
#include "os_developer_options.h"
#include "os_file.h"
#include "panelanimfile.h"
#include "panelfile.h"
#include "panelquad.h"
#include "panelquadsection.h"
#include "panelmeshsection.h"
#include "panel_resource_handler.h"
#include "path_resource_handler.h"
#include "patrol_def_resource_handler.h"
#include "pausemenusystem.h"
#include "pause_menu_controller.h"
#include "pause_menu_message_log.h"
#include "pause_menu_options_display.h"
#include "pause_menu_root.h"
#include "pause_menu_save_load_display.h"
#include "pause_menu_status.h"
#include "pause_menu_transition.h"
#include "pc_joypad_device.h"
#include "ped_spawner.h"
#include "physical_interface.h"
#include "physics_inode.h"
#include "physics_system.h"
#include "pick_up_state.h"
#include "player_controller_inode.h"
#include "plr_loco_crawl_state.h"
#include "plr_loco_crawl_transition_state.h"
#include "pole_swing_inode.h"
#include "pole_swing_state.h"
#include "polytube.h"
#include "quick_anchor_info.h"
#include "region.h"
#include "resource_directory.h"
#include "resource_manager.h"
#include "resource_pack_standalone.h"
#include "resource_pack_streamer.h"
#include "rigid_body.h"
#include "scene_anim.h"
#include "scene_anim_resource_handler.h"
#include "scratchpad_stack.h"
#include "script.h"
#include "script_access.h"
#include "script_controller.h"
#include "script_data_interface.h"
#include "script_executable.h"
#include "script_manager.h"
#include "script_memtrack.h"
#include "script_object.h"
#include "script_var_container.h"
#include "settings.h"
#include "sin_container.h"
#include "skeleton_resource_handler.h"
#include "slc_manager.h"
#include "sound_alias_database_resource_handler.h"
#include "sound_bank_slot.h"
#include "sound_interface.h"
#include "sound_manager.h"
#include "spawnable.h"
#include "spiderman_camera.h"
#include "spider_monkey.h"
#include "spidey_base_state.h"
#include "spidey_combat_inode.h"
#include "string_hash_dictionary.h"
#include "subdivision_static_region_list.h"
#include "swing_anchor_obbfilter.h"
#include "terrain.h"
#include "textureinputpack.h"
#include "texture_resource_handler.h"
#include "timer.h"
#include "tlresourcedirectory.h"
#include "tlresource_directory.h"
#include "tl_instance_bank.h"
#include "traffic.h"
#include "traffic_path_lane.h"
#include "trigger_manager.h"
#include "token_def_list.h"
#include "unlockables_menu.h"
#include "us_decal.h"
#include "us_frontend.h"
#include "us_lod.h"
#include "us_person.h"
#include "us_simpleshader.h"
#include "us_translucentshader.h"
#include "us_variant.h"
#include "variant_interface.h"
#include "vm.h"
#include "vm_executable.h"
#include "vm_thread.h"
#include "web_interface.h"
#include "web_polytube.h"
#include "wds.h"
#include "worldly_pack_slot.h"

#include <corecrt_startup.h>
#include <windows.h>

extern unsigned int hook_controlfp(unsigned int, unsigned int);

extern void initterm(const _PVFV *ppfn, const _PVFV *end);

extern bool CheckDirectXVersionViaDxDiag(uint32_t a1, uint32_t a2, char a3);

extern void create_sound_ifc(HWND a1);

extern void register_class(LPCSTR lpClassName, WNDPROC windowProc, HINSTANCE hInstance, int a4);

extern HRESULT __stdcall HookDirectInput8Create(HINSTANCE hinst, DWORD dwVersion, REFIID riidltf, LPVOID *ppvOut,
                                                LPUNKNOWN punkOuter);

extern void start();

extern void set_nop(ptrdiff_t address, size_t num_bytes);

extern void parse_cmd(const char *str);

extern void redirect_winmain();

extern void register_class_and_create_window(LPCSTR lpClassName, LPCSTR lpWindowName, int X, int Y, int a5, int a6,
                                             WNDPROC windowProc, HINSTANCE hInstance, int a9, DWORD dwStyle);

// Diagnosis: USM_SKIP_GROUPS="3,10-20" leaves the listed groups at the original game code.
// SkipGroups in [Debug] of usm_modern.ini does the same, the environment variable wins.
bool is_group_enabled(int index)
{
    static const std::string skip_list = [] {
        char buffer[512]{};
        if (GetEnvironmentVariableA("USM_SKIP_GROUPS", buffer, sizeof(buffer)) > 0) {
            return std::string{buffer};
        }

        return modern_ini::get_string("Debug", "SkipGroups", "");
    }();

    for (const char *p = skip_list.c_str(); *p != 0;) {
        char *end = nullptr;
        const long first = strtol(p, &end, 10);
        if (end == p) {
            ++p;
            continue;
        }

        long last = first;
        p = end;
        if (*p == '-') {
            last = strtol(p + 1, &end, 10);
            p = end;
        }

        if (index >= first && index <= last) {
            return false;
        }
    }

    return true;
}

#define PATCH_GROUP(index, func)       \
    if (is_group_enabled(index)) {     \
        if (index > 30) {              \
            patch_order::add(#func, func); \
        } else {                       \
            patch_registry::set_owner("openusm:" #func); \
            func();                    \
        }                              \
    } else {                           \
        sp_log("skipped group %s", #func); \
    }

BOOL install_redirects()
{
    sp_log("Installing redirects\n");
    if (patch_registry::wanted()) {
        patch_registry::remember_original();
    }

    //fix invalid float operation
    {
        set_nop(0x005AC34C, 6);

        REDIRECT(0x005AC347, hook_controlfp);
    }

    PATCH_GROUP(0, animation_logic_system_patch);
    PATCH_GROUP(1, als_res_data_patch);
    PATCH_GROUP(2, als_state_machine_patch);
    PATCH_GROUP(3, hero_inode_patch);
    PATCH_GROUP(4, spidey_base_state_patch);
    PATCH_GROUP(5, spidey_combat_inode_patch);
    PATCH_GROUP(6, pole_swing_inode_patch);
    PATCH_GROUP(7, pole_swing_state_patch);
    PATCH_GROUP(8, swing_state_patch);
    PATCH_GROUP(9, web_zip_state_patch);
    PATCH_GROUP(10, ai_core_patch);
    PATCH_GROUP(11, swing_inode_patch);
    PATCH_GROUP(12, swing_anchor_finder_patch);
    PATCH_GROUP(13, physics_inode_patch);
    PATCH_GROUP(14, physical_interface_patch);
    PATCH_GROUP(15, moved_entities_patch);
    PATCH_GROUP(16, hero_base_state_patch);
    PATCH_GROUP(17, ai_state_machine_patch);
    PATCH_GROUP(18, world_dynamics_system_patch);
    PATCH_GROUP(19, entity_base_patch);
    PATCH_GROUP(20, nalChar_patch);
    PATCH_GROUP(21, nalCompSkeleton_patch);
    PATCH_GROUP(22, actor_patch);
    PATCH_GROUP(23, conglomerate_patch);
    PATCH_GROUP(24, nalCharInstance_patch);
    PATCH_GROUP(25, ArbitraryPOCharComp_patch);
    PATCH_GROUP(26, character_anim_controller_patch);
    PATCH_GROUP(27, nal_anim_controller_patch);
    PATCH_GROUP(28, event_manager_patch);
    PATCH_GROUP(29, FlexibleCharComp_patch);
    PATCH_GROUP(30, nalStreamInstance_patch);
    PATCH_GROUP(31, audio_guard_patch);
    PATCH_GROUP(32, gamepad_patch);
    PATCH_GROUP(33, modern_textures_patch);
    PATCH_GROUP(34, modern_render_patch);
    PATCH_GROUP(35, loading_patch);
    PATCH_GROUP(89, load_screen_patch);  // before all others that draw into the finished picture
    PATCH_GROUP(37, modern_camera_patch);
    PATCH_GROUP(38, prompts_patch);
    PATCH_GROUP(43, frame_rate_patch);

    // City map, fast travel, waypoint. After the photo mode, which wants to see the original calls.
    PATCH_GROUP(55, controller_menu_patch);  // after difficulty_patch, whose row it keeps
    PATCH_GROUP(53, language_patch);  // after everything that changes the options

    // After conglomerate_patch and carnage_patch, whose calls it continues
    PATCH_GROUP(57, menu_speed_patch);

    // After crimes_patch, whose hooks it continues



    // After everything that has a place in the step of the game, in the picture or in the options
    PATCH_GROUP(59, settings_menu_patch);
    PATCH_GROUP(71, main_menu_return_patch);  // continues all steps and lies above all pictures

    PATCH_GROUP(73, test_copy_patch);  // test help, only with USM_TEST_COPY
    PATCH_GROUP(110, own_folder_patch);  // only in a folder made by the launcher
    PATCH_GROUP(111, start_wish_patch);  // only with USM_START

    // Last: watches the steps of the simulation with everything that has been put there before
    PATCH_GROUP(60, pose_guard_patch);
    PATCH_GROUP(72, pool_guard_patch);
    PATCH_GROUP(70, crash_log_patch);


    patch_registry::set_owner("base:mod_loader");
    patch_order::add("mod_events", mod_events::patch);  // last
    mod_loader::prepare();
    if (patch_registry::wanted()) {
        patch_registry::compare();
    }

    return TRUE;

    tlResourceDirectory_patch();

    ngl_patch();

    memory_patch();

    combat_inode_patch();

    als_resource_handler_patch();

    REDIRECT(0x005AC500, create_sound_ifc);

    REDIRECT(0x005AC52F, parse_cmd);

    REDIRECT(0x005AC301, CheckDirectXVersionViaDxDiag);

    REDIRECT(0x005AC4A9, register_class_and_create_window);

    {
        DWORD hookDirectInputAddress = (DWORD)HookDirectInput8Create;
        REDIRECT(0x008218B0, hookDirectInputAddress);
        set_nop(0x008218B5, 1);
        sp_log("Patching the DirectInput8Create call\n");
    }

    Timer_patch();

    traffic_patch();

    usm_anim_player_patch();

    animation_controller_patch();

    generic_anim_controller_patch();

    info_node_patch();

    mash_virtual_base_patch();

    tlInstanceBank_patch();

    nalCompInstance_patch();

    mission_manager_patch();

    return true;

    vehicle_patch();

    CharComponentBase_patch();

    GenericCharComp_patch();

    nalCompAnim_patch();

    FakerootEntCompDecomp_patch();

    fe_timer_widget_patch();

    FEText_patch();

    PanelFile_patch();

    if constexpr (1) {
        worldly_pack_slot_patch();

        nsl_patch();

        wds_script_manager_patch();

        entity_handle_manager_patch();

        eligible_pack_patch();

        chuck_callbacks_patch();
    }

    //REDIRECT(0, sub_5952D0);

    //standalone patches
    if constexpr (1) {
        slc_manager_patch();

        tl_patch();

        resource_manager_patch();

        script_manager_patch();

        slab_allocator_patch();

        nfl_system_patch();
    }

    token_def_list_patch();

    wds_token_manager_patch();

    app_patch();

    entity_patch();

    terrain_patch();

    fixed_pool_patch();

    if constexpr (1) {
        pc_joypad_device_patch();

        player_controller_inode_patch();

        camera_mode_patch();

        game_button_patch();

        mouselook_controller_patch();

        lookat_target_controller_patch();

        controller_patch();

        scene_anim_patch();

        camera_patch();

        comic_panels_patch();

        us_person_patch();

        script_controller_patch();

        geometry_manager_patch();

        input_mgr_patch();
    }

    if constexpr (0) {
        console_patch();
    } else {
        game_patch();
    }

    if constexpr (1) {
        script_executable_patch();

        script_patch();

        script_instance_patch();

        script_access_patch();
    }

    string_hash_dictionary_patch();

    mAvlTree_patch();

    city_lights_patch();

    mashable_vector_patch();

    animation_interface_patch();

    if constexpr (1) {
        vm_patch();

        vm_thread_patch();

        vm_executable_patch();
    }

    if constexpr (1) {
        resource_pack_streamer_patch();

        resource_partition_patch();

        resource_pack_slot_patch();

        resource_pack_standalone_patch();

        resource_key_patch();
    }

    return true;

    redirect_winmain();

    wds_render_manager_patch();

    wds_camera_manager_patch();

    resource_directory_patch();

    tlresource_directory_patch();

    input_settings_patch();

    game_settings_patch();

    if constexpr (1) {
        us_decal_patch();

        us_lod_patch();

        us_translucentshader_patch();

        us_simpleshader_patch();
    }

    if constexpr (1) {
        sound_manager_patch();

        fx_cache_patch();

        cached_special_effect_patch();

        damage_interface_patch();

        core_ai_resource_patch();

        sound_bank_slot_patch();

        settings_patch();

        static_region_list_methods_patch();

        aeps_patch();

        game_camera_patch();

        region_patch();

        matrix4x4_patch();

        ai_interaction_data_patch();

        collision_capsule_patch();

        city_lod_patch();

        jump_state_patch();

        polytube_patch();

        web_interface_patch();

        web_polytube_patch();

        beam_patch();

        motion_effect_struct_patch();

        ngl_vertexdef_patch();

        camera_target_info_patch();

        spiderman_camera_patch();

        script_data_interface_patch();

        entity_mash_patch();

        anim_record_patch();

        sound_interface_patch();
    }

    if constexpr (1) {
        combo_system_patch();

        combo_system_move_patch();

        meta_anim_interact_patch();

        Input_patch();

        sin_container_patch();

        daynight_patch();

        FrontEnd_Shader_patch();

        nglShader_patch();
    }

    if constexpr (1) {
        PanelMeshSection_patch();

        fe_mini_map_widget_patch();

        IGOFrontEnd_patch();

        spider_monkey_patch();

        FEManager_patch();

        MultiLineString_patch();

        menu_nav_bar_patch();
    }

    if constexpr (1) {
        pause_menu_message_log_patch();

        pause_menu_save_load_display_patch();

        pause_menu_controller_patch();

        pause_menu_options_display_patch();

        pause_menu_transition_patch();

        pause_menu_status_patch();

        pause_menu_root_patch();

        unlockables_menu_patch();
    }

    if constexpr (1) {
        PauseMenuSystem_patch();

        cg_mesh_patch();

        FEFloatingText_patch();

        FEMultiLineText_patch();

        PanelAnimFile_patch();

        fe_dialog_text_patch();

        PanelQuad_patch();

        localized_string_table_patch();

        animation_logic_system_shared_patch();

        mash_info_struct_patch();
    }

    if constexpr (1) {
        os_file_patch();

        traffic_path_lane_patch();

        spawnable_patch();

        ai_path_patch();
    }

    if constexpr (1) {
        interactable_interface_patch();

        trigger_manager_patch();

        variant_interface_patch();
    }

    if constexpr (1) {
        script_memtrack_patch();

        scratchpad_stack_patch();

        cut_scene_player_patch();
    }

    if constexpr (1) {
        anim_handle_patch();

        plr_loco_crawl_state_patch();

        plr_loco_crawl_transition_state_patch();

        ai_player_controller_patch();

        line_info_patch();

        local_collision_patch();

        hierarchical_entity_proximity_map_patch();

        enhanced_state_patch();

        ped_spawner_patch();
    }

    //resource handler patches
    if constexpr (1) {
        ai_interact_resource_handler_patch();

        cut_scene_resource_handler_patch();

        patrol_def_resource_handler_patch();

        item_resource_handler_patch();

        box_trigger_resource_handler_patch();

        path_resource_handler_patch();

        ai_state_graph_resource_handler_patch();

        scene_anim_resource_handler_patch();

        anim_resource_handler_patch();

        base_ai_resource_handler_patch();

        skeleton_resource_handler_patch();

        sound_alias_database_resource_handler_patch();

        glass_house_resource_handler_patch();

        material_file_resource_handler_patch();

        morph_file_resource_handler_patch();

        mesh_file_resource_handler_patch();

        panel_resource_handler_patch();

        texture_resource_handler_patch();

        gab_database_resource_handler_patch();
    }

    //als
    if constexpr (1) {
        als_meta_anim_base_patch();

        als_meta_anim_swing_patch();

        als_meta_aimed_shot_vert_patch();

        als_animation_logic_system_interface_patch();

        als_inode_patch();

        als_meta_anim_table_shared_patch();

        als_state_machine_shared_patch();

        als_transition_group_base_patch();

        als_scripted_category_patch();

        als_category_patch();

        als_simple_orientation_patch();

        als_scripted_state_patch();

        als_state_patch();

        als_layer_state_machine_shared_patch();

        als_basic_rule_data_patch();

        als_mocomp_patch();

        als_motion_compensator_patch();
    }

    return TRUE;

    mission_stack_manager_patch();

    SET_JUMP(0x008223D8, start);

    {
        //REDIRECT(0x008224B1, initterm);
        REDIRECT(0x00822500, initterm);
    }

    os_developer_options_patch();

    rbc_contact_patch();

    spline_patch();

    if constexpr (1) {
        anchor_query_visitor_patch();

        PanelQuadSection_patch();

        rigid_body_patch();

        USVariantShaderNode_patch();

        script_library_class_patch();

        po_patch();

        wds_entity_manager_patch();

        info_node_desc_list_patch();

        FEMenu_patch();

        main_menu_keyboard_patch();

        main_menu_options_patch();

        FrontEndMenuSystem_patch();

        game_data_meat_patch();

        TextureInputPack_patch();

        FEMenuEntry_patch();

        IGOZoomOutMap_patch();

        run_state_patch();
    }

#define ORIGINAL_DLL 0
#if ORIGINAL_DLL
    {
        if constexpr (0) {
            if constexpr (0) {
                //EnableLog l{};

                sp_log("Ints:");

                mString ints{"{"};

                for (size_t i{0}; i < std::size(flag_names()); ++i) {
                    //sp_log("%d %s", i, int_names()[i]);

                    ints += mString{0, "%d \"%s\", \n", i, flag_names()[i]};
                }

                sp_log("%s", ints.c_str());

                assert(0);

                sp_log("\nFlags:");

                for (size_t i{0}; i < std::size(flag_names()); ++i) {
                    sp_log("%d %s", i, flag_names()[i]);
                }

                sp_log("\nStrings:");
                for (size_t i{0}; i < std::size(string_names()); ++i) {
                    sp_log("%d %s", i, string_names()[i]);
                }
            }

            sp_log("\nentity_flavor_names:");

            std::string str{};
            str.reserve(400);

            {
                str += "\n";

                for (int i = 0; i < 28; ++i) {
                    str += entity_flavor_names()[i];
                    str += "\n";
                }

                sp_log(str.c_str());
            }

            sp_log("resource_key_type_ext:");

            {
                str.clear();

                str += "\n";

                //for (auto &ext : resource_key_type_ext())
                auto &ext = resource_key_type_ext()[3];
                {
                    for (size_t i{0}; i < 70u; ++i) {
                        auto Src = ext[i];

                        str += Src;
                        str += ' ';
                        str += std::to_string(i);
                        str += "\n";
                    }

                    str += "\n";
                }

                sp_log(str.c_str());
            }

            assert(0);
        }

        if constexpr (1) {
            FEMenuSystem_patch();

            character_viewer_patch();

            ghetto_mash_file_header_patch();

            string_hash_patch();

            resource_pack_header_patch();

            nfl_driver_patch();
        }

        if constexpr (0) {
            set_nop(0x0076ECF0, 2);

            set_nop(0x0076EA57, 2);
            set_nop(0x0076EA64, 2);
        }

        collide_aux_patch();

        nglRenderList_patch();

        swing_anchor_obbfilter_patch();

        quick_anchor_info_patch();

        glass_house_manager_patch();

        TextureHandle_patch();

        FileUSM_patch();

        ai_state_machine_patch();

        state_graph_patch();

        character_viewer_patch();

        filespec_patch();

        entity_base_patch();

        fe_mission_text_patch();

        alternate_costumes_patch();

        combat_state_patch();

        line_anchor_patch();

        resource_partition_patch();

        eligible_pack_streamer_patch();

        nglMesh_patch();

        interaction_inode_patch();

        pick_up_state_patch();

        cursor_patch();

        //message_board_patch();

#if 0

        
        

        param_block_patch();

        physics_system_patch();
#endif
    }

#endif  //ORIGINAL_DLL

    sp_log("Redirects have been installed\n");

    return TRUE;
}
