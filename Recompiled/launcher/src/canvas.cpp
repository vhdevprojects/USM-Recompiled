#include "canvas.h"

#include "platform.h"

#include <algorithm>
#include <cmath>

namespace ui {

namespace {

SDL_FColor color_of(uint32_t c)
{
    return {static_cast<float>(c >> 16 & 255) / 255, static_cast<float>(c >> 8 & 255) / 255, static_cast<float>(c & 255) / 255, static_cast<float>(c >> 24) / 255};
}

uint32_t next_letter(const std::string &text, size_t &at)
{
    const auto byte = [&](size_t i) { return i < text.size() ? static_cast<uint32_t>(static_cast<unsigned char>(text[i])) : 0u; };
    const uint32_t c = byte(at++);
    if (c < 0x80) {
        return c;
    }
    if (c < 0xE0) {
        return (c & 0x1F) << 6 | (byte(at++) & 0x3F);
    }
    if (c < 0xF0) {
        const uint32_t v = (c & 0x0F) << 12 | (byte(at) & 0x3F) << 6 | (byte(at + 1) & 0x3F);
        at += 2;
        return v;
    }
    at += 3;
    return '?';
}

}  // namespace

uint32_t with_alpha(uint32_t color, float alpha)
{
    return (color & 0xFFFFFF) | static_cast<uint32_t>(std::clamp(alpha, 0.0f, 1.0f) * static_cast<float>(color >> 24)) << 24;
}

canvas::~canvas()
{
    for (auto &[key, a] : m_atlases) {
        SDL_DestroyTexture(a.texture);
    }
    SDL_DestroyTexture(m_target);
}

bool canvas::begin()
{
    int w = 0;
    int h = 0;
    SDL_GetCurrentRenderOutputSize(m_renderer, &w, &h);
    if (w < 16 || h < 16) {
        return false;
    }
    const int times = h <= 1600 ? 2 : 1;
    if (m_target == nullptr || w * times != m_width || h * times != m_height) {
        m_width = w * times;
        m_height = h * times;
        SDL_DestroyTexture(m_target);
        m_target = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, m_width, m_height);
        SDL_SetTextureScaleMode(m_target, SDL_SCALEMODE_LINEAR);
        for (auto &[key, a] : m_atlases) {
            SDL_DestroyTexture(a.texture);
        }
        m_atlases.clear();
    }
    scale = static_cast<float>(m_height) / 1080;
    width = static_cast<float>(m_width) / scale;
    SDL_SetRenderTarget(m_renderer, m_target);
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(m_renderer, 0x16, 0x13, 0x2B, 255);
    SDL_RenderClear(m_renderer);
    return true;
}

void canvas::end()
{
    SDL_SetRenderTarget(m_renderer, nullptr);
    SDL_RenderTexture(m_renderer, m_target, nullptr, nullptr);
}

void canvas::quad(const point (&p)[4], uint32_t a, uint32_t b, uint32_t c, uint32_t d, SDL_Texture *texture, const SDL_FRect *part)
{
    const SDL_FRect whole{0, 0, 1, 1};
    const auto &r = part != nullptr ? *part : whole;
    SDL_Vertex v[4] = {{{p[0].x * scale, p[0].y * scale}, color_of(a), {r.x, r.y}},
                       {{p[1].x * scale, p[1].y * scale}, color_of(b), {r.x + r.w, r.y}},
                       {{p[2].x * scale, p[2].y * scale}, color_of(c), {r.x, r.y + r.h}},
                       {{p[3].x * scale, p[3].y * scale}, color_of(d), {r.x + r.w, r.y + r.h}}};
    constexpr int ORDER[] = {0, 1, 2, 2, 1, 3};
    SDL_RenderGeometry(m_renderer, texture, v, 4, ORDER, 6);
}

void canvas::box(float x, float y, float w, float h, float slant, uint32_t color)
{
    // x is the left end of the lower edge, as in ui_canvas
    const float s = h * slant;
    quad({{x + s, y}, {x + s + w, y}, {x, y + h}, {x + w, y + h}}, color, color, color, color);
}

void canvas::dots(float x, float y, float w, float h, float slant, uint32_t color, float cell)
{
    std::vector<SDL_Vertex> v;
    std::vector<int> order;
    const auto c = color_of(color);
    int row = 0;
    for (float cy = y + cell * 0.5f; cy < y + h; cy += cell * 0.5f, ++row) {
        const float left = x + (y + h - cy) * slant;
        for (float cx = left + (row % 2 != 0 ? cell * 0.5f : 0); cx < left + w; cx += cell) {
            const float r = cell * 0.36f * std::clamp((cx - left) / w * 1.25f - 0.1f, 0.0f, 1.0f);
            if (r * scale < 0.6f || cy - r < y || cy + r > y + h || cx + r > left + w) {
                continue;
            }
            const int first = static_cast<int>(v.size());
            for (int i = 0; i < 8; ++i) {
                const float a = static_cast<float>(i) * 0.7854f + 0.39f;
                v.push_back({{(cx + std::cos(a) * r) * scale, (cy + std::sin(a) * r) * scale}, c, {0, 0}});
            }
            for (int i = 1; i < 7; ++i) {
                order.insert(order.end(), {first, first + i, first + i + 1});
            }
        }
    }
    if (!v.empty()) {
        SDL_RenderGeometry(m_renderer, nullptr, v.data(), static_cast<int>(v.size()), order.data(), static_cast<int>(order.size()));
    }
}

void canvas::panel(float x, float y, float w, float h, float slant, uint32_t color)
{
    box(x - 5 - 5 * slant, y - 5, w + 10, h + 10, slant, INK);
    box(x, y, w, h, slant, color);
}

void canvas::line(point a, point b, float thickness, uint32_t color)
{
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float l = std::max(std::sqrt(dx * dx + dy * dy), 0.001f);
    const float nx = -dy / l * thickness / 2;
    const float ny = dx / l * thickness / 2;
    quad({{a.x + nx, a.y + ny}, {b.x + nx, b.y + ny}, {a.x - nx, a.y - ny}, {b.x - nx, b.y - ny}}, color, color, color, color);
}

void canvas::disc(point middle, float radius, uint32_t inside, uint32_t border)
{
    for (const auto &[r, c] : {std::pair{radius, border}, std::pair{radius - 2.5f, inside}}) {
        std::vector<SDL_Vertex> v{{{middle.x * scale, middle.y * scale}, color_of(c), {0, 0}}};
        std::vector<int> order;
        constexpr int N = 32;
        for (int i = 0; i < N; ++i) {
            const float a = static_cast<float>(i) * 6.2831853f / N;
            v.push_back({{(middle.x + std::cos(a) * r) * scale, (middle.y + std::sin(a) * r) * scale}, color_of(c), {0, 0}});
            order.insert(order.end(), {0, i + 1, (i + 1) % N + 1});
        }
        SDL_RenderGeometry(m_renderer, nullptr, v.data(), static_cast<int>(v.size()), order.data(), static_cast<int>(order.size()));
    }
}

const canvas::cell *canvas::find(bool narrow, int pixels, uint32_t letter, SDL_Texture *&texture)
{
    constexpr int SIZE = 1024;
    auto &a = m_atlases[pixels * 2 + (narrow ? 1 : 0)];
    if (a.texture == nullptr) {
        a.texture = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, SIZE, SIZE);
        SDL_SetTextureBlendMode(a.texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(a.texture, SDL_SCALEMODE_LINEAR);
        const std::vector<uint32_t> empty(SIZE * SIZE, 0x00FFFFFF);
        SDL_UpdateTexture(a.texture, nullptr, empty.data(), SIZE * 4);
    }
    texture = a.texture;
    if (const auto it = a.cells.find(letter); it != a.cells.end()) {
        return &it->second;
    }
    platform::glyph g;
    if (!platform::draw_glyph(narrow, pixels, letter, g)) {
        return nullptr;
    }
    if (a.x + g.width + 2 > SIZE) {
        a.x = 1;
        a.y += a.row + 2;
        a.row = 0;
    }
    if (a.y + g.height + 2 > SIZE) {
        return nullptr;
    }
    if (g.width > 0) {
        std::vector<uint32_t> picture(g.alpha.size());
        std::transform(g.alpha.begin(), g.alpha.end(), picture.begin(), [](uint8_t v) { return static_cast<uint32_t>(v) << 24 | 0xFFFFFF; });
        const SDL_Rect to{a.x, a.y, g.width, g.height};
        SDL_UpdateTexture(a.texture, &to, picture.data(), g.width * 4);
    }
    constexpr float S = SIZE;
    const cell c{{static_cast<float>(a.x) / S, static_cast<float>(a.y) / S, static_cast<float>(g.width) / S, static_cast<float>(g.height) / S},
                 static_cast<float>(g.left), static_cast<float>(g.top), static_cast<float>(g.width), static_cast<float>(g.height), g.advance};
    a.x += g.width + 2;
    a.row = std::max(a.row, g.height);
    return &(a.cells[letter] = c);
}

float canvas::text_width(bool narrow, const std::string &text, float size)
{
    const int pixels = std::max(static_cast<int>(std::lround(size * scale)), 6);
    SDL_Texture *texture = nullptr;
    float sum = 0;
    for (size_t at = 0; at < text.size();) {
        const auto *c = find(narrow, pixels, next_letter(text, at), texture);
        sum += c != nullptr ? c->advance : 0;
    }
    return sum / scale;
}

float canvas::text(bool narrow, const std::string &text, float x, float y, float size, uint32_t color, float align, float lean)
{
    const int pixels = std::max(static_cast<int>(std::lround(size * scale)), 6);
    x -= align != 0 ? align * text_width(narrow, text, size) : 0;
    float pen = std::round(x * scale);
    const float base = std::round(y * scale);
    for (size_t at = 0; at < text.size();) {
        SDL_Texture *texture = nullptr;
        const auto *c = find(narrow, pixels, next_letter(text, at), texture);
        if (c == nullptr) {
            continue;
        }
        if (c->width > 0) {
            const float l = (pen + c->left) / scale;
            const float t = (base - c->top) / scale;
            const float w = c->width / scale;
            const float h = c->height / scale;
            const float up = c->top / scale * lean;
            const float down = (c->top - c->height) / scale * lean;
            quad({{l + up, t}, {l + w + up, t}, {l + down, t + h}, {l + w + down, t + h}}, color, color, color, color, texture, &c->part);
        }
        pen += c->advance;
    }
    return pen / scale;
}

void canvas::text_in(bool narrow, const std::string &t, float x, float y, float size, float room, uint32_t color, float align)
{
    const float w = text_width(narrow, t, size);
    text(narrow, t, x, y, w > room ? std::floor(size * room / w) : size, color, align);
}

int canvas::paragraph(const std::string &t, float x, float y, float size, float room, uint32_t color)
{
    std::string line;
    int lines = 0;
    const auto put = [&] {
        text(false, line, x, y + static_cast<float>(lines) * size * 1.4f, size, color);
        ++lines;
        line.clear();
    };
    for (size_t at = 0; at < t.size();) {
        auto end = t.find(' ', at);
        end = end == std::string::npos ? t.size() : end;
        const auto word = t.substr(at, end - at);
        if (!line.empty() && text_width(false, line + " " + word, size) > room) {
            put();
        }
        line += (line.empty() ? "" : " ") + word;
        at = end + 1;
    }
    if (!line.empty()) {
        put();
    }
    return lines;
}

void canvas::title(const std::string &t, float x, float y, float size)
{
    text(true, t, x - 4, y, size, with_alpha(CYAN, 0.9f), 0, TILT);
    text(true, t, x + 4, y + 1, size, with_alpha(MAGENTA, 0.9f), 0, TILT);
    text(true, t, x, y, size, PAPER, 0, TILT);
}

}  // namespace ui
