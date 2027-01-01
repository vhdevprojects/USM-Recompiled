#pragma once

#include "vector3d.h"

#include "config.h"

#include <vector.hpp>

struct spline {
    enum eSplineType {};

    _std::vector<vector3d> control_pts;
    _std::vector<float> control_pts_pct;
    _std::vector<vector3d> curve_pts;
    int field_30;
    int field_34;
    eSplineType field_38;
    bool field_3C;
    bool need_rebuild;
    bool field_3E;
    float field_40;
    vector3d field_44;

    spline();

    void set_control_pt(int32_t index, const vector3d &a3);

    vector3d &get_control_pt(int index);

    void build(int a2, spline::eSplineType a3);

    void compute_spline_pos(Float a3, vector3d &a4, bool a5, spline::eSplineType a6);

    void compute_spline_pos(int index, Float a3, vector3d &a4, bool a5, spline::eSplineType a6);

    void compute_bezier_pos(int a2, Float a3, vector3d &a4);

    Float curve_length(Float a2);

    void rebuild_helper();

    void add_control_pt(const vector3d &a1);

    void clear();

    void reserve_control_pts(int a2);

    void set_force_start(bool a2);

    inline uint32_t get_num_control_pts()
    {
        return control_pts.size();
    }
};

extern void spline_patch();
