#pragma once

// No visible appearing of buildings: districts, groups of parts and the boxes of the simplified city are blended in and
// out, and usm_modern.log can tell what still jumps. Settings: see popin.cpp. Called from patch_draw_distance.
struct popin_options {
    float radius;     // buildings of loaded districts are drawn up to here (m)
    float lod_scale;  // LodScale
    bool boxes;       // the boxes of the simplified city are collected (city_boxes.cpp)
    bool far_ground;  // GroundDistance: the ground of a district is drawn beyond radius
};

extern void popin_patch(const popin_options &options);

namespace popin {

extern bool g_boxes;  // the boxes are hidden where the real buildings are, not by their distance alone

// 0 = the real building is there, 1 = box only. place in the world, distance_sq on the ground to the camera
extern float box_opacity(const float *place, float distance_sq);

// The same for the stand-in of a large building (its middle, distance on the ground)
extern float part_opacity(const float *place, float distance);

// For the log: a box was drawn (opacity > 0) or not
extern void count_box(const float *place, float distance_sq, float opacity);

extern bool logging();

}  // namespace popin
