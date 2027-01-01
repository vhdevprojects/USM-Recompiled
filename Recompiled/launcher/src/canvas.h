#pragma once

// Drawing in the style of the menus of the game: slanted shapes, dots, text. Coordinates are units, the window is always 1080 of them high.

#include <SDL3/SDL.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ui {

// The colours of ui_canvas.h, 0xAARRGGBB
inline constexpr uint32_t INK = 0xFF0B0A14, NIGHT = 0xFF16132B, NIGHT_LIGHT = 0xFF241A4A, NIGHT_DOTS = 0xFF2F2860, PAPER = 0xFFF7F1E3, RED = 0xFFE9213B,
                          RED_DARK = 0xFFA50F2C, CYAN = 0xFF22D3EE, MAGENTA = 0xFFFF2E93, YELLOW = 0xFFFFD21F, MUTED = 0xFFA9A3C4;
inline constexpr float TILT = 0.158f;

uint32_t with_alpha(uint32_t color, float alpha);

struct point {
    float x, y;
};

class canvas {
public:
    explicit canvas(SDL_Renderer *renderer) : m_renderer(renderer) {}
    ~canvas();

    float width = 1920;
    float scale = 1;  // pixels per unit

    bool begin();  // everything is drawn twice as large, so slanted edges get smooth
    void end();

    void quad(const point (&p)[4], uint32_t a, uint32_t b, uint32_t c, uint32_t d, SDL_Texture *texture = nullptr, const SDL_FRect *part = nullptr);
    void box(float x, float y, float w, float h, float slant, uint32_t color);
    // Dots that get larger to the right
    void dots(float x, float y, float w, float h, float slant, uint32_t color, float cell);
    void panel(float x, float y, float w, float h, float slant, uint32_t color);
    void line(point a, point b, float thickness, uint32_t color);
    void disc(point middle, float radius, uint32_t inside, uint32_t border);
    // y = base line, align 0 left, 0.5 middle, 1 right
    float text(bool narrow, const std::string &text, float x, float y, float size, uint32_t color, float align = 0, float lean = 0);
    float text_width(bool narrow, const std::string &text, float size);
    // The same, but smaller if it does not fit
    void text_in(bool narrow, const std::string &text, float x, float y, float size, float room, uint32_t color, float align = 0);
    // Returns the number of lines
    int paragraph(const std::string &text, float x, float y, float size, float room, uint32_t color);
    void title(const std::string &text, float x, float y, float size);

    SDL_Renderer *renderer() const { return m_renderer; }

private:
    struct cell {
        SDL_FRect part;
        float left, top, width, height, advance;
    };
    struct atlas {
        SDL_Texture *texture = nullptr;
        int x = 1, y = 1, row = 0;
        std::map<uint32_t, cell> cells;
    };

    const cell *find(bool narrow, int pixels, uint32_t letter, SDL_Texture *&texture);

    SDL_Renderer *m_renderer;
    SDL_Texture *m_target = nullptr;
    int m_width = 0, m_height = 0;
    std::map<int, atlas> m_atlases;
};

}  // namespace ui
