#pragma once

#include "float.hpp"
#include "font_index.h"

struct nglFont;
struct IGOFrontEnd;
struct PauseMenuSystem;
struct FrontEndMenuSystem;
struct PanelQuad;

struct FEManager {
    FEManager() = default;

    int empty;
    nglFont *field_4[5];
    IGOFrontEnd *IGO;

    PauseMenuSystem *m_pause_menu_system;
    FrontEndMenuSystem *m_fe_menu_system;
    int field_24;
    char field_28;
    char field_29;
    bool field_2A;

    nglFont *GetFont(font_index idx);

    void RenderLoadMeter(bool a2);

    void InitIGO();

    void LoadFont(font_index a2);

    void LoadFonts();

    void Draw();

    PanelQuad *GetDefaultPQ();

    void Update(Float a2);

    void ReleaseFrontEnd();

    void LoadFrontEnd();

    void ReleaseIGO();

    void ReleaseFonts();

    void ReleaseFont(font_index idx);

    static const char *font_name_array[5];
};

extern void RenderLoadMeter();

extern FEManager &g_femanager;

extern void FEManager_patch();
