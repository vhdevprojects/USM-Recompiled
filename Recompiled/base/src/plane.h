#pragma once

struct vector3d;

struct plane {
    float arr[4];

    plane() = default;

    plane(const vector3d &a2, const vector3d &a3);
};
