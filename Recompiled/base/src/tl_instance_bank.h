#pragma once

#include "fixedstring.h"
#include "variable.h"

struct tlHashString;

struct tlInstanceBank {
    struct Node {
        tlFixedString field_0;
        void *field_20;
        int field_24;
        Node *field_28[1];
    };

    Node *field_0;
    Node *field_4;
    int field_8;
    int field_C;
    int field_10;

    tlInstanceBank();

    ~tlInstanceBank();

    void Init();

    int Delete(const tlFixedString &a2);

    Node *Insert(const tlFixedString &a1, void *a3);

    int sub_74A020();

    Node *NewNodeOfLevel(int a1);

    Node *Search(const tlFixedString &a2);

    Node *Search(const tlHashString &a2);
};

extern void tlInstanceBank_patch();
