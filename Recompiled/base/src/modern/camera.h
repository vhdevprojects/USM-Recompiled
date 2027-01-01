#pragma once

// Follow camera (free look, distance, height, speed dependent field of view).
// Settings: usm_modern.ini, section [Camera]. Every value 0 = original behaviour.
extern void modern_camera_patch();

// For render.cpp: does the follow camera change the field of view at all, and the current factor on the
// tangent of half the field of view. The factor is 1 unless the picture is taken by the follow camera.
extern bool modern_camera_uses_fov();
extern float modern_camera_fov_scale();
