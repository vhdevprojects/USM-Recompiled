#pragma once

#include "float.hpp"
#include "font_index.h"

#include <cstddef>
#include <cstdint>

struct FEMenu;

struct FEMenuSystem {
    std::intptr_t m_vtbl;

    FEMenu **field_4;
    font_index field_8;
    int m_index;

    int field_10;
    int m_count;
    uint16_t field_18[8];

    char field_28;
    char field_29;
    short field_2A;

    FEMenuSystem(int a2, font_index a3);

    void *operator new(std::size_t);

    void operator delete(void *, std::size_t);

    //virtual
    void Update(Float);

    //virtual
    void UpdateButtonDown();

    //virtual
    void MakeActive(int idx);

    //virtual
    void HandleMessage(int a2, int a3, int a4);

    void _HandleMessage(int a2, int a3, int a4);

    //virtual
    char GetDefaultColorScheme();

    //virtual
    bool GetSingleInput();

    //virtual
    void OnButtonPress(int a2, int a3);

    //virtual
    void OnButtonRelease(int a2, int a3);

    //virtual
    void UpdateButtonPresses();
};

extern void FEMenuSystem_patch();
