// See menu_city.h. The files are made by work\cel\city\build.js from pictures of the game with their distances.

#include "menu_city.h"

#include "modapi/mod_loader.h"

#include "controller_ini.h"
#include "menu_canvas.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace menu_city {

namespace {

using namespace menu_canvas;

constexpr uint32_t MAGIC = 0x31434D55;  // UMC1
constexpr double PI2 = 6.283185307179586;
constexpr double KEEP_SECONDS = 4;
constexpr DWORD MAX_BYTES = 160u << 20;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [MenuCity] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

//------------------------------------------------------------------------------------------------ file

struct file_header {
    uint32_t magic;
    float width, height;      // of the whole picture
    float focus_x, focus_y;   // 0-1, stays visible when the picture is cut to the screen
    float drift, push;        // way of the nearest things: to the side in pixels, forward as a share
    uint32_t sky;             // color below everything
    uint32_t layers, lights;
};

struct layer_header {
    uint32_t format;          // DXT1 or DXT5
    uint32_t width, height, levels, bytes;
    float x0, y0, x1, y1;     // place in the picture
    uint32_t columns, rows;   // of the grid, one point more in each direction
};

// Something that shines: a window that goes out at times, or a sign that pulses
struct light {
    uint32_t layer;
    float x0, y0, x1, y1;
    float nearness;
    uint32_t dark;            // color of the window without light, 0 = sign
    uint32_t glow;
};

struct layer {
    layer_header head{};
    std::vector<float> nearness;  // 0 = endless, 1 = the nearest thing. Per point of the grid
    std::vector<uint8_t> filled;  // per cell
    std::vector<uint8_t> data;
    IDirect3DTexture9 *texture = nullptr;
};

struct city {
    file_header head{};
    std::vector<layer> layers;
    std::vector<light> lights;
};

class reader {
public:
    explicit reader(const std::vector<uint8_t> &data) : m_data(data) {}

    template <typename T>
    bool get(T *to, size_t count = 1)
    {
        const size_t bytes = count * sizeof(T);
        if (m_data.size() - m_at < bytes) {
            return false;
        }

        std::memcpy(static_cast<void *>(to), m_data.data() + m_at, bytes);
        m_at += bytes;
        return true;
    }

private:
    const std::vector<uint8_t> &m_data;
    size_t m_at = 0;
};

bool read_whole_file(const std::string &path, std::vector<uint8_t> &data)
{
    const HANDLE file =
        CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    const DWORD size = GetFileSize(file, nullptr);
    DWORD done = 0;
    bool ok = size > sizeof(file_header) && size < MAX_BYTES;
    if (ok) {
        data.resize(size);
        ok = ReadFile(file, data.data(), size, &done, nullptr) != 0 && done == size;
    }
    CloseHandle(file);
    return ok;
}

size_t level_bytes(const layer_header &h, uint32_t level)
{
    const size_t w = (std::max(h.width >> level, 1u) + 3) / 4;
    const size_t rows = (std::max(h.height >> level, 1u) + 3) / 4;
    return w * rows * (h.format == D3DFMT_DXT1 ? 8 : 16);
}

bool parse(const std::vector<uint8_t> &data, city &c)
{
    reader r{data};
    auto &head = c.head;
    if (!r.get(&head) || head.magic != MAGIC || head.layers == 0 || head.layers > 8 || head.lights > 1000 ||
        !(head.width > 16) || !(head.height > 16)) {
        return false;
    }

    c.layers.resize(head.layers);
    for (auto &l : c.layers) {
        auto &h = l.head;
        if (!r.get(&h) || (h.format != D3DFMT_DXT1 && h.format != D3DFMT_DXT5) || h.width == 0 || h.height == 0 ||
            h.width > 8192 || h.height > 8192 || h.levels == 0 || h.levels > 14 || h.columns == 0 || h.rows == 0 ||
            h.columns > 200 || h.rows > 200) {
            return false;
        }

        size_t bytes = 0;
        for (uint32_t i = 0; i < h.levels; ++i) {
            bytes += level_bytes(h, i);
        }
        if (bytes != h.bytes || bytes > data.size()) {
            return false;
        }

        l.nearness.resize((h.columns + 1) * (h.rows + 1));
        l.filled.resize(h.columns * h.rows);
        l.data.resize(bytes);
        if (!r.get(l.nearness.data(), l.nearness.size()) || !r.get(l.filled.data(), l.filled.size()) ||
            !r.get(l.data.data(), bytes)) {
            return false;
        }
    }

    c.lights.resize(head.lights);
    return head.lights == 0 || r.get(c.lights.data(), c.lights.size());
}

//---------------------------------------------------------------------------------------------- choice

std::string text_of_setting(const char *key, const char *otherwise)
{
    return modern_ini::get_string("Menu", key, otherwise);
}

std::vector<std::string> files_for(const std::string &time)
{
    std::vector<std::string> found;
    for (const auto &folder : mod_loader::folders("menu")) {
        WIN32_FIND_DATAA entry{};
        const HANDLE search = FindFirstFileA((folder + "city_" + time + "*.umc").c_str(), &entry);
        if (search != INVALID_HANDLE_VALUE) {
            do {
                found.push_back(folder + entry.cFileName);
            } while (FindNextFileA(search, &entry) != 0);
            FindClose(search);
        }
    }
    return found;
}

// Several pictures for the same time take turns by chance.
std::string choose_file()
{
    std::string time = text_of_setting("CityTime", "auto");
    if (time != "day" && time != "evening" && time != "night") {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        time = now.wHour >= 8 && now.wHour < 17 ? "day" : (now.wHour >= 17 && now.wHour < 20) || now.wHour == 7 ? "evening" : "night";
    }

    static std::mt19937 s_random{GetTickCount()};
    for (const auto &wanted : {time, std::string{"night"}, std::string{"evening"}, std::string{"day"}}) {
        const auto files = files_for(wanted);
        if (!files.empty()) {
            return files[s_random() % files.size()];
        }
    }
    return {};
}

//--------------------------------------------------------------------------------------------- loading

enum class phase { idle, loading, loaded, ready, failed };

struct state_t {
    std::atomic<phase> now{phase::idle};
    std::string path;
    city *picture = nullptr;  // belongs to the thread while loading
    IDirect3DDevice9 *device = nullptr;
    DWORD last_draw = 0;
    double shown_since = 0;
};

// Never destroyed: the device may be gone when the process ends.
state_t &state()
{
    static auto *instance = new state_t{};
    return *instance;
}

void forget()
{
    auto &s = state();
    if (s.picture != nullptr) {
        for (auto &l : s.picture->layers) {
            if (l.texture != nullptr) {
                IDirect3DTexture9_Release(l.texture);
            }
        }
        delete s.picture;
        s.picture = nullptr;
    }
    s.device = nullptr;
    s.now = phase::idle;
}

DWORD WINAPI load_thread(void *)
{
    auto &s = state();
    std::vector<uint8_t> data;
    auto *c = new city{};
    const bool ok = read_whole_file(s.path, data) && parse(data, *c);
    if (!ok) {
        log_line("%s cannot be read, the drawn city is shown", s.path.c_str());
        delete c;
        c = nullptr;
    }
    s.picture = c;
    s.now = ok ? phase::loaded : phase::failed;
    return 0;
}

bool create_texture(IDirect3DDevice9 *device, layer &l)
{
    const auto &h = l.head;
    if (FAILED(IDirect3DDevice9_CreateTexture(device, h.width, h.height, h.levels, 0, static_cast<D3DFORMAT>(h.format),
                                              D3DPOOL_MANAGED, &l.texture, nullptr))) {
        l.texture = nullptr;
        return false;
    }

    const auto *from = l.data.data();
    for (uint32_t level = 0; level < h.levels; ++level) {
        D3DLOCKED_RECT locked{};
        if (FAILED(IDirect3DTexture9_LockRect(l.texture, level, &locked, nullptr, 0))) {
            return false;
        }

        const size_t rows = (std::max(h.height >> level, 1u) + 3) / 4;
        const size_t line = level_bytes(h, level) / rows;
        for (size_t y = 0; y < rows; ++y, from += line) {
            std::memcpy(static_cast<uint8_t *>(locked.pBits) + y * static_cast<size_t>(locked.Pitch), from, line);
        }
        IDirect3DTexture9_UnlockRect(l.texture, level);
    }

    std::vector<uint8_t>{}.swap(l.data);
    return true;
}

// True: the picture can be drawn. waiting: it will come in a moment.
bool provide(bool &waiting)
{
    auto &s = state();
    waiting = false;
    if (s.now == phase::ready && s.device != device()) {
        forget();
    }

    switch (s.now) {
    case phase::idle: {
        static const bool s_wanted = modern_ini::get_int("Menu", "City", 1) != 0;
        s.path = s_wanted ? choose_file() : std::string{};
        if (s.path.empty()) {
            s.now = phase::failed;
            return false;
        }
        s.now = phase::loading;
        const HANDLE thread = CreateThread(nullptr, 0, load_thread, nullptr, 0, nullptr);
        if (thread == nullptr) {
            s.now = phase::failed;
            return false;
        }
        CloseHandle(thread);
        waiting = true;
        return false;
    }
    case phase::loading: waiting = true; return false;
    case phase::loaded: {
        for (auto &l : s.picture->layers) {
            if (!create_texture(device(), l)) {
                log_line("no memory for %s, the drawn city is shown", s.path.c_str());
                forget();
                s.now = phase::failed;
                return false;
            }
        }
        s.device = device();
        s.shown_since = -1;
        s.now = phase::ready;
        log_line("%s: %u layers, %u lights", s.path.substr(s.path.find_last_of('\\') + 1).c_str(), s.picture->head.layers,
                 s.picture->head.lights);
        return true;
    }
    case phase::ready: return true;
    case phase::failed: break;
    }
    return false;
}

//--------------------------------------------------------------------------------------------- drawing

struct view {
    float scale;        // screen per picture pixel
    float x, y;         // screen position of the middle of the picture
    float middle_x, middle_y;
    float side, up, forward;

    point place(float px, float py, float nearness) const
    {
        const float grow = scale / (1.0f - forward * nearness);
        return {x + (px - middle_x) * grow + side * nearness * scale, y + (py - middle_y) * grow + up * nearness * scale};
    }
};

float wave(double now, double seconds, double start)
{
    return static_cast<float>(std::sin(std::fmod(now, seconds) / seconds * PI2 + start));
}

view look(const file_header &h, float width, float height, double now, bool motion)
{
    constexpr float SPARE = 1.055f;  // the drift must not show the border
    view v{};
    v.scale = std::max(width / h.width, height / h.height) * SPARE;
    v.middle_x = h.width * 0.5f;
    v.middle_y = h.height * 0.5f;
    const float room_x = std::max(h.width * v.scale / SPARE - width, 0.0f);
    const float room_y = std::max(h.height * v.scale / SPARE - height, 0.0f);
    v.x = width * 0.5f + room_x * (0.5f - h.focus_x);
    v.y = height * 0.5f + room_y * (0.5f - h.focus_y);
    if (motion) {
        v.side = h.drift * (0.8f * wave(now, 53, 0) + 0.2f * wave(now, 19, 1));
        v.up = h.drift * 0.35f * wave(now, 37, 2);
        v.forward = h.push * (0.5f + 0.5f * wave(now, 71, -1.3));
    }
    return v;
}

// Between 0 and 1, the same for the same number
float chance(uint32_t number)
{
    number = (number ^ (number >> 15)) * 2246822519u;
    number = (number ^ (number >> 13)) * 3266489917u;
    return static_cast<float>((number ^ (number >> 16)) & 0xFFFF) / 65535.0f;
}

void draw_light(const light &l, uint32_t number, const view &v, double now)
{
    const auto a = v.place(l.x0, l.y0, l.nearness);
    const auto b = v.place(l.x1, l.y1, l.nearness);
    if (l.dark == 0) {
        // A sign breathes and flickers now and then.
        const double seconds = 3.0 + 4.0 * static_cast<double>(chance(number));
        float strength = 0.5f + 0.5f * wave(now, seconds, static_cast<double>(number));
        const auto tick = static_cast<uint32_t>(std::fmod(now * 14.0, 1.0e6));
        if (chance(number * 977u + tick / 90u) > 0.93f && tick % 90u < 9u && chance(tick) > 0.5f) {
            strength = 0.0f;
        }
        const float radius = std::max(b.x - a.x, b.y - a.y) * 0.75f;
        for (int i = 1; i <= 4; ++i) {
            dot(nullptr, (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, radius * static_cast<float>(i) * 0.4f,
                fade(l.glow, 0.045f * strength));
        }
        return;
    }

    // Every window has its own rhythm: mostly on, off for some while
    const double period = 24.0 + 50.0 * static_cast<double>(chance(number + 5000u));
    const double t = std::fmod(now + period * static_cast<double>(chance(number + 9000u)), period);
    const auto off = static_cast<float>(std::min(t / 0.25, (period * 0.3 - t) / 0.25));
    if (off > 0.0f) {
        rectangle(nullptr, a.x, a.y, b.x, b.y, fade(l.dark, std::min(off, 1.0f)));
    }
}

void draw_layer(const layer &l, const view &v, float slide, color c)
{
    const auto &h = l.head;
    const uint32_t points = h.columns + 1;
    std::vector<point> places(l.nearness.size());
    for (uint32_t y = 0; y <= h.rows; ++y) {
        const float ty = static_cast<float>(y) / static_cast<float>(h.rows);
        for (uint32_t x = 0; x < points; ++x) {
            const float tx = static_cast<float>(x) / static_cast<float>(h.columns);
            const size_t i = y * points + x;
            places[i] = v.place(h.x0 + (h.x1 - h.x0) * tx + slide, h.y0 + (h.y1 - h.y0) * ty, l.nearness[i]);
        }
    }

    for (uint32_t y = 0; y < h.rows; ++y) {
        for (uint32_t x = 0; x < h.columns; ++x) {
            if (l.filled[y * h.columns + x] == 0) {
                continue;
            }
            const float u0 = static_cast<float>(x) / static_cast<float>(h.columns);
            const float u1 = static_cast<float>(x + 1) / static_cast<float>(h.columns);
            const float v0 = static_cast<float>(y) / static_cast<float>(h.rows);
            const float v1 = static_cast<float>(y + 1) / static_cast<float>(h.rows);
            const auto *p = &places[y * points + x];
            const vertex corners[4]{{p[0].x, p[0].y, 0, c, u0, v0},
                                    {p[1].x, p[1].y, 0, c, u1, v0},
                                    {p[points].x, p[points].y, 0, c, u0, v1},
                                    {p[points + 1].x, p[points + 1].y, 0, c, u1, v1}};
            textured(l.texture, corners);
        }
    }
}

}  // namespace

bool draw(float width, float height, double now, bool motion)
{
    auto &s = state();
    s.last_draw = GetTickCount();
    bool waiting = false;
    const bool ready = provide(waiting);
    if (!ready && !waiting) {
        return false;
    }

    constexpr color NIGHT = 0xFF16132B;
    if (waiting) {
        rectangle(nullptr, 0, 0, width, height, NIGHT);
        return true;
    }

    if (s.shown_since < 0) {
        s.shown_since = now;
    }

    const auto &c = *s.picture;
    const auto v = look(c.head, width, height, now, motion);
    rectangle(nullptr, 0, 0, width, height, c.head.sky | 0xFF000000);
    for (uint32_t i = 0; i < c.head.layers; ++i) {
        // The sky is the first layer. Its clouds move on their own.
        const float slide = i == 0 && motion ? c.head.width * 0.012f * wave(now, 240, 0) : 0.0f;
        draw_layer(c.layers[i], v, slide, 0xFFFFFFFF);
        for (uint32_t k = 0; motion && k < c.head.lights; ++k) {
            if (c.lights[k].layer == i) {
                draw_light(c.lights[k], k, v, now);
            }
        }
    }

    // Comes out of the dark
    const auto age = static_cast<float>(now - s.shown_since);
    if (age < 0.5f) {
        rectangle(nullptr, 0, 0, width, height, fade(NIGHT, 1.0f - age * 2.0f));
    }
    return true;
}

void idle()
{
    auto &s = state();
    if ((s.now == phase::ready || s.now == phase::loaded || s.now == phase::failed) &&
        GetTickCount() - s.last_draw > static_cast<DWORD>(KEEP_SECONDS * 1000)) {
        forget();
    }
}

}  // namespace menu_city
