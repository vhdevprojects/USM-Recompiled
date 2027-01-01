#include "path_graph.h"

#include "common.h"
#include "func_wrapper.h"
#include "mash_info_struct.h"
#include "nugget.h"

VALIDATE_SIZE(path_graph_node, 0x30);

VALIDATE_SIZE(path_graph, 0x34);
VALIDATE_ALIGNMENT(path_graph, 4);

path_graph_node::path_graph_node(from_mash_in_place_constructor *a2) : field_18(a2)
{
    if (this->field_14 != nullptr) {
        mash_info_struct::construct_class(this->field_14);
    }
}

//@unchecked
//0x005CC110
void path_graph_node::finalize(mash::allocation_scope)
{
    this->clear();
}

void path_graph_node::destruct_mashed_class()
{
    this->finalize(mash::FROM_MASH);

    this->field_18.destruct_mashed_class();

    if (this->field_14 != nullptr) {
        delete this->field_14;
        this->field_14 = nullptr;
    }
}

//@unchecked
//0x005C7730
void path_graph_node::clear()
{
    this->field_0 = ZEROVEC;

    this->field_C = 0;
    this->field_10 = 0;

    this->field_18.clear();

    this->field_28 = 0;
    this->field_2C = -1;

    auto *v3 = this->field_14;
    if (v3 != nullptr) {
        auto v4 = this->field_14->is_from_mash();
        if (v4) {
            this->field_14->destruct_mashed_class();
            this->field_14 = nullptr;
            return;
        }

        if (this->field_14 != nullptr) {
            delete this->field_14;
        }

        this->field_14 = nullptr;
    }

    this->field_14 = nullptr;
}

path_graph_edge::path_graph_edge(from_mash_in_place_constructor *)
{
    this->initialize(mash::FROM_MASH);
}

void path_graph_edge::initialize(mash::allocation_scope a2)
{
    if (a2 == mash::ALLOCATED) {
        this->clear();
    }
}

void path_graph_edge::finalize(mash::allocation_scope)
{
    this->clear();
}

void path_graph_edge::destruct_mashed_class()
{
    this->finalize(mash::FROM_MASH);
}

void path_graph_edge::clear()
{
    this->field_E = -1;
    this->field_C = -1;
    this->field_0 = 0;
    this->field_4 = 0;
    this->field_8 = 1.0;
    this->field_10 = -1;
}

//@orig
//0x005DE080
path_graph::path_graph(from_mash_in_place_constructor *a2)
{
    THISCALL(0x005DE080, this, a2);
}

//@orig
//0x005DC3A0
void path_graph::destruct_mashed_class()
{
    THISCALL(0x005DC3A0, this);
}

//@orig
//0x005DC3E0
void path_graph::unmash(mash_info_struct *a1, void *a3)
{
    THISCALL(0x005DC3E0, this, a1, a3);
}
