#pragma once

#include "float.hpp"

#include <vector.hpp>

#include <cstdint>

struct marky_camera;
struct motion_control_system;
struct camera;
struct controller;

struct wds_camera_manager {
    _std::vector<motion_control_system *> field_0;
    _std::vector<controller *> field_10;
    camera *field_20;
    motion_control_system *field_24;
    motion_control_system *field_28;
    controller *field_2C;
    camera *field_30;
    motion_control_system *field_34;
    motion_control_system *field_38;
    controller *field_3C;
    camera *field_40;
    marky_camera *field_44;
    bool field_48;

    wds_camera_manager();

    bool is_marky_cam_enabled() const
    {
        return this->field_48;
    }

    int add_controller(controller *a2);

    int add_mcs(motion_control_system *a2);

    void advance_controllers(Float a2);

    void setup_cameras();

    void frame_advance(Float a2);

    void usercam_frame_advance(Float a2);

    void scene_analyzer_frame_advance(Float a2);

    void enable_marky_cam(bool a2, Float a3);
};

extern void wds_camera_manager_patch();
