#pragma once

#include "float.hpp"
#include "multi_vector.h"
#include "string_hash.h"

#include <list.hpp>
#include <vector.hpp>

struct box_trigger;
struct camera;
struct convex_box;
struct entity;
struct po;
struct mString;
struct region;
struct item;
struct vector3d;

struct wds_entity_manager {
    multi_vector<entity *> entities;
    multi_vector<item *> items;
    int field_18;
    void *field_1C;
    int field_20;
    int field_24;
    entity *field_28;

    wds_entity_manager();

    inline auto *get_entities()
    {
        return &this->entities;
    }

    inline auto *get_items()
    {
        return &this->items;
    }

    bool is_entity_valid(entity *a1);

    bool is_item_valid(item *a2);

    entity *acquire_entity(string_hash a2, string_hash a3, uint32_t a6);

    entity *acquire_entity(string_hash a1, uint32_t a2);

    entity_base *get_entity(string_hash a1);

    void add_dynamic_instanced_entity(entity *a2);

    void destroy_all_entities_and_items();

    entity *add_to_entities(_std::vector<entity *> *vec, entity *a3);

    int add_entity_internal(_std::vector<entity *> *vec, entity *cam);

    void make_time_limited(entity *a1, Float a2);

    void remove_entity_from_misc_lists(entity *a1);

    item *add_item(_std::vector<item *> *a2, item *a3);

    bool remove_item(item *a2);

    bool remove_entity(entity *a2);

    void release_entity(entity *e);

    void destroy_entity(entity *e);

    int add_ent_to_lists(_std::vector<entity *> *a2, _std::vector<item *> *a3, entity *ent);

    entity *create_and_add_entity_or_subclass(string_hash a2, string_hash a3, const po &a4, const mString &a5,
                                              uint32_t a6, const _std::list<region *> *a7);

    box_trigger *create_and_add_box_trigger(string_hash a1, const vector3d &a3, const convex_box &a4);

    void process_time_limited_entities(Float a2);

    void add_camera(_std::vector<entity *> *vec, camera *a2);

    void add_mic(_std::vector<entity *> *a1, mic *a2);

    void check_water(Float);

    void frame_advance(Float a2);
};

extern void wds_entity_manager_patch();
