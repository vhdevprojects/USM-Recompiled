// Symbols of the PlayStation, Xbox and Switch pads as a font of the game.
//
// The PC version still loads the button font of the Xbox version: A B X Y, L, R, white, black, start, back,
// arrows and sticks (characters 33..62, 28x28 units each, 256x256 texture whose lower half is empty). The new
// texture contains the original one enlarged four times and the additional symbols below it.

#include "prompt_glyphs.h"

#include "controller.h"

#include "ngl.h"
#include "ngl_font.h"
#include "variables.h"

#include <windows.h>

#include <d3d9.h>
#include <d3dx9tex.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <vector>

namespace {

static_assert(sizeof(nglGlyphInfo) == 0x1C && sizeof(nglGlyphSize) == 0x10);

constexpr int ATLAS = 1024;
constexpr int ATLAS_HEIGHT = 2048;     // the upper half is the square texture of the original
constexpr int SCALE = 4;               // atlas pixels per font unit
constexpr int CELL = 28;               // height of a symbol in font units
constexpr int CELL_PX = CELL * SCALE;
constexpr int FIRST_FREE_ROW = 540;    // the symbols of the original end at 130 * 4
constexpr int FIRST_GLYPH = 32;
constexpr int GLYPH_COUNT = 31;

struct color {
    float r;
    float g;
    float b;
};

constexpr color BLACK{0.0f, 0.0f, 0.0f};
constexpr color BODY{0.20f, 0.20f, 0.23f};
constexpr color WHITE{0.95f, 0.95f, 0.95f};

enum class shape { cross, circle, square, triangle, shoulder, trigger, pill, letter };

struct symbol {
    shape kind;
    int width;  // font units
    const char *label;
    color ink;
    // characters of the font (including the variants of other languages) per pad, nullptr = original symbol
    const char *dualsense;
    const char *dualshock4;
    const char *xbox;
    const char *nintendo = nullptr;         // buttons by place
    const char *nintendo_labels = nullptr;  // buttons by name
};

// ! and 9 ; = are the right trigger, & and : < > the left one, ( and ' the upper shoulder buttons
constexpr symbol SYMBOLS[]{
    {shape::cross, 28, nullptr, {0.55f, 0.72f, 1.0f}, "\"", "\"", nullptr},
    {shape::circle, 28, nullptr, {1.0f, 0.42f, 0.40f}, "%", "%", nullptr},
    {shape::square, 28, nullptr, {0.96f, 0.58f, 0.84f}, "#", "#", nullptr},
    {shape::triangle, 28, nullptr, {0.35f, 0.88f, 0.68f}, "$", "$", nullptr},
    {shape::shoulder, 40, "L1", WHITE, "(", "(", nullptr},
    {shape::shoulder, 40, "R1", WHITE, "'", "'", nullptr},
    {shape::trigger, 40, "L2", WHITE, "&:<>", "&:<>", nullptr},
    {shape::trigger, 40, "R2", WHITE, "!9;=", "!9;=", nullptr},
    {shape::shoulder, 40, "LB", WHITE, nullptr, nullptr, "("},
    {shape::shoulder, 40, "RB", WHITE, nullptr, nullptr, "'"},
    {shape::trigger, 40, "LT", WHITE, nullptr, nullptr, "&:<>"},
    {shape::trigger, 40, "RT", WHITE, nullptr, nullptr, "!9;="},
    {shape::pill, 72, "OPTIONS", WHITE, "-", "-", nullptr},
    {shape::pill, 66, "CREATE", WHITE, "1", nullptr, nullptr},
    {shape::pill, 60, "SHARE", WHITE, nullptr, "1", nullptr},
    {shape::pill, 54, "MENU", WHITE, nullptr, nullptr, "-"},
    {shape::pill, 54, "VIEW", WHITE, nullptr, nullptr, "1"},
    {shape::letter, 28, "A", WHITE, nullptr, nullptr, nullptr, "%", "\""},
    {shape::letter, 28, "B", WHITE, nullptr, nullptr, nullptr, "\"", "%"},
    {shape::letter, 28, "X", WHITE, nullptr, nullptr, nullptr, "$", "#"},
    {shape::letter, 28, "Y", WHITE, nullptr, nullptr, nullptr, "#", "$"},
    {shape::shoulder, 40, "L", WHITE, nullptr, nullptr, nullptr, "(", "("},
    {shape::shoulder, 40, "R", WHITE, nullptr, nullptr, nullptr, "'", "'"},
    {shape::trigger, 40, "ZL", WHITE, nullptr, nullptr, nullptr, "&:<>", "&:<>"},
    {shape::trigger, 40, "ZR", WHITE, nullptr, nullptr, nullptr, "!9;=", "!9;="},
    {shape::letter, 28, "+", WHITE, nullptr, nullptr, nullptr, "-", "-"},
    {shape::letter, 28, "\x96", WHITE, nullptr, nullptr, nullptr, "1", "1"},
};

struct placement {
    int x;
    int y;
};

// Coverage of a pixel, distance < 0 is inside
float coverage(float distance)
{
    return std::clamp(0.5f - distance, 0.0f, 1.0f);
}

float segment(float x, float y, float ax, float ay, float bx, float by)
{
    const float dx = bx - ax;
    const float dy = by - ay;
    const float t = std::clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
    return std::hypot(x - ax - t * dx, y - ay - t * dy);
}

float rounded_box(float x, float y, float half_x, float half_y, float radius)
{
    const float qx = std::abs(x) - half_x + radius;
    const float qy = std::abs(y) - half_y + radius;
    return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - radius;
}

struct pixel {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 0.0f;

    void put(const color &c, float alpha)
    {
        const float result = alpha + a * (1.0f - alpha);
        if (result <= 0.0f) {
            return;
        }

        const float share = alpha / result;
        r += (c.r - r) * share;
        g += (c.g - g) * share;
        b += (c.b - b) * share;
        a = result;
    }

    uint32_t pack() const
    {
        auto byte = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
        return byte(a) << 24 | byte(r) << 16 | byte(g) << 8 | byte(b);
    }
};

// Coverage of a centred label, empty when Windows cannot draw it
std::vector<uint8_t> render_label(const char *text, int width, int text_height)
{
    std::vector<uint8_t> result;

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -CELL_PX;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    const HDC dc = CreateCompatibleDC(nullptr);
    if (dc == nullptr) {
        return result;
    }

    void *bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    const HFONT font = CreateFontA(-text_height, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, OUT_TT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, "Arial");
    if (bitmap != nullptr && font != nullptr) {
        const HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
        const HGDIOBJ old_font = SelectObject(dc, font);
        const size_t count = static_cast<size_t>(width) * CELL_PX;
        std::memset(bits, 0, count * 4);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));

        RECT area{0, 0, width, CELL_PX};
        const bool drawn = DrawTextA(dc, text, -1, &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP) != 0;
        GdiFlush();
        if (drawn) {
            result.resize(count);
            const auto *source = static_cast<const uint8_t *>(bits);
            for (size_t i = 0; i < count; ++i) {
                result[i] = source[i * 4 + 1];
            }
        }

        SelectObject(dc, old_font);
        SelectObject(dc, old_bitmap);
    }

    if (font != nullptr) {
        DeleteObject(font);
    }

    if (bitmap != nullptr) {
        DeleteObject(bitmap);
    }

    DeleteDC(dc);
    return result;
}

void draw_symbol(const symbol &s, uint8_t *target, int pitch)
{
    const int width = s.width * SCALE;
    const float center_x = static_cast<float>(width) / 2.0f;
    constexpr float CENTER_Y = static_cast<float>(CELL_PX) / 2.0f;
    constexpr float OUTLINE = 7.0f;
    constexpr float STROKE = 6.5f;

    std::vector<uint8_t> label;
    if (s.label != nullptr) {
        label = render_label(s.label, width, s.kind == shape::pill ? 50 : 66);
    }

    for (int py = 0; py < CELL_PX; ++py) {
        auto *row = reinterpret_cast<uint32_t *>(static_cast<void *>(target + py * pitch));
        for (int px = 0; px < width; ++px) {
            const float x = static_cast<float>(px) + 0.5f - center_x;
            const float y = static_cast<float>(py) + 0.5f - CENTER_Y;

            float body = 0.0f;
            float ink = 1000.0f;
            switch (s.kind) {
            case shape::cross:
                body = std::hypot(x, y) - 54.0f;
                ink = std::min(segment(x, y, -21.0f, -21.0f, 21.0f, 21.0f), segment(x, y, -21.0f, 21.0f, 21.0f, -21.0f)) -
                      STROKE;
                break;
            case shape::circle:
                body = std::hypot(x, y) - 54.0f;
                ink = std::abs(std::hypot(x, y) - 25.0f) - STROKE;
                break;
            case shape::square:
                body = std::hypot(x, y) - 54.0f;
                ink = std::abs(rounded_box(x, y, 21.0f, 21.0f, 2.0f)) - STROKE;
                break;
            case shape::triangle:
                body = std::hypot(x, y) - 54.0f;
                ink = std::min({segment(x, y, 0.0f, -28.0f, 26.0f, 17.0f), segment(x, y, 26.0f, 17.0f, -26.0f, 17.0f),
                                segment(x, y, -26.0f, 17.0f, 0.0f, -28.0f)}) -
                      STROKE;
                break;
            case shape::letter:
                body = std::hypot(x, y) - 54.0f;
                break;
            case shape::shoulder:
                body = rounded_box(x, y, center_x - 3.0f, 43.0f, 22.0f);
                break;
            case shape::trigger:
                // round at the top, almost square at the bottom
                body = rounded_box(x, y, center_x - 3.0f, 50.0f, y < 0.0f ? 42.0f : 12.0f);
                break;
            case shape::pill:
                body = rounded_box(x, y, center_x - 3.0f, 40.0f, 40.0f);
                break;
            }

            pixel out;
            out.put(BLACK, coverage(body));
            out.put(BODY, coverage(body + OUTLINE));
            out.put(s.ink, coverage(ink));
            if (!label.empty()) {
                out.put(s.ink, static_cast<float>(label[static_cast<size_t>(py) * width + px]) / 255.0f);
            }

            row[px] = out.pack();
        }
    }
}

struct glyph_font {
    nglFont font;
    nglGlyphInfo info[GLYPH_COUNT];
    nglGlyphSize uv[GLYPH_COUNT];
};

glyph_font g_fonts[5];  // pad_style without the keyboard, the last one: nintendo by name
nglTexture g_texture;
bool g_ready = false;
bool g_failed = false;

bool copy_original(IDirect3DTexture9 *source, IDirect3DTexture9 *target)
{
    IDirect3DSurface9 *from = nullptr;
    IDirect3DSurface9 *to = nullptr;
    bool result = false;
    if (SUCCEEDED(source->lpVtbl->GetSurfaceLevel(source, 0, &from)) &&
        SUCCEEDED(target->lpVtbl->GetSurfaceLevel(target, 0, &to))) {
        const RECT upper{0, 0, ATLAS, ATLAS};
        result = SUCCEEDED(
            D3DXLoadSurfaceFromSurface(to, nullptr, &upper, from, nullptr, nullptr, D3DX_FILTER_TRIANGLE, 0));
    }

    if (to != nullptr) {
        to->lpVtbl->Release(to);
    }

    if (from != nullptr) {
        from->lpVtbl->Release(from);
    }

    return result;
}

void build_font(glyph_font &out, const nglFont &original, const char *symbol::*characters_of, const placement *places)
{
    std::memcpy(static_cast<void *>(&out.font), static_cast<const void *>(&original), sizeof(out.font));
    std::copy_n(original.GlyphInfo, GLYPH_COUNT, out.info);
    std::copy_n(original.field_4C, GLYPH_COUNT, out.uv);
    for (auto &uv : out.uv) {
        uv.field_4 *= static_cast<float>(ATLAS) / ATLAS_HEIGHT;
        uv.field_C *= static_cast<float>(ATLAS) / ATLAS_HEIGHT;
    }

    out.font.field_24 = &g_texture;
    out.font.GlyphInfo = out.info;
    out.font.field_4C = out.uv;

    for (size_t i = 0; i < std::size(SYMBOLS); ++i) {
        const auto &s = SYMBOLS[i];
        for (const char *characters = s.*characters_of; characters != nullptr && *characters != '\0'; ++characters) {
            const int index = *characters - FIRST_GLYPH;
            auto &info = out.info[index];
            info.GlyphSize[0] = static_cast<uint32_t>(s.width);
            info.GlyphSize[1] = CELL;
            info.CellWidth = static_cast<uint32_t>(s.width);

            auto &uv = out.uv[index];
            uv.field_0 = static_cast<float>(places[i].x) / ATLAS;
            uv.field_4 = static_cast<float>(places[i].y) / ATLAS_HEIGHT;
            uv.field_8 = static_cast<float>(places[i].x + s.width * SCALE) / ATLAS;
            uv.field_C = static_cast<float>(places[i].y + CELL_PX) / ATLAS_HEIGHT;
        }
    }
}

bool build(const nglFont &original)
{
    if (original.Header.FirstGlyph != FIRST_GLYPH || original.Header.NumGlyphs != GLYPH_COUNT) {
        return false;
    }

    placement places[std::size(SYMBOLS)]{};
    int x = 0;
    int y = FIRST_FREE_ROW;
    for (size_t i = 0; i < std::size(SYMBOLS); ++i) {
        const int width = SYMBOLS[i].width * SCALE;
        if (x + width > ATLAS) {
            x = 0;
            y += CELL_PX + 8;
        }

        places[i] = {x, y};
        x += width + 8;
    }

    if (y + CELL_PX > ATLAS_HEIGHT) {
        return false;
    }

    IDirect3DTexture9 *texture = nullptr;
    if (FAILED(g_Direct3DDevice->lpVtbl->CreateTexture(
            g_Direct3DDevice, ATLAS, ATLAS_HEIGHT, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr))) {
        return false;
    }

    D3DLOCKED_RECT locked{};
    if (!copy_original(original.field_24->DXTexture, texture) ||
        FAILED(texture->lpVtbl->LockRect(texture, 0, &locked, nullptr, 0))) {
        texture->lpVtbl->Release(texture);
        return false;
    }

    auto *bits = static_cast<uint8_t *>(locked.pBits);
    for (int row = ATLAS; row < ATLAS_HEIGHT; ++row) {
        std::memset(bits + row * locked.Pitch, 0, ATLAS * 4);
    }

    for (size_t i = 0; i < std::size(SYMBOLS); ++i) {
        draw_symbol(SYMBOLS[i], bits + places[i].y * locked.Pitch + places[i].x * 4, locked.Pitch);
    }

    texture->lpVtbl->UnlockRect(texture, 0);

    // Never handed to the texture administration of the game, only used for drawing.
    std::memcpy(static_cast<void *>(&g_texture), static_cast<const void *>(original.field_24), sizeof(g_texture));
    g_texture.DXTexture = texture;
    g_texture.m_width = ATLAS;
    g_texture.m_height = ATLAS_HEIGHT;
    g_texture.m_numLevel = 1;

    build_font(g_fonts[0], original, &symbol::dualsense, places);
    build_font(g_fonts[1], original, &symbol::dualshock4, places);
    build_font(g_fonts[2], original, &symbol::xbox, places);
    build_font(g_fonts[3], original, &symbol::nintendo, places);
    build_font(g_fonts[4], original, &symbol::nintendo_labels, places);
    return true;
}

}  // namespace

nglFont *prompt_font(pad_style style, nglFont *original)
{
    if (style == pad_style::keyboard || g_failed) {
        return nullptr;
    }

    if (!g_ready) {
        if (g_Direct3DDevice == nullptr || original == nullptr || original->field_24 == nullptr ||
            original->field_24->DXTexture == nullptr || original->GlyphInfo == nullptr || original->field_4C == nullptr) {
            return nullptr;
        }

        g_ready = build(*original);
        g_failed = !g_ready;
        if (g_failed) {
            return nullptr;
        }
    }

    const bool labels = style == pad_style::nintendo && gamepad_nintendo_labels();
    return &g_fonts[static_cast<int>(style) - 1 + (labels ? 1 : 0)].font;
}
