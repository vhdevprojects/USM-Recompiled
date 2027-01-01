#pragma once

struct actor;
struct dangler;
struct entity_base;
struct polytube;

namespace ai {

struct SpidermanLocoSwingBack {
    int field_0;
    dangler *web_dangler;
    int field_8;
    char field_C;

    SpidermanLocoSwingBack();

    ~SpidermanLocoSwingBack();

    void init(polytube *a2, actor *a3, entity_base *a4);
};
}  // namespace ai
