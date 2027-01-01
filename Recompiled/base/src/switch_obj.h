#pragma once

#include "actor.h"

#include "resource_key.h"

struct switch_obj : actor {
    resource_key field_C0;
    int field_C8;
    int field_CC;
    int field_D0;
    int field_D4;
    bool field_D8;

    switch_obj(const string_hash &a2, unsigned int a3);
};
