#pragma once

#include <windows.h>

#include <d3d9.h>

#include <cstdint>

namespace look_scene {
struct camera;
}

// Which figures of the far traffic stand behind houses? The graphics card counts the visible points of a box around each
// of them in the finished picture and answers one or two pictures later. Hidden: only after several empty answers in a row.
// Visible: with the first answer that is not empty, and the boxes are larger the faster the camera moves, so that a figure
// is there before it comes out from behind an edge. Every doubt counts as visible.
namespace hidden {

// Kept by the figure
struct sight {
    uint32_t asked[4]{};     // numbers of the questions without an answer yet, oldest first
    uint8_t waiting = 0;
    uint8_t empty = 0;       // empty answers in a row
    uint8_t phase = 0;
    bool away = false;       // hidden
    bool known = false;      // there was an answer
    uint32_t epoch = 0;
    uint32_t called = 0;     // picture of the last call of behind
    uint32_t answered = 0;   // picture the last answer is about
    uint32_t seen = 0;       // ms, time of the last answer that was not empty
};

struct counters {
    int asked = 0, away = 0, shown = 0, late = 0, late_points = 0, late_most = 0, pictures = 0;
    int64_t ticks = 0;
};
extern counters g_count;

// Once per picture before the figures. eye: camera, test: count figures that were missing in a picture
void begin(bool on, const float *eye, bool test);

// Is it hidden? Asks again for the next pictures if necessary. at: on the ground, direction and half sizes of the figure
bool behind(sight &s, const float *at, float forward_x, float forward_z, float half_length, float half_width, float height,
            float distance);

// The world is complete, the picture effects are not. The states are saved by the caller
void ask(IDirect3DDevice9 *dev, const IDirect3DDevice9Vtbl &original, IDirect3DVertexShader9 *vertex, IDirect3DPixelShader9 *pixel,
         const look_scene::camera &cam, const float *offset, IDirect3DSurface9 *target, IDirect3DSurface9 *depth);

// Before the device is reset
void release();

}  // namespace hidden
