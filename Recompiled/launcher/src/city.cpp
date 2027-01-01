// Format and movement: src/modern/menu_city.cpp

#include "city.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <random>
#include <thread>
#include <vector>

namespace city {

namespace {

namespace fs = std::filesystem;

struct header {
    uint32_t magic;
    float width, height, focus_x, focus_y, drift, push;
    uint32_t sky, layers, lights;
};
struct layer_header {
    uint32_t format, width, height, levels, bytes;
    float x0, y0, x1, y1;
    uint32_t columns, rows;
};
struct light {
    uint32_t layer;
    float x0, y0, x1, y1, nearness;
    uint32_t dark, glow;
};
struct layer {
    layer_header head{};
    std::vector<float> nearness;
    std::vector<uint8_t> filled;
    std::vector<uint32_t> pixels;
    int width = 0, height = 0;
    SDL_Texture *texture = nullptr;
};

header g_head{};
std::vector<layer> g_layers;
std::vector<light> g_lights;
std::atomic<int> g_state{0};  // 1 = loading, 2 = read, 3 = textures are there, 4 = none
std::thread g_thread;
double g_since = -1;

// BC1 and BC3, one level
void decode(const uint8_t *from, bool with_alpha, uint32_t width, uint32_t height, std::vector<uint32_t> &out)
{
    out.assign(static_cast<size_t>(width) * height, 0);
    for (uint32_t by = 0; by < height; by += 4) {
        for (uint32_t bx = 0; bx < width; bx += 4) {
            uint8_t alpha[8]{255, 255, 255, 255, 255, 255, 255, 255};
            uint64_t alpha_bits = 0;
            if (with_alpha) {
                const int a = from[0];
                const int b = from[1];
                alpha[0] = static_cast<uint8_t>(a);
                alpha[1] = static_cast<uint8_t>(b);
                for (int i = 1; i < (a > b ? 7 : 5); ++i) {
                    alpha[i + 1] = static_cast<uint8_t>(a > b ? ((7 - i) * a + i * b) / 7 : ((5 - i) * a + i * b) / 5);
                }
                if (a <= b) {
                    alpha[6] = 0;
                    alpha[7] = 255;
                }
                std::memcpy(&alpha_bits, from + 2, 6);
                from += 8;
            }
            uint16_t c0 = 0;
            uint16_t c1 = 0;
            uint32_t bits = 0;
            std::memcpy(&c0, from, 2);
            std::memcpy(&c1, from + 2, 2);
            std::memcpy(&bits, from + 4, 4);
            from += 8;
            int rgb[4][3];
            for (int k = 0; k < 2; ++k) {
                const int c = k == 0 ? c0 : c1;
                rgb[k][0] = (c >> 11) * 255 / 31;
                rgb[k][1] = (c >> 5 & 63) * 255 / 63;
                rgb[k][2] = (c & 31) * 255 / 31;
            }
            for (int i = 0; i < 3; ++i) {
                const bool four = with_alpha || c0 > c1;
                rgb[2][i] = four ? (2 * rgb[0][i] + rgb[1][i]) / 3 : (rgb[0][i] + rgb[1][i]) / 2;
                rgb[3][i] = four ? (rgb[0][i] + 2 * rgb[1][i]) / 3 : 0;
            }
            for (uint32_t y = 0; y < 4; ++y) {
                for (uint32_t x = 0; x < 4; ++x) {
                    const uint32_t n = y * 4 + x;
                    if (bx + x < width && by + y < height) {
                        const auto &c = rgb[bits >> (2 * n) & 3];
                        const uint32_t a = with_alpha ? alpha[alpha_bits >> (3 * n) & 7] : 255;
                        out[(by + y) * static_cast<size_t>(width) + bx + x] =
                            a << 24 | static_cast<uint32_t>(c[0]) << 16 | static_cast<uint32_t>(c[1]) << 8 | static_cast<uint32_t>(c[2]);
                    }
                }
            }
        }
    }
}

bool read(const fs::path &path)
{
    std::ifstream file(path, std::ios::binary);
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), {});
    size_t at = 0;
    const auto get = [&](void *to, size_t size) {
        if (data.size() - at < size) {
            return false;
        }
        std::memcpy(to, data.data() + at, size);
        at += size;
        return true;
    };
    if (!get(&g_head, sizeof(g_head)) || g_head.magic != 0x31434D55 || g_head.layers == 0 || g_head.layers > 8 || g_head.lights > 1000) {
        return false;
    }
    g_layers.resize(g_head.layers);
    for (auto &l : g_layers) {
        auto &h = l.head;
        if (!get(&h, sizeof(h)) || h.width == 0 || h.height == 0 || h.width > 8192 || h.height > 8192 || h.columns == 0 || h.rows == 0 || h.columns > 200 ||
            h.rows > 200 || h.levels == 0) {
            return false;
        }
        l.nearness.resize(static_cast<size_t>(h.columns + 1) * (h.rows + 1));
        l.filled.resize(static_cast<size_t>(h.columns) * h.rows);
        if (!get(l.nearness.data(), l.nearness.size() * 4) || !get(l.filled.data(), l.filled.size()) || data.size() - at < h.bytes) {
            return false;
        }
        const bool alpha = h.format == 0x35545844;  // DXT5
        const auto bytes = [&](uint32_t level) {
            return static_cast<size_t>((std::max(h.width >> level, 1u) + 3) / 4) * ((std::max(h.height >> level, 1u) + 3) / 4) * (alpha ? 16 : 8);
        };
        const uint32_t level = h.width > 2600 && h.levels > 1 ? 1 : 0;
        const size_t skip = level == 1 ? bytes(0) : 0;
        if (skip + bytes(level) > h.bytes) {
            return false;
        }
        l.width = static_cast<int>(h.width >> level);
        l.height = static_cast<int>(h.height >> level);
        decode(data.data() + at + skip, alpha, h.width >> level, h.height >> level, l.pixels);
        at += h.bytes;
    }
    g_lights.resize(g_head.lights);
    return g_lights.empty() || get(g_lights.data(), g_lights.size() * sizeof(light));
}

fs::path choose(const std::string &mods)
{
    const auto now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    const int hour = local.tm_hour;
    const std::string time = hour >= 8 && hour < 17 ? "day" : (hour >= 17 && hour < 20) || hour == 7 ? "evening" : "night";
    std::vector<fs::path> right;
    std::vector<fs::path> others;
    std::error_code e;
    const auto look = [&](const fs::path &folder) {
        for (const auto &file : fs::directory_iterator(folder, e)) {
            const auto name = file.path().filename().u8string();
            const std::string plain(name.begin(), name.end());
            if (plain.rfind("city_", 0) == 0 && file.path().extension() == ".umc") {
                (plain.rfind("city_" + time, 0) == 0 ? right : others).push_back(file.path());
            }
        }
    };
    const fs::path root{std::u8string(mods.begin(), mods.end())};
    look(root / "menu");
    for (const auto &mod : fs::directory_iterator(root, e)) {
        if (mod.is_directory(e)) {
            look(mod.path() / "menu");
        }
    }
    const auto &list = right.empty() ? others : right;
    std::random_device random;
    return list.empty() ? fs::path{} : list[random() % list.size()];
}

float wave(double now, double seconds, double start)
{
    return static_cast<float>(std::sin(std::fmod(now, seconds) / seconds * 6.283185307179586 + start));
}

float chance(uint32_t n)
{
    n = (n ^ (n >> 15)) * 2246822519u;
    n = (n ^ (n >> 13)) * 3266489917u;
    return static_cast<float>((n ^ (n >> 16)) & 0xFFFF) / 65535.0f;
}

}  // namespace

void load(const std::string &mods)
{
    g_state = 1;
    g_thread = std::thread([mods] {
        const auto path = choose(mods);
        g_state = !path.empty() && read(path) ? 2 : 4;
    });
}

bool is_ready() { return g_state == 3 || g_state == 4; }

void unload()
{
    if (g_thread.joinable()) {
        g_thread.join();
    }
    for (auto &l : g_layers) {
        SDL_DestroyTexture(l.texture);
    }
    g_layers.clear();
}

void draw(ui::canvas &c, double now)
{
    if (g_state == 2) {
        for (auto &l : g_layers) {
            l.texture = SDL_CreateTexture(c.renderer(), SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, l.width, l.height);
            SDL_SetTextureBlendMode(l.texture, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(l.texture, SDL_SCALEMODE_LINEAR);
            SDL_UpdateTexture(l.texture, nullptr, l.pixels.data(), l.width * 4);
            std::vector<uint32_t>{}.swap(l.pixels);
        }
        g_since = now;
        g_state = 3;
    }
    if (g_state != 3) {
        return;
    }
    const auto &h = g_head;
    constexpr float SPARE = 1.055f;
    const float scale = std::max(c.width / h.width, 1080 / h.height) * SPARE;
    const float x = c.width / 2 + std::max(h.width * scale / SPARE - c.width, 0.0f) * (0.5f - h.focus_x);
    const float y = 540 + std::max(h.height * scale / SPARE - 1080, 0.0f) * (0.5f - h.focus_y);
    const float side = h.drift * (0.8f * wave(now, 53, 0) + 0.2f * wave(now, 19, 1));
    const float up = h.drift * 0.35f * wave(now, 37, 2);
    const float forward = h.push * (0.5f + 0.5f * wave(now, 71, -1.3));
    const auto place = [&](float px, float py, float near_by) {
        const float grow = scale / (1.0f - forward * near_by);
        return ui::point{x + (px - h.width / 2) * grow + side * near_by * scale, y + (py - h.height / 2) * grow + up * near_by * scale};
    };
    c.box(0, 0, c.width, 1080, 0, h.sky | 0xFF000000);
    for (uint32_t i = 0; i < g_layers.size(); ++i) {
        const auto &l = g_layers[i];
        const float slide = i == 0 ? h.width * 0.012f * wave(now, 240, 0) : 0;
        const auto &lh = l.head;
        const auto columns = static_cast<float>(lh.columns);
        const auto rows = static_cast<float>(lh.rows);
        std::vector<SDL_Vertex> v;
        std::vector<int> order;
        for (uint32_t gy = 0; gy <= lh.rows; ++gy) {
            for (uint32_t gx = 0; gx <= lh.columns; ++gx) {
                const float tx = static_cast<float>(gx) / columns;
                const float ty = static_cast<float>(gy) / rows;
                const auto p = place(lh.x0 + (lh.x1 - lh.x0) * tx + slide, lh.y0 + (lh.y1 - lh.y0) * ty, l.nearness[gy * (lh.columns + 1) + gx]);
                v.push_back({{p.x * c.scale, p.y * c.scale}, {1, 1, 1, 1}, {tx, ty}});
            }
        }
        for (uint32_t gy = 0; gy < lh.rows; ++gy) {
            for (uint32_t gx = 0; gx < lh.columns; ++gx) {
                if (l.filled[gy * lh.columns + gx] != 0) {
                    const int a = static_cast<int>(gy * (lh.columns + 1) + gx);
                    const int b = a + static_cast<int>(lh.columns) + 1;
                    order.insert(order.end(), {a, a + 1, b, b, a + 1, b + 1});
                }
            }
        }
        SDL_RenderGeometry(c.renderer(), l.texture, v.data(), static_cast<int>(v.size()), order.data(), static_cast<int>(order.size()));
        for (uint32_t k = 0; k < g_lights.size(); ++k) {
            const auto &w = g_lights[k];
            if (w.layer != i || w.dark == 0) {
                continue;
            }
            const double period = 24.0 + 50.0 * static_cast<double>(chance(k + 5000u));
            const double t = std::fmod(now + period * static_cast<double>(chance(k + 9000u)), period);
            const auto off = static_cast<float>(std::min(t / 0.25, (period * 0.3 - t) / 0.25));
            if (off > 0) {
                const auto a = place(w.x0, w.y0, w.nearness);
                const auto b = place(w.x1, w.y1, w.nearness);
                c.box(a.x, a.y, b.x - a.x, b.y - a.y, 0, ui::with_alpha(w.dark | 0xFF000000, std::min(off, 1.0f)));
            }
        }
    }
    if (const auto age = static_cast<float>(now - g_since); age < 0.5f) {
        c.box(0, 0, c.width, 1080, 0, ui::with_alpha(ui::NIGHT, 1 - age * 2));
    }
}

}  // namespace city
