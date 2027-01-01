#pragma once

#include <windows.h>

#include <d3d9.h>

#include <cstdint>
#include <string>
#include <vector>

// Drawing surface of the new menus (menu_view.cpp). Draws with the fixed function pipeline of Direct3D 9 straight
// on the current render target. Unit: pixels, origin at the top left. Between begin() and end() only.
//
// Every state is saved and restored. All resources are in the managed pool, so a lost device needs no attention.
namespace menu_canvas {

using color = uint32_t;  // AARRGGBB

struct point {
    float x;
    float y;
};

struct vertex {
    float x, y, z;
    color c;
    float u, v;
};

// Shapes of one texture each, in drawing order. Always four vertices per shape.
struct mesh {
    struct batch {
        IDirect3DTexture9 *texture;
        uint32_t first;
        uint32_t count;
    };

    std::vector<vertex> vertices;
    std::vector<batch> batches;

    // copy on the graphics card, see draw_static
    IDirect3DVertexBuffer9 *buffer = nullptr;
    uint32_t buffer_count = 0;
    float built_width = 0.0f;
    float built_height = 0.0f;
    float built_key = 0.0f;
};

enum class face { title, text };

struct text_image {
    IDirect3DTexture9 *texture = nullptr;
    int size = 0;         // font height in pixels
    float width = 0.0f;   // of the text
    float baseline = 0.0f;
    int pad = 0;
    int texture_width = 0;
    int texture_height = 0;
    uint32_t used = 0;
};

// False: not possible here, nothing may be drawn.
bool begin(IDirect3DDevice9 *device, float &width, float &height);
void end();

// Of the last begin()
IDirect3DDevice9 *device();

// Applies to everything drawn from now on.
void set_transform(float x, float y, float alpha);

// Shapes, into the immediate mesh (nullptr) or a mesh that is kept.
void rectangle(mesh *to, float x0, float y0, float x1, float y1, color c);
void gradient(mesh *to, const point (&corners)[4], const color (&colors)[4]);  // tl tr bl br
void polygon(mesh *to, const point *points, int count, color c);  // convex, smooth edges
void rounded(mesh *to, float x0, float y0, float x1, float y1, float radius, color c);
void line(mesh *to, point a, point b, float width, color c);
void dot(mesh *to, float x, float y, float radius, color c);
void picture(IDirect3DTexture9 *texture, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1,
             color c = 0xFFFFFFFF);

// Four corners in the order of a mesh: top left, top right, bottom left, bottom right.
void textured(IDirect3DTexture9 *texture, const vertex (&corners)[4]);

// Draws a mesh that does not change. True: it has to be filled first (new, or other size or key).
bool needs_build(mesh &m, float width, float height, float key = 0.0f);
void draw_static(mesh &m);

// Text of one line. nullptr = empty or not possible.
const text_image *text(const std::wstring &string, float size, face f);
// Width only, without making a picture of the text.
float text_width(const std::wstring &string, float size, face f);
// scale: relative to the size the text was made for. slant: shift to the right per pixel upwards.
void draw_text(const text_image *image, float x, float baseline, float scale, float slant, color c);

color fade(color c, float alpha);

}  // namespace menu_canvas
