#pragma once

#include "global_text_enum.h"

struct localized_string_table {
    struct internal {
        const char *field_0[478];
        const char *field_778[1];
    };

    internal *field_0;
    int field_4;
    int field_8;
    int scripttext_number;

    void sub_60BD30();

    const char *lookup_scripttext_string(int num);

    const char *lookup_localized_string(global_text_enum num);

    static void load_localizer();
};

extern void localized_string_table_patch();
