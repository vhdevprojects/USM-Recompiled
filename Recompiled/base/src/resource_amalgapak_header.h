#pragma once

#include "config.h"
#include "resource_versions.h"
#include "variable.h"

struct mString;

struct resource_amalgapak_header {
    resource_versions field_0;
    int field_14;
    int field_18;
    int field_1C;
    int location_table_size;
    int field_24;
    int memory_map_table_size;
    int field_2C;
    int prerequisite_table_size;
    int field_34;

    resource_amalgapak_header();

    void clear();

    bool verify(const mString &a2);
};
