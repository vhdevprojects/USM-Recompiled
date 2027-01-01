#pragma once

#include "mvector.h"
#include "mVectorBasic.h"
#include "resource_key.h"
#include "vector3d.h"

struct mash_info_struct;
struct nugget;
struct from_mash_in_place_constructor;

struct path_graph_node {
    vector3d field_0;
    int field_C;
    int field_10;
    nugget *field_14;
    mVectorBasic<short> field_18;
    int field_28;
    int field_2C;

    path_graph_node(from_mash_in_place_constructor *a2);

    void finalize(mash::allocation_scope);

    void destruct_mashed_class();

    void clear();
};

struct path_graph_edge {
    int field_0;
    int field_4;
    float field_8;
    short field_C;
    short field_E;
    short field_10;
    short field_12;

    path_graph_edge(from_mash_in_place_constructor *);

    void initialize(mash::allocation_scope a2);

    void finalize(mash::allocation_scope);

    void destruct_mashed_class();

    void clear();
};

struct path_graph {
    resource_key id;
    mVector<path_graph_node> field_8;
    mVector<path_graph_edge> field_1C;
    int field_30;

    path_graph(from_mash_in_place_constructor *a2);

    void destruct_mashed_class();

    void unmash(mash_info_struct *a1, void *a3);
};
