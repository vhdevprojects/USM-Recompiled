#pragma once

#include "eligible_pack_streamer.h"
#include "fixedstring.h"
#include "ideal_pack_info.h"
#include "resource_pack_slot.h"
#include "avltree.h"
#include "vector3d.h"
#include "region_lookup_entry.h"

#include <list.hpp>
#include <vector.hpp>

struct actor;
struct entity;
struct limited_timer;
struct mString;
struct region;
struct vector3d;
struct proximity_map;
struct stack_allocator;
struct subdivision_node_obb_base;
struct traffic_path_graph;
struct traffic_path_brew;

struct pack_switch_info_t {
    eligible_pack *field_0;
    resource_pack_slot *field_4;
    int field_8;
};

struct terrain {
    region **regions;
    proximity_map *region_map;
    stack_allocator *region_proximity_map_allocator;
    int total_regions;
    struct {
        char field_0[34];
        short field_22;
        int field_24;
    } *strips;
    int total_strips;
    vector3d field_18;
    eligible_pack_streamer field_24;
    AvlTree<region_lookup_entry> field_5C;
    region *field_68;
    traffic_path_graph *traffic_ptr;
    _std::vector<pack_switch_info_t> field_70;
    _std::list<region *> field_80;

    terrain(const mString &a2);

    ~terrain();

    void init_region_proximity_map();

    vector3d get_elevation_adv(vector3d &a1, vector3d &a4, actor *a5, entity **a6, subdivision_node_obb_base **a7,
                               Float a8);

    float get_elevation(vector3d &a2, vector3d &a4, actor *exclude_self, entity **a6, subdivision_node_obb_base **a7,
                        Float a8);

    void update_region_pack_info();

    void find_ideal_terrain_packs(_std::vector<ideal_pack_info> *a2);

    void unload_all_districts_immediate();

    void unload_district_immediate(int a2);

    void find_ideal_terrain_packs_internal(const vector3d &a2, region *a3, _std::vector<region *> *a4,
                                           _std::vector<ideal_pack_info> *a5);

    void start_streaming(void (*callback)(void));

    void set_district_variant(int a2, int a3, bool a4);

    void un_mash_audio_boxes(char *a1, int *a2, region *a3);

    void un_mash_region_paths(char *a1, int *a2, region *a3);

    bool un_mash_traffic_paths(char *a2, int *a3, region *reg, traffic_path_brew &a5);

    void force_streamer_refresh();

    void sub_557130();

    region *get_district(int a1);

    void find_regions(const vector3d &a2, _std::vector<region *> *regions) const;

    int add_strip(const mString &a2);

    void unlock_district(int a2);

    region *get_region(int idx);

    auto get_num_regions() const
    {
        return total_regions;
    }

    int find_strip(const mString &a2) const;

    int get_region_index_by_name(const fixedstring<4> &a2) const;

    void unlock_district_pack_slot(int slot_idx);

    bool is_district_pack_slot_locked(int slot_idx) const;

    void frame_advance(Float a2);

    _std::vector<region *> *get_region_info_for_point(vector3d a2);

    region *find_region(const vector3d &a2, region *a3) const;

    region *find_region(string_hash a2) const;

    region *find_innermost_region(const vector3d &a1) const;

    region *find_outermost_region(const vector3d &a2) const;

    void register_region_change_callback(void (*a3)(bool, region *));

    void show_obbs();

    void un_mash_obb(char *a2, int *a3, region *reg);

    void un_mash_texture_to_frame(char *a2, int *a3, region *reg);

    static bool district_construct_callback(resource_pack_slot::callback_enum reason, resource_pack_streamer *a2,
                                            resource_pack_slot *which_pack_slot, limited_timer *a4);

    static bool district_load_started_callback(resource_pack_slot::callback_enum a1, resource_pack_streamer *a2,
                                               resource_pack_slot *a3);

    static bool district_pre_destruct_callback(resource_pack_slot::callback_enum reason, resource_pack_streamer *a2,
                                               resource_pack_slot *which_pack_slot);


    static bool district_load_callback(resource_pack_slot::callback_enum a1, resource_pack_streamer *a2,
                                       resource_pack_slot *a3, limited_timer *a4);

    static bool district_destruct_callback(resource_pack_slot::callback_enum reason, resource_pack_streamer *a2,
                                           resource_pack_slot *which_pack_slot, limited_timer *a4);

    static inline constexpr auto STREAMING_BUBBLE_RADIUS2 = 16.0f;

    static inline auto &regions_for_point = var<_std::vector<region *> *>(0x0095C8D0);

    static inline auto &load_complete_callback = var<void (*)(void)>(0x0095C8C8);

    static inline auto &region_change_callbacks = var<_std::list<void (*)(bool, region *)> *>(0x0095C8CC);

    static inline float &MAX_STREAMING_DISTANCE = var<float>(0x00921DA4);
};

//0x
extern void find_ideal_terrain_packs_callback(_std::vector<ideal_pack_info> *a1);

extern void terrain_patch();
