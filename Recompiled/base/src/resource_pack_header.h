#pragma once

#include "resource_key.h"
#include "resource_versions.h"

struct resource_pack_header {
    resource_versions field_0;
    int field_14;
    int directory_offset;
    int res_dir_mash_size;
    int field_20;
    int field_24;
    int field_28;

    resource_pack_header();

    bool verify(resource_key a2) const;

    void clear();
};

extern void resource_pack_header_patch();
