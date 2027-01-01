#pragma once

#include "float.hpp"
#include "us_pcuv_shader.h"

#include <cstdint>
#include <vector.hpp>

struct fe_mini_map_dot;
struct PanelQuad;
struct PanelAnimFile;
struct PanelFile;
struct matrix4x4;

struct fe_mini_map_widget {
    std::intptr_t m_vtbl;

    PCUV_ShaderMaterial field_4[12];
    vector3d field_244[12];
    vector3d field_2D4[12];
    _std::vector<fe_mini_map_dot *> field_364;
    PanelFile *mini_map_icons;
    PanelQuad *map_icon_spidey;
    PanelQuad *map_icon_others;
    PanelQuad *minimap_ring;
    PanelFile *mini_map_frame;
    PanelQuad *map_frame_black;
    PanelQuad *map_frame_white;
    PanelQuad *map_frame_white_stub;
    PanelQuad *compass_base;
    PanelQuad *compass_arrow;
    PanelQuad *map_frame_map_placeholder;
    PanelAnimFile *field_3A0;
    void *field_3A4;
    char field_3A8;
    float field_3AC;
    int field_3B0;
    int field_3B4;

    fe_mini_map_widget();

    //virtual
    ~fe_mini_map_widget();

    void PrepareRegions();

    void RenderMeshes(matrix4x4 *a2, float &a4);

    void UpdatePOIs(matrix4x4 *a2, Float a3, Float a4, Float a5, Float a6, Float a7);

    void _Init();

    //virtual
    void Init();

    void _Draw();

    //virtual
    void Draw();

    void _Update(Float a2);

    //virtual
    void Update(Float a2);

    static inline void *g_vtbl[]{
        nullptr,
        func_address(&fe_mini_map_widget::_Init),
        func_address(&fe_mini_map_widget::_Draw),
        func_address(&fe_mini_map_widget::_Update),
    };
};

extern void fe_mini_map_widget_patch();
