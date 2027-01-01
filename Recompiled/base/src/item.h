#pragma once

#include "actor.h"
#include "float.hpp"
#include "mstring.h"

struct item : actor {
    using base_type = vhandle_type<actor>;

    item *field_C0;
    item *field_C4;
    bool field_C8;
    bool field_C9;
    bool field_CA;
    bool field_CB;
    bool field_CC;
    int field_D0;
    mString field_D4;
    int field_E4;
    int field_E8;
    int field_EC;
    int field_F0;
    float field_F4;
    int field_F8;
    int field_FC;

    item(const string_hash &a2, uint32_t a3);

    ~item();

    bool is_same_item(const item &a2);

    void remove_from_list();

    //virtual
    bool give_to_entity(actor *a2);

    //virtual
    void release_mem();

    static void frame_advance_all_items(Float a3);

    static item *&inactive_items;

    static item *&active_items;
};
