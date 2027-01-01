#pragma once

// Drawing surface for the new HUD and the new menus: slanted shapes, text and symbols at the resolution of the screen.
//
// Fill a canvas, then put it into the draw list of the game (add_to_scene / add_own_scene) or draw it at once
// (render). All device states are put back. There are no D3DPOOL_DEFAULT resources, so a Reset needs nothing.
// Common look: work\menus\stil.md. 1 unit (canvas::u) = picture height / 1080 * scale; all coordinates are pixels.

#include <cstddef>
#include <cstdint>
#include <vector>

struct IDirect3DDevice9;
struct IDirect3DTexture9;

namespace ui {

struct vec2 {
    float x = 0;
    float y = 0;
};

// Colours are 0xAARRGGBB.
inline constexpr uint32_t INK = 0xFF0B0A14;
inline constexpr uint32_t NIGHT = 0xFF16132B;
inline constexpr uint32_t NIGHT_LIGHT = 0xFF241A4A;
inline constexpr uint32_t NIGHT_DOTS = 0xFF2A2350;
inline constexpr uint32_t PAPER = 0xFFF7F1E3;
inline constexpr uint32_t RED = 0xFFE9213B;
inline constexpr uint32_t RED_DARK = 0xFFA50F2C;
inline constexpr uint32_t CYAN = 0xFF22D3EE;
inline constexpr uint32_t MAGENTA = 0xFFFF2E93;
inline constexpr uint32_t YELLOW = 0xFFFFD21F;
inline constexpr uint32_t MUTED = 0xFFA9A3C4;
inline constexpr uint32_t INACTIVE = 0xFF8D87A8;

inline constexpr float TILT = 0.158f;      // 9 degrees: move to the right per pixel of height
inline constexpr float TILT_LONG = 0.07f;  // 4 degrees, long option lines

uint32_t with_alpha(uint32_t color, float alpha);

enum font { FONT_TEXT, FONT_NARROW, FONT_COUNT };  // Bahnschrift bold, Bahnschrift condensed bold

// Own symbols. White ones take the colour given to canvas::symbol.
enum symbol_id {
    SYM_SPIDER, SYM_VENOM, SYM_FLAG, SYM_CLOCK, SYM_GEM, SYM_DOT, SYM_TRIANGLE, SYM_ARROW, SYM_POINTER, SYM_CROSS,
    SYM_WEB, SYM_PETER, SYM_CARNAGE, SYM_CLAW, SYM_COUNT
};

// Starts compiling the shaders and drawing the letters in the background (a few seconds). Optional, call it from the
// patch function so that everything is there for the first picture.
void prepare();

// Call every frame before drawing, from the thread that draws. True as soon as everything exists. False for good if something is missing: keep the original drawing then.
bool ready(IDirect3DDevice9 *dev);

// Device and picture size of the game
IDirect3DDevice9 *device();
vec2 screen_size();

// Distance to the edge of the screen in pixels: 4.5 % of the width, 48 to 96 units
float standard_margin(float width, float height);

struct text_style {
    float outline = 0;            // pixels, at most about 0.15 of the size
    uint32_t outline_color = INK;
    float lean = 0;               // TILT = italic
    float spacing = 0;            // additional pixels between letters
};

class canvas {
public:
    float width = 1;
    float height = 1;
    float u = 1;
    float alpha = 1;  // for everything that follows

    // Empties the canvas and takes over the screen size
    void begin(float scale = 1);

    // --- Shapes. x/y = left top corner without slant, slant = TILT etc.
    void box(float x, float y, float w, float h, float slant, uint32_t color);
    void frame(float x, float y, float w, float h, float slant, float thickness, uint32_t color);  // outside of the box
    // Box with dots of a second colour that grow downwards or to the right
    void dots(float x, float y, float w, float h, float slant, uint32_t color, uint32_t dot_color, float cell, bool to_right);
    // Filled part of a bar from 0 to 1
    void bar(float x, float y, float w, float h, float slant, float value, uint32_t color, bool from_right = false);
    void ticks(float x, float y, float w, float h, float slant, int count, uint32_t color);
    // Shadow, box and ink frame of 5 units
    void panel(float x, float y, float w, float h, float slant, uint32_t color, bool shadow = true);
    void line(vec2 from, vec2 to, float thickness, uint32_t color);
    // Paper line and second ink line around a panel or a frame of 5 units (HUD)
    void keyline(float x, float y, float w, float h, float slant);
    // Box moved in cyan and magenta, for the misplaced print below a panel
    void misprint(float x, float y, float w, float h, float slant, float distance);
    // inner > 0 = ring, sector > 0 = fading part of the circle around the top (radians to each side)
    void disc(vec2 middle, float radius, uint32_t color, float inner = 0, float sector = 0);

    // --- Text in Windows-1252, size = height of the font in pixels, y = base line, align 0 left, 0.5 middle, 1 right
    float text_width(font f, const char *text, float size, float spacing = 0) const;
    void text(font f, const char *text, float x, float y, float size, uint32_t color, float align = 0,
              const text_style &style = {});
    // Title with cyan and magenta print at +-distance
    void title(const char *text, float x, float y, float size, float distance, float align = 0);

    void symbol(symbol_id id, vec2 middle, float half, uint32_t color = 0xFFFFFFFF, float angle = 0);
    // Texture of the caller, has to live until the list is drawn. Corners: left top, right top, left bottom, right bottom
    void image(IDirect3DTexture9 *texture, const vec2 (&corners)[4], const vec2 (&uv)[4], uint32_t color = 0xFFFFFFFF);
    // The same in two colours, by the brightness of the texture
    void two_tone(IDirect3DTexture9 *texture, const vec2 (&corners)[4], const vec2 (&uv)[4], uint32_t dark, uint32_t light);
    void map_tile(IDirect3DTexture9 *texture, const vec2 (&corners)[4], const vec2 (&uv)[4], vec2 middle, float radius,
                  uint32_t water = 0xFF2E70A8);

    // --- Output. The list of the game is drawn later, so the canvas may still be filled until the end of the
    // frame, but it has to stay alive and must not be emptied before.
    void add_to_scene(float distance = 0);  // into the scene that is open right now, nearer parts are drawn above it
    void add_own_scene();  // as a new scene after everything that was added so far
    void render(IDirect3DDevice9 *dev) const;

private:
    struct vertex {
        float pos[4];
        float a[4];
        float b[4];
        uint32_t color;
        uint32_t second;
    };

    struct batch {
        IDirect3DTexture9 *texture;  // null = symbols and shapes
        bool map;
        size_t start;
        size_t count;
    };

    std::vector<vertex> vertices_;
    std::vector<batch> batches_;

    void quad(const vec2 (&p)[4], const float (&a)[4][4], const float (&b)[4], uint32_t color, uint32_t second,
              IDirect3DTexture9 *texture = nullptr, bool map = false);
    void shape(float x, float y, float w, float h, float slant, uint32_t color, float ring, float mode, float param,
               uint32_t second);
};

}  // namespace ui
