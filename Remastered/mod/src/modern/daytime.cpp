// Day, night, sunset and rain pass into each other.
//
// The original has one integer for the time of day (0x0091E000, set by 0x00408790) and reads all its tables with it.
// Tables with numbers: the weighted mean goes into all four entries, so it does not matter which one is read.
// Things that exist only four times are handled one by one:
//   sky           drawn once for every look with a share, each one over a copy of the picture so far
//   light ramps   256x1 textures, mixed on the CPU
//   lit windows   every set of textures switches at its own moment
//   the rest      switches with the strongest look
//
// The clock runs in free roaming only. Scripts and cut scenes set their look as before; while a mission runs, it stays.

#include "daytime.h"

#include "modapi/mod_events.h"

#include "controller_ini.h"
#include "func_wrapper.h"
#include "utility.h"
#include "web_style.h"
#include "variable.h"
#include "settings_reload.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using weights_t = std::array<float, 4>;

enum { DAY, NIGHT, RAIN, SUNSET };

struct config_t {
    float cycle_minutes = 40;
    float time_scale = 1;
    float start_hour = -1;
    bool weather = true;
    float dry_minutes = 16;
    float rain_minutes = 5;
    float rain_fade = 90;
    float rain_darkness = 0.85f;
    float streaks = 1;
    bool sky_fade = true;
    int key = 0;
    bool log = false;
    std::vector<std::string> running_scripts;
};

config_t g_cfg;
bool g_installed = false;

// Clock of free roaming
double g_hour = 10;
float g_rain = 0;
bool g_raining = false;
double g_weather_left = 600;  // seconds until the weather changes
unsigned g_level_starts = 0;
bool g_first_choice = false;  // a level has loaded, its weather is still that of the level file

// What is shown
weights_t g_shown{1, 0, 0, 0};
weights_t g_applied{-1, 0, 0, 0};
weights_t g_from{};
float g_glide = 0;  // seconds left of the way from g_from to the clock
int g_level = 0;
int g_free_level = 0;    // look of free roaming, the scripts of the city know it as well
bool g_known = false;    // the city has told its time since the level was loaded
bool g_was_frozen = false;
bool g_forced = false;    // mission or cut scene has set its own look
bool g_viewer = false;   // figures in the menu: always day
daytime::state g_state{10, 0, 0, {1, 0, 0, 0}, 0, false};
std::mt19937 g_random{GetTickCount()};

constexpr float GLIDE_SECONDS = 8;

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [DayTime] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

IDirect3DDevice9 *device()
{
    return var<IDirect3DDevice9 *>(0x00971F94);
}

// ---------------------------------------------------------------------------------------------
// State of the game

// See daytime::stage()
struct stage_t {
    bool active = false;
    weights_t before{};
    weights_t from{};
    weights_t goal{};
    float rain_from = 0;
    float rain_goal = 0;
    float rain = 0;
    float time = 0;
    float length = 0;
};
stage_t g_stage;

bool world_is_there()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 && mem<uint32_t>(world + 0x230) != 0;
}

const char *script_name()
{
    const auto missions = var<uint32_t>(0x00968518);
    const auto script = missions != 0 ? mem<uint32_t>(missions + 0x40) : 0;
    if (script == 0) {
        return nullptr;
    }
    const auto *name = mem<const char *>(script + 8);
    return name != nullptr ? name : "";
}

bool mission_runs()
{
    const auto *name = script_name();
    if (name == nullptr) {
        return false;
    }
    for (const auto &start : g_cfg.running_scripts) {
        if (_strnicmp(name, start.c_str(), start.size()) == 0) {
            return false;
        }
    }
    return true;
}

bool cut_scene_runs()
{
    // the player object is built on its first use
    const auto player = reinterpret_cast<uint32_t(__cdecl *)()>(0x007411C0)();
    return player != 0 && (mem<uint8_t>(player + 0xE1) != 0 || mem<uint8_t>(player + 0xE2) != 0);
}

bool time_stands()
{
    return mission_runs() || cut_scene_runs();
}

// The city script keeps the look in two variables, one for each hero. Switching the hero moves on from there, and
// after a mission the city asks for it. They are part of the savegame, values 0-3.
void tell_scripts(int level)
{
    if (var<uint32_t>(0x00965EEC) == 0 || var<uint32_t>(0x00965EF0) == 0) {
        return;
    }

    for (const char *name : {"gv_current_city_tod", "gv_current_venom_city_tod"}) {
        const struct {
            int count;
            int length;
            const char *text;
            int block;
        } text{0, static_cast<int>(std::strlen(name)), name, 0};  // mString, only the text is read
        auto *value = reinterpret_cast<float *(__cdecl *)(const void *, void *, void *)>(0x005A09B0)(&text, nullptr, nullptr);
        if (value != nullptr && *value >= 0 && *value <= 3) {
            *value = static_cast<float>(level);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Clock

weights_t pure(int level)
{
    weights_t result{};
    result[static_cast<size_t>(std::clamp(level, 0, 3))] = 1;
    return result;
}

weights_t hour_weights(double hour)
{
    static constexpr struct {
        double hour;
        int level;
    } STOPS[] = {{-2.75, NIGHT}, {5, NIGHT}, {6.25, SUNSET}, {7, SUNSET}, {8.5, DAY}, {17.5, DAY}, {19, SUNSET}, {19.75, SUNSET},
                 {21.25, NIGHT}, {29, NIGHT}};
    size_t i = 1;
    while (i + 1 < std::size(STOPS) && hour > STOPS[i].hour) {
        ++i;
    }
    const auto &a = STOPS[i - 1];
    const auto &b = STOPS[i];
    const auto x = static_cast<float>(std::clamp((hour - a.hour) / (b.hour - a.hour), 0.0, 1.0));
    const float t = x * x * (3 - 2 * x);
    weights_t result{};
    result[static_cast<size_t>(a.level)] += 1 - t;
    result[static_cast<size_t>(b.level)] += t;
    return result;
}

weights_t clock_weights()
{
    auto result = hour_weights(g_hour);
    // the look of rain is a gloomy evening with lit windows: at night it would be brighter than the night
    const float share = g_rain * g_cfg.rain_darkness * (1 - 0.55f * result[NIGHT]);
    for (auto &w : result) {
        w *= 1 - share;
    }
    result[RAIN] += share;
    return result;
}

int strongest(const weights_t &w, int current)
{
    int best = static_cast<int>(std::max_element(w.begin(), w.end()) - w.begin());
    if (w[static_cast<size_t>(best)] < w[static_cast<size_t>(current)] + 0.06f) {
        best = current;
    }
    return best;
}

double random_minutes(float mean)
{
    return std::uniform_real_distribution<double>{0.5, 1.5}(g_random) * static_cast<double>(mean) * 60;
}

void choose(int level)
{
    g_raining = (level == RAIN);
    g_rain = g_raining ? 1.0f : 0.0f;
    g_weather_left = random_minutes(g_raining ? g_cfg.rain_minutes : g_cfg.dry_minutes);
    switch (level) {
    case DAY: g_hour = 10; break;
    case NIGHT: g_hour = 22; break;
    case SUNSET: g_hour = 19; break;
    default:
        if (hour_weights(g_hour)[DAY] < 0.999f) {
            g_hour = 13;
        }
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// Tables

struct tables_t {
    bool known = false;
    uint8_t light[2][4][4][4];  // 0x0091E028, 0x0091E068: look, colour, BGRA
    float background[4][4];
    uint8_t fog[4][4];
    float strengths[3][4];
};

tables_t g_tables;
constexpr uint32_t STRENGTHS[] = {0x00921B24, 0x00921B34, 0x0091E008};

// The background is filled by the start code of the game, so this waits for the first use.
void read_tables()
{
    if (g_tables.known) {
        return;
    }
    g_tables.known = true;
    std::memcpy(g_tables.light, &mem<uint8_t>(0x0091E028), sizeof(g_tables.light));
    std::memcpy(g_tables.background, &mem<uint8_t>(0x009566E0), sizeof(g_tables.background));
    std::memcpy(g_tables.fog, &mem<uint8_t>(0x00922548), sizeof(g_tables.fog));
    for (size_t i = 0; i < std::size(STRENGTHS); ++i) {
        std::memcpy(g_tables.strengths[i], &mem<uint8_t>(STRENGTHS[i]), sizeof(g_tables.strengths[i]));
    }
}

// Water: four constants inside the code (0x0040D413) read from here instead
extern "C" {
[[gnu::used]] uint32_t daytime_water_color = 0;
}
constexpr uint32_t WATER_CODE[] = {0x0040D413, 0x0040D420, 0x0040D42D, 0x0040D43A};
constexpr uint8_t WATER_COLORS[4][4] = {
    {0x87, 0x73, 0x67, 0}, {0x18, 0x16, 0x0E, 0}, {0x3A, 0x23, 0x2A, 0}, {0x1D, 0x26, 0x36, 0}};

template <typename Get>
float mix(const weights_t &w, Get get)
{
    float sum = 0;
    for (size_t i = 0; i < 4; ++i) {
        sum += w[i] * static_cast<float>(get(i));
    }
    return sum;
}

uint8_t to_byte(float value)
{
    return static_cast<uint8_t>(std::clamp(value + 0.5f, 0.0f, 255.0f));
}

bool is_pure(const weights_t &w)
{
    return *std::max_element(w.begin(), w.end()) > 0.9995f;
}

void apply_tables(const weights_t &w)
{
    auto *exact = &mem<float>(0x00956448);
    float colors[4][4];
    for (size_t set = 0; set < 2; ++set) {
        auto *bytes = &mem<uint8_t>(set == 0 ? 0x0091E028 : 0x0091E068);
        for (size_t c = 0; c < 4; ++c) {
            for (size_t k = 0; k < 4; ++k) {
                const float value = mix(w, [&](size_t i) { return g_tables.light[set][i][c][k]; });
                if (set == 0) {
                    colors[c][k == 3 ? 3 : 2 - k] = value / 255;
                }
                for (size_t i = 0; i < 4; ++i) {
                    bytes[(i * 4 + c) * 4 + k] = to_byte(value);
                }
            }
        }
    }
    CDECL_CALL(0x00405CC0);  // bytes -> float tables
    // finer than the bytes, so nothing moves in steps
    for (int i = 0; i < 4; ++i) {
        std::memcpy(exact + i * 16, colors, sizeof(colors));
    }

    float background[4];
    for (size_t k = 0; k < 4; ++k) {
        background[k] = mix(w, [&](size_t i) { return g_tables.background[i][k]; });
    }
    for (int i = 0; i < 4; ++i) {
        std::memcpy(&mem<float>(0x009566E0) + i * 4, background, sizeof(background));
    }
    background[3] = 1;
    CDECL_CALL(0x00730F90, background);

    for (size_t k = 0; k < 4; ++k) {
        const auto fog = to_byte(mix(w, [&](size_t i) { return g_tables.fog[i][k]; }));
        const auto water = to_byte(mix(w, [&](size_t i) { return WATER_COLORS[i][k]; }));
        reinterpret_cast<uint8_t *>(&daytime_water_color)[k] = water;
        for (size_t i = 0; i < 4; ++i) {
            mem<uint8_t>(0x00922548 + i * 4 + k) = fog;
        }
    }

    for (size_t s = 0; s < std::size(STRENGTHS); ++s) {
        const float value = mix(w, [&](size_t i) { return g_tables.strengths[s][i]; });
        for (uint32_t i = 0; i < 4; ++i) {
            mem<float>(STRENGTHS[s] + i * 4) = value;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Sun

struct sun_t {
    uint32_t light = 0;
    bool usable = false;
    float colors[12];  // colour, ambient, additional
    float contrast;
    float axes[3][4];
};

sun_t g_suns[4];
float g_direction[3]{};

void read_suns()
{
    for (uint32_t i = 0; i < 4; ++i) {
        auto &sun = g_suns[i];
        const auto light = var<uint32_t>(0x0095631C + i * 4);
        if (light == sun.light) {
            continue;
        }
        sun.light = light;
        sun.usable = false;
        if (light == 0) {
            continue;
        }
        const auto values = mem<uint32_t>(light + 0x68);
        const auto place = mem<uint32_t>(light + 0x14);
        if (values == 0 || place == 0 || mem<int>(values) != 2) {
            continue;
        }
        std::memcpy(sun.colors, &mem<uint8_t>(values + 4), sizeof(sun.colors));
        sun.contrast = mem<float>(values + 0x4C);
        std::memcpy(sun.axes, &mem<uint8_t>(place), sizeof(sun.axes));
        const auto *y = sun.axes[1];
        const float square = y[0] * y[0] + y[1] * y[1] + y[2] * y[2];
        sun.usable = square > 0.8f && square < 1.25f;
    }
}

// Turns v by the shortest way that leads from a to b (both of length 1).
void turn(const float *a, const float *b, const float *v, float *out)
{
    const float axis[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    const float c = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    const float k = 1 / std::max(1 + c, 0.01f);
    const float along = axis[0] * v[0] + axis[1] * v[1] + axis[2] * v[2];
    const float cross[3] = {axis[1] * v[2] - axis[2] * v[1], axis[2] * v[0] - axis[0] * v[2], axis[0] * v[1] - axis[1] * v[0]};
    for (int i = 0; i < 3; ++i) {
        out[i] = v[i] * c + cross[i] + axis[i] * along * k;
    }
}

void apply_suns(const weights_t &w)
{
    read_suns();
    const bool own = is_pure(w);
    float colors[12]{};
    float contrast = 0;
    float direction[3]{};
    float total = 0;
    float with_direction = 0;
    for (size_t i = 0; i < 4; ++i) {
        const auto &sun = g_suns[i];
        if (!sun.usable) {
            continue;
        }
        total += w[i];
        for (size_t k = 0; k < 12; ++k) {
            colors[k] += w[i] * sun.colors[k];
        }
        contrast += w[i] * sun.contrast;
        if (sun.axes[1][1] > 0.05f) {
            with_direction += w[i];
            for (size_t k = 0; k < 3; ++k) {
                direction[k] += w[i] * sun.axes[1][k];
            }
        }
    }
    const float length = std::sqrt(direction[0] * direction[0] + direction[1] * direction[1] + direction[2] * direction[2]);
    if (total < 0.01f) {
        return;
    }

    // Steps of two degrees: the shadow maps are built again for every new direction.
    if (with_direction > 0.01f && length > 0.01f) {
        for (auto &d : direction) {
            d /= length;
        }
        const float same = direction[0] * g_direction[0] + direction[1] * g_direction[1] + direction[2] * g_direction[2];
        if (same < 0.9994f) {
            std::memcpy(g_direction, direction, sizeof(g_direction));
        }
    }

    for (const auto &sun : g_suns) {
        if (!sun.usable) {
            continue;
        }
        const auto values = mem<uint32_t>(sun.light + 0x68);
        const auto place = mem<uint32_t>(sun.light + 0x14);
        if (values == 0 || place == 0) {
            continue;
        }
        float axes[3][4];
        std::memcpy(axes, sun.axes, sizeof(axes));
        if (own) {
            std::memcpy(&mem<uint8_t>(values + 4), sun.colors, sizeof(sun.colors));
            mem<float>(values + 0x4C) = sun.contrast;
        } else {
            for (uint32_t k = 0; k < 12; ++k) {
                mem<float>(values + 4 + k * 4) = colors[k] / total;
            }
            mem<float>(values + 0x4C) = contrast / total;
            if (with_direction > 0.01f && length > 0.01f && sun.axes[1][1] > 0.05f) {
                for (int r = 0; r < 3; ++r) {
                    turn(sun.axes[1], g_direction, sun.axes[r], axes[r]);
                }
            }
        }
        for (uint32_t r = 0; r < 3; ++r) {
            std::memcpy(&mem<uint8_t>(place + r * 16), axes[r], 12);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Light ramps: 256x1 textures, for walls (0x0095632C) and windows (0x0095633C)

constexpr uint32_t TEXTURE = 0x3C;  // offset of the Direct3D texture in nglTexture

struct ramp_t {
    uint32_t slots = 0;
    uint32_t names = 0;
    uint32_t original[4]{};
    std::vector<uint8_t> pixels[4];
    alignas(16) uint8_t copy[0x80]{};  // nglTexture
    IDirect3DTexture9 *texture = nullptr;
    UINT width = 0;
    bool failed = false;
};

ramp_t g_ramps[2] = {{.slots = 0x0095632C, .names = 0x0091E148, .original = {}, .pixels = {}, .copy = {}},
                    {.slots = 0x0095633C, .names = 0x0091E158, .original = {}, .pixels = {}, .copy = {}}};

bool read_ramp(ramp_t &ramp, uint32_t i)
{
    if (!ramp.pixels[i].empty()) {
        return true;
    }

    auto &tex = ramp.original[i];
    if (tex == 0) {
        // the same way as the game does it on the first use
        alignas(16) uint8_t name[64]{};
        reinterpret_cast<void(__fastcall *)(void *, void *, const char *)>(0x004018D0)(name, nullptr,
                                                                                      mem<const char *>(ramp.names + i * 4));
        tex = reinterpret_cast<uint32_t(__cdecl *)(const void *)>(0x00773290)(name);
    }
    if (tex == 0) {
        return false;
    }

    const auto kind = mem<uint8_t>(tex + 0x0C);
    auto *source = mem<IDirect3DTexture9 *>(tex + TEXTURE);
    D3DSURFACE_DESC desc{};
    if (kind == 7 || kind == 0x10 || kind == 0x11 || source == nullptr || mem<uint32_t>(tex + 0x48) != 0 ||
        IDirect3DTexture9_GetLevelDesc(source, 0, &desc) != D3D_OK || desc.Height != 1 || desc.Width > 1024 ||
        (desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_X8R8G8B8) || (ramp.width != 0 && ramp.width != desc.Width)) {
        return false;
    }
    D3DLOCKED_RECT rect{};
    if (IDirect3DTexture9_LockRect(source, 0, &rect, nullptr, D3DLOCK_READONLY) != D3D_OK) {
        return false;
    }
    const auto *bytes = static_cast<const uint8_t *>(rect.pBits);
    ramp.pixels[i].assign(bytes, bytes + desc.Width * 4);
    IDirect3DTexture9_UnlockRect(source, 0);
    ramp.width = desc.Width;
    return true;
}

void apply_ramps(const weights_t &w)
{
    for (auto &ramp : g_ramps) {
        const auto own = reinterpret_cast<uint32_t>(ramp.copy);
        for (uint32_t i = 0; i < 4; ++i) {
            if (const auto tex = var<uint32_t>(ramp.slots + i * 4); tex != own && tex != 0) {
                ramp.original[i] = tex;
            }
        }

        bool mixed = !is_pure(w) && !ramp.failed;
        for (uint32_t i = 0; mixed && i < 4; ++i) {
            if (w[i] > 0 && !read_ramp(ramp, i)) {
                ramp.failed = true;
                mixed = false;
                log_line("light ramp %08X/%u cannot be mixed, it switches instead", static_cast<unsigned>(ramp.slots),
                         static_cast<unsigned>(i));
            }
        }
        if (mixed && ramp.texture == nullptr) {
            if (IDirect3DDevice9_CreateTexture(device(), ramp.width, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &ramp.texture,
                                               nullptr) != D3D_OK) {
                ramp.texture = nullptr;
                ramp.failed = true;
                mixed = false;
            } else {
                for (const auto tex : ramp.original) {
                    if (tex != 0) {
                        std::memcpy(ramp.copy, &mem<uint8_t>(tex), sizeof(ramp.copy));
                    }
                }
                std::memcpy(ramp.copy + TEXTURE, &ramp.texture, 4);
            }
        }
        D3DLOCKED_RECT rect{};
        if (mixed && IDirect3DTexture9_LockRect(ramp.texture, 0, &rect, nullptr, 0) == D3D_OK) {
            auto *out = static_cast<uint8_t *>(rect.pBits);
            for (size_t b = 0; b < ramp.width * 4; ++b) {
                out[b] = to_byte(mix(w, [&](size_t i) { return ramp.pixels[i].empty() ? 0 : ramp.pixels[i][b]; }));
            }
            IDirect3DTexture9_UnlockRect(ramp.texture, 0);
        } else {
            mixed = false;
        }

        for (uint32_t i = 0; i < 4; ++i) {
            var<uint32_t>(ramp.slots + i * 4) = mixed ? own : ramp.original[i];  // empty: the game loads it itself
        }
    }
}

// ---------------------------------------------------------------------------------------------
// The water reads its picture from a file whenever the look changes and keeps the old one for good.
IDirect3DTexture9 *g_water = nullptr;

void tidy_water()
{
    auto *now = var<IDirect3DTexture9 *>(0x009562C0);
    if (now != g_water) {
        // only one of our own switches leaves a texture behind, a reset releases it properly
        static int s_level = -1;
        const int level = var<int>(0x009562E0);
        if (g_water != nullptr && now != nullptr && level != s_level) {
            IDirect3DTexture9_Release(g_water);
        }
        s_level = level;
        g_water = now;
    }
}

// ---------------------------------------------------------------------------------------------

void set_original(int level)
{
    CDECL_CALL(0x00408790, level);
}

void apply_shares(const weights_t &w, bool force)
{
    float change = 0;
    for (size_t i = 0; i < 4; ++i) {
        change = std::max(change, std::fabs(w[i] - g_applied[i]));
    }
    const int level = strongest(w, g_level);
    const bool switched = level != g_level || var<int>(0x0091E000) != level;
    if (!force && !switched && (change < 0.002f && !(is_pure(w) && change > 0))) {
        return;
    }

    read_tables();
    if (switched || force) {
        g_level = level;
        set_original(level);  // builds the skies after a level was loaded
    }
    g_applied = w;
    apply_tables(w);
    apply_suns(w);
    apply_ramps(w);
}

// The hour at which free roaming shows this mixture. A mission, a scene or the light of a fight sets the look while the clock stands
// somewhere else, and the new renderer draws the city after the hour alone.
float hour_of(const weights_t &w)
{
    if (w[SUNSET] > 0.001f) {
        return w[NIGHT] > w[DAY] ? 19.75f + 1.5f * w[NIGHT] / (w[NIGHT] + w[SUNSET]) : w[DAY] > 0 ? 19 - 1.5f * w[DAY] / (w[DAY] + w[SUNSET]) : 19.3f;
    }
    return w[NIGHT] > 0.5f || w[RAIN] > 0.5f ? 23.0f : 14.0f;
}

void publish(bool frozen)
{
    const auto &visible = g_viewer ? g_applied : g_shown;
    g_state.hour = (g_stage.active && !g_viewer) || g_forced || g_viewer ? hour_of(visible) : static_cast<float>(g_hour);
    std::copy(visible.begin(), visible.end(), g_state.weights);
    g_state.level = g_level;
    g_state.frozen = frozen;
    if (g_stage.active && !g_viewer) {
        g_state.night = visible[NIGHT];
        g_state.rain = g_stage.rain;
    } else if (g_forced || g_viewer) {
        g_state.night = visible[NIGHT];
        g_state.rain = visible[RAIN] > 0.5f ? 1.0f : 0.0f;
    } else {
        g_state.night = hour_weights(g_hour)[NIGHT];
        g_state.rain = g_rain;
    }
}

void show(const weights_t &w, bool frozen)
{
    g_shown = w;
    g_glide = 0;
    apply_shares(w, true);
    publish(frozen);
}

void log_state(const char *what)
{
    if (!g_cfg.log) {
        return;
    }
    const auto *name = script_name();
    log_line("%s: %02d:%02d day %.2f night %.2f rain %.2f sunset %.2f, look %d, falling rain %.2f%s, script %s", what,
             static_cast<int>(g_hour), static_cast<int>(g_hour * 60) % 60, static_cast<double>(g_shown[DAY]),
             static_cast<double>(g_shown[NIGHT]), static_cast<double>(g_shown[RAIN]), static_cast<double>(g_shown[SUNSET]),
             g_level, static_cast<double>(g_state.rain), g_state.frozen ? ", time stands" : "", name != nullptr ? name : "-");
}

// ---------------------------------------------------------------------------------------------
// Everyone who sets the time of day

bool valid(int level)
{
    return level >= 0 && level <= 3;
}

void adopt(int level, const char *what)
{
    choose(level);
    const bool own_hour = !g_known && g_cfg.start_hour >= 0;
    if (own_hour) {
        g_hour = static_cast<double>(g_cfg.start_hour);
    }
    g_known = true;
    g_forced = false;
    show(clock_weights(), false);
    // weak rain leaves the look of the day, but the next choice has to go on from the rain
    g_free_level = own_hour ? g_level : level;
    tell_scripts(g_free_level);
    log_state(what);
}

void __cdecl set_by_level(int level)
{
    g_stage.active = false;
    set_original(level);
    g_viewer = false;
    if (!valid(level)) {
        return;
    }
    g_known = false;
    g_was_frozen = false;
    g_forced = false;
    choose(level);
    show(pure(level), false);
    ++g_level_starts;
    g_first_choice = true;
    log_state("level loaded");
}

void __cdecl set_by_script(int level)
{
    g_stage.active = false;
    set_original(level);
    g_viewer = false;
    if (!valid(level)) {
        return;
    }
    if (g_first_choice) {
        g_first_choice = false;
        ++g_level_starts;
    }
    if (time_stands() && (g_known || mission_runs())) {
        g_was_frozen = true;
        g_forced = true;
        show(pure(level), true);
        log_state("set by mission");
    } else if (g_known && level == g_free_level) {
        // back in the city: the clock goes on where it stood
        g_was_frozen = false;
        g_forced = false;
        show(clock_weights(), false);
        log_state("back in the city");
    } else {
        adopt(level, "chosen");
    }
}

void __cdecl set_by_cut_scene(int level)
{
    g_stage.active = false;
    set_original(level);
    if (valid(level)) {
        g_was_frozen = true;
        g_forced = true;
        show(pure(level), true);
        log_state("set by cut scene");
    }
}

void __cdecl viewer_enter(int level)
{
    set_original(level);
    if (valid(level)) {
        g_viewer = true;
        apply_shares(pure(level), true);
        publish(g_was_frozen);
        log_state("figures in the menu");
    }
}

void __cdecl viewer_leave(int level)
{
    set_original(level);
    g_viewer = false;
    if (valid(level)) {
        apply_shares(g_shown, true);
        publish(g_was_frozen);
        log_state("back from the menu");
    }
}

// ---------------------------------------------------------------------------------------------
// Every frame of the world

void check_key()
{
    static bool s_down = false;
    if (g_cfg.key == 0) {
        return;
    }
    const bool down = GetForegroundWindow() == var<HWND>(0x00971F98) && (GetAsyncKeyState(g_cfg.key) & 0x8000) != 0;
    if (down && !s_down) {
        daytime::next_look();
    }
    s_down = down;
}

void run_weather(double seconds)
{
    if (g_cfg.weather || g_raining) {
        g_weather_left -= seconds;
        if (g_weather_left <= 0) {
            g_raining = !g_raining && g_cfg.weather;
            g_weather_left = random_minutes(g_raining ? g_cfg.rain_minutes : g_cfg.dry_minutes);
            log_state(g_raining ? "rain begins" : "rain ends");
        }
    }
    const auto step = static_cast<float>(seconds / static_cast<double>(g_cfg.rain_fade));
    g_rain = g_raining ? std::min(g_rain + step, 1.0f) : std::max(g_rain - step, 0.0f);
}

double g_rain_time = 0;

void run_stage(float dt)
{
    auto &s = g_stage;
    s.time = std::min(s.time + dt, s.length);
    const float part = s.length > 0 ? s.time / s.length : 1;
    for (size_t i = 0; i < 4; ++i) {
        g_shown[i] = s.from[i] + (s.goal[i] - s.from[i]) * part;
    }
    s.rain = s.rain_from + (s.rain_goal - s.rain_from) * part;
    apply_shares(g_shown, false);
}

void tick(float dt)
{
    tidy_water();
    if (g_viewer || !world_is_there() || !(dt > 0)) {
        return;
    }
    dt = std::min(dt, 0.1f);
    g_rain_time += static_cast<double>(dt);

    const bool frozen = time_stands();
    if (frozen) {
        if (!g_was_frozen) {
            g_was_frozen = true;
            g_glide = 0;
            publish(true);
            log_state("time stands");
        }
        if (var<int>(0x0091E000) != g_level) {  // set by somebody unknown
            const int level = var<int>(0x0091E000);
            g_forced = true;
            g_stage.active = false;
            show(pure(level), true);
        }
        if (g_stage.active) {
            run_stage(dt);
        }
        publish(true);
    } else {
        g_stage.active = false;
        if (g_was_frozen) {
            g_was_frozen = false;
            g_forced = false;
            g_from = g_shown;
            g_glide = GLIDE_SECONDS;
            log_state("time goes on");
        } else if (var<int>(0x0091E000) != g_level && valid(var<int>(0x0091E000))) {
            adopt(var<int>(0x0091E000), "set by someone else");
        }

        check_key();
        const double seconds = static_cast<double>(dt) * static_cast<double>(g_cfg.time_scale);
        g_hour = std::fmod(g_hour + seconds * 24 / (static_cast<double>(g_cfg.cycle_minutes) * 60), 24.0);
        run_weather(seconds);

        g_shown = clock_weights();
        if (g_glide > 0) {
            g_glide -= dt;
            const float left = std::clamp(g_glide / GLIDE_SECONDS, 0.0f, 1.0f);
            for (size_t i = 0; i < 4; ++i) {
                g_shown[i] += (g_from[i] - g_shown[i]) * left;
            }
        }
        const int before = g_level;
        apply_shares(g_shown, false);
        publish(false);
        if (g_level != before) {
            g_free_level = g_level;
            if (g_known) {
                tell_scripts(g_level);
            }
            log_state("look changes");
        }
    }

    static DWORD s_logged = 0;
    if (g_cfg.log && GetTickCount() - s_logged > 5000) {
        s_logged = GetTickCount();
        log_state("now");
    }
}

using frame_t = void(__cdecl *)(float);
frame_t g_next_frame = nullptr;

void __cdecl frame(float dt)
{
    g_next_frame(dt);
    tick(dt);
}

// ---------------------------------------------------------------------------------------------
// Drawing in the middle of a scene. All states are put back, the game keeps its own list of them.

constexpr DWORD FORMAT = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

struct vertex {
    float x, y, z, w;
    D3DCOLOR color;
    float u, v;
};

void draw_triangles(IDirect3DDevice9 *dev, const vertex *vertices, size_t count, IDirect3DTexture9 *texture, bool depth)
{
    const std::pair<D3DRENDERSTATETYPE, DWORD> states[] = {
        {D3DRS_ZENABLE, depth ? D3DZB_TRUE : D3DZB_FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ZFUNC, D3DCMP_LESSEQUAL},
        {D3DRS_ALPHABLENDENABLE, TRUE}, {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA},
        {D3DRS_BLENDOP, D3DBLENDOP_ADD}, {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE},
        {D3DRS_STENCILENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_SCISSORTESTENABLE, FALSE},
        {D3DRS_FOGENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_CLIPPLANEENABLE, 0},
        {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_SHADEMODE, D3DSHADE_GOURAUD}, {D3DRS_SPECULARENABLE, FALSE},
        {D3DRS_LIGHTING, FALSE}, {D3DRS_WRAP0, 0}, {D3DRS_COLORWRITEENABLE, 7}};
    const DWORD color = texture != nullptr ? D3DTA_TEXTURE : D3DTA_DIFFUSE;
    const struct {
        DWORD stage;
        D3DTEXTURESTAGESTATETYPE type;
        DWORD value;
    } stages[] = {{0, D3DTSS_COLOROP, D3DTOP_SELECTARG1}, {0, D3DTSS_COLORARG1, color},
                  {0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1}, {0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE},
                  {0, D3DTSS_RESULTARG, D3DTA_CURRENT}, {0, D3DTSS_TEXCOORDINDEX, 0},
                  {0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE},
                  {1, D3DTSS_COLOROP, D3DTOP_DISABLE}, {1, D3DTSS_ALPHAOP, D3DTOP_DISABLE}};
    static constexpr std::pair<D3DSAMPLERSTATETYPE, DWORD> SAMPLER[] = {
        {D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP}, {D3DSAMP_MINFILTER, D3DTEXF_POINT},
        {D3DSAMP_MAGFILTER, D3DTEXF_POINT}, {D3DSAMP_MIPFILTER, D3DTEXF_NONE}, {D3DSAMP_SRGBTEXTURE, FALSE}};

    DWORD old_states[std::size(states)]{};
    DWORD old_stages[std::size(stages)]{};
    DWORD old_sampler[std::size(SAMPLER)]{};
    IDirect3DBaseTexture9 *old_texture = nullptr;
    IDirect3DVertexShader9 *old_vertex = nullptr;
    IDirect3DPixelShader9 *old_pixel = nullptr;
    IDirect3DVertexDeclaration9 *old_layout = nullptr;
    IDirect3DVertexBuffer9 *old_stream = nullptr;
    UINT old_offset = 0;
    UINT old_stride = 0;
    UINT old_frequency = 1;
    DWORD old_fvf = 0;
    for (size_t i = 0; i < std::size(states); ++i) {
        IDirect3DDevice9_GetRenderState(dev, states[i].first, &old_states[i]);
        IDirect3DDevice9_SetRenderState(dev, states[i].first, states[i].second);
    }
    for (size_t i = 0; i < std::size(stages); ++i) {
        IDirect3DDevice9_GetTextureStageState(dev, stages[i].stage, stages[i].type, &old_stages[i]);
        IDirect3DDevice9_SetTextureStageState(dev, stages[i].stage, stages[i].type, stages[i].value);
    }
    for (size_t i = 0; i < std::size(SAMPLER); ++i) {
        IDirect3DDevice9_GetSamplerState(dev, 0, SAMPLER[i].first, &old_sampler[i]);
        IDirect3DDevice9_SetSamplerState(dev, 0, SAMPLER[i].first, SAMPLER[i].second);
    }
    IDirect3DDevice9_GetTexture(dev, 0, &old_texture);
    IDirect3DDevice9_GetVertexShader(dev, &old_vertex);
    IDirect3DDevice9_GetPixelShader(dev, &old_pixel);
    IDirect3DDevice9_GetFVF(dev, &old_fvf);
    IDirect3DDevice9_GetVertexDeclaration(dev, &old_layout);
    IDirect3DDevice9_GetStreamSource(dev, 0, &old_stream, &old_offset, &old_stride);
    IDirect3DDevice9_GetStreamSourceFreq(dev, 0, &old_frequency);

    IDirect3DDevice9_SetStreamSourceFreq(dev, 0, 1);
    IDirect3DDevice9_SetVertexShader(dev, nullptr);
    IDirect3DDevice9_SetPixelShader(dev, nullptr);
    IDirect3DDevice9_SetFVF(dev, FORMAT);
    IDirect3DDevice9_SetTexture(dev, 0, reinterpret_cast<IDirect3DBaseTexture9 *>(texture));
    IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, static_cast<UINT>(count / 3), vertices, sizeof(vertex));

    IDirect3DDevice9_SetStreamSourceFreq(dev, 0, old_frequency);
    IDirect3DDevice9_SetStreamSource(dev, 0, old_stream, old_offset, old_stride);
    if (old_fvf != 0) {
        IDirect3DDevice9_SetFVF(dev, old_fvf);
    } else {
        IDirect3DDevice9_SetVertexDeclaration(dev, old_layout);
    }
    IDirect3DDevice9_SetVertexShader(dev, old_vertex);
    IDirect3DDevice9_SetPixelShader(dev, old_pixel);
    IDirect3DDevice9_SetTexture(dev, 0, old_texture);
    for (size_t i = 0; i < std::size(SAMPLER); ++i) {
        IDirect3DDevice9_SetSamplerState(dev, 0, SAMPLER[i].first, old_sampler[i]);
    }
    for (size_t i = 0; i < std::size(stages); ++i) {
        IDirect3DDevice9_SetTextureStageState(dev, stages[i].stage, stages[i].type, old_stages[i]);
    }
    for (size_t i = 0; i < std::size(states); ++i) {
        IDirect3DDevice9_SetRenderState(dev, states[i].first, old_states[i]);
    }

    for (auto *object : {reinterpret_cast<IUnknown *>(old_texture), reinterpret_cast<IUnknown *>(old_vertex),
                         reinterpret_cast<IUnknown *>(old_pixel), reinterpret_cast<IUnknown *>(old_layout),
                         reinterpret_cast<IUnknown *>(old_stream)}) {
        if (object != nullptr) {
            object->lpVtbl->Release(object);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Sky. The scene of the sky (0x0054E2D0) is followed by one more for every other look with a share. It covers the
// picture; afterwards the copy taken before is laid over it with the share of everything drawn so far.

struct {
    IDirect3DTexture9 *texture = nullptr;
    IDirect3DSurface9 *surface = nullptr;
    D3DSURFACE_DESC desc{};
    bool failed = false;
    bool copied = false;
} g_copy;

float g_keep[4]{};  // share of the picture so far, for every look

void drop_copy()
{
    if (g_copy.surface != nullptr) {
        IDirect3DSurface9_Release(g_copy.surface);
        g_copy.surface = nullptr;
    }
    if (g_copy.texture != nullptr) {
        IDirect3DTexture9_Release(g_copy.texture);
        g_copy.texture = nullptr;
    }
    g_copy.copied = false;
}

void __cdecl before_sky(void *)
{
    CDECL_CALL(0x00510760, 0);  // light constants, as the original does

    g_copy.copied = false;
    auto *dev = device();
    IDirect3DSurface9 *target = nullptr;
    if (IDirect3DDevice9_GetRenderTarget(dev, 0, &target) != D3D_OK || target == nullptr) {
        return;
    }
    D3DSURFACE_DESC desc{};
    IDirect3DSurface9_GetDesc(target, &desc);
    if (g_copy.texture != nullptr &&
        (g_copy.desc.Width != desc.Width || g_copy.desc.Height != desc.Height || g_copy.desc.Format != desc.Format)) {
        drop_copy();
    }
    if (g_copy.texture == nullptr && !g_copy.failed) {
        if (IDirect3DDevice9_CreateTexture(dev, desc.Width, desc.Height, 1, D3DUSAGE_RENDERTARGET, desc.Format, D3DPOOL_DEFAULT,
                                           &g_copy.texture, nullptr) != D3D_OK ||
            IDirect3DTexture9_GetSurfaceLevel(g_copy.texture, 0, &g_copy.surface) != D3D_OK) {
            drop_copy();
            g_copy.failed = true;
            log_line("no copy of the picture, the sky switches instead");
        }
        g_copy.desc = desc;
    }
    if (g_copy.surface != nullptr) {
        g_copy.copied = IDirect3DDevice9_StretchRect(dev, target, nullptr, g_copy.surface, nullptr, D3DTEXF_NONE) == D3D_OK;
        if (!g_copy.copied && !g_copy.failed) {
            g_copy.failed = true;
            log_line("the picture cannot be copied, the sky switches instead");
        }
    }
    IDirect3DSurface9_Release(target);

    // The domes have different heights. Without this the second one is hidden wherever it lies behind the first: a patch
    // with many corners in the other colour, right above the hero.
    if (g_copy.copied) {
        IDirect3DDevice9_Clear(dev, 0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
    }
}

// What the scene of the sky had to do at its end, in the original an empty function (0x00510770)
struct {
    void(__cdecl *run)(void *) = nullptr;
    void *data = nullptr;
} g_sky_last;

// The dome leaves its own depth behind, the view distance of the sky is not that of the city. The style in look.cpp then
// takes only the farthest part of the dome for sky and puts haze over the rest: a patch with many corners. Without
// depth the sky is everywhere as far away as possible.
void __cdecl forget_sky_depth(void *)
{
    if (g_sky_last.run != nullptr) {
        g_sky_last.run(g_sky_last.data);
    }
    IDirect3DDevice9_Clear(device(), 0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
}

void __cdecl after_sky(void *data)
{
    IDirect3DDevice9_Clear(device(), 0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
    if (!g_copy.copied) {
        return;
    }
    const float keep = *static_cast<const float *>(data);
    const auto color = static_cast<D3DCOLOR>(to_byte(keep * 255)) << 24 | 0xFFFFFF;
    const auto w = static_cast<float>(g_copy.desc.Width) - 0.5f;
    const auto h = static_cast<float>(g_copy.desc.Height) - 0.5f;
    const vertex a{-0.5f, -0.5f, 0, 1, color, 0, 0};
    const vertex b{w, -0.5f, 0, 1, color, 1, 0};
    const vertex c{-0.5f, h, 0, 1, color, 0, 1};
    const vertex d{w, h, 0, 1, color, 1, 1};
    const vertex corners[] = {a, b, c, c, b, d};
    draw_triangles(device(), corners, std::size(corners), g_copy.texture, false);
}

using begin_scene_t = void *(__cdecl *)(int);
using callback_t = void(__cdecl *)(int, void(__cdecl *)(void *), void *);

template <typename... Args>
void call_virtual(uint32_t object, uint32_t offset, Args... args)
{
    reinterpret_cast<void(__fastcall *)(uint32_t, void *, Args...)>(mem<uint32_t>(mem<uint32_t>(object) + offset))(object, nullptr,
                                                                                                             args...);
}

extern "C" [[gnu::used]] void __cdecl daytime_more_skies(uint32_t camera)
{
    if (const auto scene = var<uint32_t>(0x00971F00); scene != 0) {
        g_sky_last = {mem<void(__cdecl *)(void *)>(scene + 0x32C), mem<void *>(scene + 0x330)};
        reinterpret_cast<callback_t>(0x00769F50)(2, forget_sky_depth, nullptr);
    }
    CDECL_CALL(0x0076A030);  // nglListEndScene of the sky

    const auto &w = g_applied;
    if (!g_installed || !g_cfg.sky_fade || g_copy.failed || g_viewer || is_pure(w)) {
        return;
    }

    const auto level = static_cast<uint32_t>(std::clamp(var<int>(0x0091E000), 0, 3));
    float sum = std::max(w[level], 0.0f);
    for (uint32_t i = 0; i < 4; ++i) {
        const auto sky = var<uint32_t>(0x0095630C + i * 4);
        if (i == level || w[i] < 0.004f || sky == 0) {
            continue;
        }
        sum += w[i];
        g_keep[i] = 1 - w[i] / sum;

        reinterpret_cast<begin_scene_t>(0x0076C970)(1);
        mem<uint8_t>(var<uint32_t>(0x00971F00) + 0x408) = 1;
        reinterpret_cast<callback_t>(0x00769F50)(0, before_sky, nullptr);
        reinterpret_cast<callback_t>(0x00769F50)(2, after_sky, &g_keep[i]);
        call_virtual(camera, 0x298, 0);
        CDECL_CALL(0x005400B0, mem<float>(0x0054E310));  // far plane as in the original, see SkyDistance
        CDECL_CALL(0x0076ABA0, 0);
        call_virtual(sky, 0x44, 1, 0);  // set_visible
        call_virtual(sky, 0x1AC, 1.0f);  // render
        call_virtual(sky, 0x44, 0, 0);
        CDECL_CALL(0x0076A030);
    }
}

// Instead of nglListEndScene at 0x0054E357, the camera is in ebp.
[[gnu::naked]] void sky_end()
{
    asm("push ebp\n\t"
        "call _daytime_more_skies\n\t"
        "add esp, 4\n\t"
        "ret");
}

// ---------------------------------------------------------------------------------------------
// Falling rain: streaks in a box around the camera, drawn after the world and hidden by it

void __cdecl draw_rain(void *)
{
    constexpr size_t DROPS = 1400;
    constexpr float SIZE[3] = {26, 18, 26};
    constexpr float FALL[3] = {2.2f, -21.0f, 1.1f};  // metres per second
    constexpr float LENGTH = 0.034f;  // seconds of fall
    static std::vector<std::array<float, 4>> s_drops;
    static std::vector<vertex> s_vertices;
    if (s_drops.empty()) {
        std::uniform_real_distribution<float> any{0, 1};
        s_drops.resize(DROPS);
        for (auto &d : s_drops) {
            d = {any(g_random), any(g_random), any(g_random), any(g_random)};
        }
    }

    auto *dev = device();
    D3DVIEWPORT9 view{};
    const auto scene = var<uint32_t>(0x00971F00);
    if (scene == 0 || IDirect3DDevice9_GetViewport(dev, &view) != D3D_OK) {
        return;
    }

    // World -> clip space with the camera as origin
    const auto *clip = &mem<float>(scene + 0x18C);
    const auto *eye = &mem<float>(scene + 0x28C);
    float m[4][4];
    for (int column = 0; column < 4; ++column) {
        double origin = static_cast<double>(clip[12 + column]);
        for (int row = 0; row < 3; ++row) {
            m[column][row] = clip[row * 4 + column];
            origin += static_cast<double>(clip[row * 4 + column]) * static_cast<double>(eye[row]);
        }
        m[column][3] = static_cast<float>(origin);
    }
    const auto project = [&](const float *p, float *out) {
        for (int c = 0; c < 4; ++c) {
            out[c] = m[c][0] * p[0] + m[c][1] * p[1] + m[c][2] * p[2] + m[c][3];
        }
        if (out[3] < 0.4f) {
            return false;
        }
        out[0] = static_cast<float>(view.X) + (out[0] / out[3] * 0.5f + 0.5f) * static_cast<float>(view.Width);
        out[1] = static_cast<float>(view.Y) + (0.5f - out[1] / out[3] * 0.5f) * static_cast<float>(view.Height);
        out[2] /= out[3];
        return true;
    };

    const float rain = g_state.rain;
    const auto count = static_cast<size_t>(static_cast<float>(DROPS) * std::min(rain * 1.2f, 1.0f));
    const float strength = g_cfg.streaks * (0.45f + 0.55f * rain) * (1 - 0.35f * g_state.night);
    float shift[3];
    for (int k = 0; k < 3; ++k) {
        shift[k] = static_cast<float>(std::fmod(g_rain_time * static_cast<double>(FALL[k]) - static_cast<double>(eye[k]),
                                                static_cast<double>(SIZE[k])));
    }

    s_vertices.clear();
    for (size_t i = 0; i < count; ++i) {
        const auto &d = s_drops[i];
        float a[3];
        float b[3];
        for (size_t k = 0; k < 3; ++k) {
            const float x = d[k] * SIZE[k] + shift[k];
            a[k] = x - SIZE[k] * std::floor(x / SIZE[k] + 0.5f);
            b[k] = a[k] - FALL[k] * LENGTH * (0.7f + 0.6f * d[3]);
        }
        float p[4];
        float q[4];
        if (!project(a, p) || !project(b, q)) {
            continue;
        }
        const float dx = q[0] - p[0];
        const float dy = q[1] - p[1];
        const float length = std::sqrt(dx * dx + dy * dy);
        if (length < 0.5f) {
            continue;
        }
        const float half = std::clamp(static_cast<float>(view.Height) * 0.0035f / p[3], 0.45f, 2.0f);
        const float nx = -dy / length * half;
        const float ny = dx / length * half;
        const float fade = std::clamp((p[3] - 0.6f) / 1.5f, 0.0f, 1.0f) * std::clamp((13 - p[3]) / 6, 0.15f, 1.0f);
        const auto color = static_cast<D3DCOLOR>(to_byte(std::min(0.42f * strength * fade, 1.0f) * 255)) << 24 | 0xC6D6F2;
        const auto thin = color & 0xFFFFFF;  // the upper end fades out
        const vertex p0{p[0] - nx, p[1] - ny, p[2], 1 / p[3], color, 0, 0};
        const vertex p1{p[0] + nx, p[1] + ny, p[2], 1 / p[3], color, 0, 0};
        const vertex q0{q[0] - nx, q[1] - ny, q[2], 1 / q[3], thin, 0, 0};
        const vertex q1{q[0] + nx, q[1] + ny, q[2], 1 / q[3], thin, 0, 0};
        s_vertices.insert(s_vertices.end(), {p0, p1, q0, q0, p1, q1});
    }
    if (!s_vertices.empty()) {
        draw_triangles(dev, s_vertices.data(), s_vertices.size(), nullptr, true);
    }
}

bool under_open_sky()
{
    if (!world_is_there() || var<uint8_t>(0x0095C87B) != 0) {
        return false;
    }
    auto *hero = mem<void *>(var<uint32_t>(0x0095C770) + 0x230);
    const auto region = reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(0x004C0760)(hero, nullptr);
    return region == 0 || (mem<uint32_t>(region + 0x50) & 0x40100) != 0x40100;
}

// Instead of nglListEndScene at 0x0054E56D, the scene of the world is open.
void __cdecl world_end()
{
    const auto scene = var<uint32_t>(0x00971F00);
    // Missions with the look of rain bring their own falling rain (S01, S13)
    if (scene != 0 && g_cfg.streaks > 0 && g_state.rain > 0.02f && (!g_forced || g_stage.active) && !g_viewer &&
        mem<uint32_t>(scene + 0x32C) == 0 && under_open_sky()) {
        reinterpret_cast<callback_t>(0x00769F50)(2, draw_rain, nullptr);
    }
    CDECL_CALL(0x0076A030);
}

// ---------------------------------------------------------------------------------------------
// Lit windows, lamps and light cones: lists of four textures, one for every look (0x00418610). Every set has its own
// moment, so the lights come on one after the other.

static int texture_look_of(uint32_t texture)
{
    const auto &w = g_applied;
    if (is_pure(w) || w[0] < 0) {
        return var<int>(0x0091E000);
    }

    const auto hash = mem<uint32_t>(texture + 0x60) * 2654435761u;  // name
    const float at = 0.2f + 0.6f * static_cast<float>(hash >> 16) / 65535.0f;
    // the two strongest looks count
    size_t first = 0;
    for (size_t i = 1; i < 4; ++i) {
        first = w[i] > w[first] ? i : first;
    }
    size_t second = first == 0 ? 1 : 0;
    for (size_t i = 0; i < 4; ++i) {
        second = (i != first && w[i] > w[second]) ? i : second;
    }
    const size_t low = std::min(first, second);
    const size_t high = std::max(first, second);
    return static_cast<int>(w[high] / (w[low] + w[high]) > at ? high : low);
}

extern "C" [[gnu::used]] int __cdecl daytime_texture_look(uint32_t texture)
{
    const int look = texture_look_of(texture);
    // The glass of the Baxter Building has the same picture by day and at night, only the evening has a golden one of its
    // own (JH_WINDOWS_TOD). The new version of that shows lit rooms and serves for the night as well.
    static const bool s_baxter = modern_ini::get_int("DayTime", "BaxterNightLights", 1) != 0;
    return look == 1 && s_baxter && mem<uint32_t>(texture + 0x60) == 0x6D8E2EC2 ? 3 : look;
}

// Instead of "mov edx, [0x0091E000]" at 0x00418675: texture in ebp, ecx is needed afterwards, eax is free.
[[gnu::naked]] void texture_look()
{
    asm("push ecx\n\t"
        "push ebp\n\t"
        "call _daytime_texture_look\n\t"
        "add esp, 4\n\t"
        "pop ecx\n\t"
        "mov edx, eax\n\t"
        "ret");
}

// ---------------------------------------------------------------------------------------------
// Installation

const float *__fastcall color_for_mesh(const void *material)
{
    if (const auto *web = web_style::tint_of(material); web != nullptr) {
        return web;
    }
    return daytime::material_color(material);
}

const uint8_t *__fastcall color_for_world(const void *material)
{
    return reinterpret_cast<const uint8_t *>(daytime::material_color(material)) - 0x1C;
}

bool matches(uint32_t address, std::initializer_list<uint8_t> bytes)
{
    if (std::memcmp(&mem<uint8_t>(address), bytes.begin(), bytes.size()) == 0) {
        return true;
    }
    log_line("0x%08X: unexpected bytes", static_cast<unsigned>(address));
    return false;
}

uint32_t call_target(uint32_t address)
{
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + mem<uint32_t>(address + 1) : 0;
}

bool calls(uint32_t address, uint32_t target)
{
    if (call_target(address) == target) {
        return true;
    }
    log_line("0x%08X: call does not lead to 0x%08X", static_cast<unsigned>(address), static_cast<unsigned>(target));
    return false;
}

void write(uint32_t address, std::initializer_list<uint8_t> bytes)
{
    std::memcpy(&mem<uint8_t>(address), bytes.begin(), bytes.size());
}

int parse_key(const std::string &text)
{
    if (text.size() > 1 && (text[0] == 'F' || text[0] == 'f')) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 24 ? VK_F1 + number - 1 : 0;
    }
    return 0;
}

void read_values()
{
    using namespace modern_ini;
    constexpr auto SECTION = "DayTime";
    g_cfg.cycle_minutes = std::clamp(get_float(SECTION, "CycleMinutes", 40), 1.0f, 1440.0f);
    g_cfg.time_scale = std::clamp(get_float(SECTION, "TimeScale", 1), 0.0f, 1000.0f);
    g_cfg.start_hour = get_float(SECTION, "StartHour", -1);
    if (g_cfg.start_hour >= 24) {
        g_cfg.start_hour = -1;
    }
    g_cfg.weather = get_int(SECTION, "Weather", 1) != 0;
    g_cfg.dry_minutes = std::clamp(get_float(SECTION, "DryMinutes", 16), 0.1f, 1000.0f);
    g_cfg.rain_minutes = std::clamp(get_float(SECTION, "RainMinutes", 5), 0.1f, 1000.0f);
    g_cfg.rain_fade = std::clamp(get_float(SECTION, "RainFadeSeconds", 90), 1.0f, 600.0f);
    g_cfg.rain_darkness = std::clamp(get_float(SECTION, "RainDarkness", 85) / 100, 0.0f, 1.0f);
    g_cfg.streaks = std::clamp(get_float(SECTION, "RainStreaks", 100) / 100, 0.0f, 2.0f);
    g_cfg.key = parse_key(get_string(SECTION, "Key", ""));
}


}  // namespace

const daytime::state &daytime::now()
{
    if (!g_installed) {
        const int level = std::clamp(var<int>(0x0091E000), 0, 3);
        static constexpr float HOURS[] = {12, 0, 13, 19};
        g_state = {HOURS[level], level == NIGHT ? 1.0f : 0.0f, level == RAIN ? 1.0f : 0.0f, {}, level, true};
        g_state.weights[level] = 1;
    }
    return g_state;
}

unsigned daytime::level_starts()
{
    return g_level_starts;
}

void daytime::clear_rain()
{
    g_raining = false;
    g_rain = 0;
    g_weather_left = std::max(g_weather_left, 1800.0);
}

bool daytime::set_hour(float hour)
{
    if (!g_installed || g_viewer || !world_is_there() || time_stands()) {
        return false;
    }
    g_hour = std::fmod(std::fmod(static_cast<double>(hour), 24.0) + 24, 24.0);
    show(clock_weights(), false);
    g_free_level = g_level;
    if (g_known) {
        tell_scripts(g_level);
    }
    log_state("hour set");
    return true;
}

bool daytime::next_look()
{
    if (!g_installed || g_viewer || !world_is_there() || time_stands()) {
        return false;
    }
    adopt((g_free_level + 1) % 4, "next look");
    return true;
}

bool daytime::stage(const float (&weights)[4], float rain, float seconds)
{
    if (!g_installed || g_viewer || !world_is_there() || !time_stands()) {
        return false;
    }
    auto &s = g_stage;
    if (!s.active) {
        s = {};
        s.active = true;
        s.before = g_shown;
    }
    s.from = g_shown;
    std::copy(std::begin(weights), std::end(weights), s.goal.begin());
    s.rain_from = s.rain;
    s.rain_goal = rain;
    s.time = 0;
    s.length = seconds;
    run_stage(0);
    publish(true);
    log_state("light of a fight");
    return true;
}

void daytime::end_stage()
{
    if (!g_stage.active) {
        return;
    }
    g_stage.active = false;
    if (g_installed && !g_viewer && world_is_there()) {
        show(g_stage.before, time_stands());
        log_state("light of a fight ends");
    }
}

const float *daytime::material_color(const void *material)
{
    const auto *colors = reinterpret_cast<const float *>(static_cast<const uint8_t *>(material) + 0x1C);
    const auto &w = g_applied;
    if (!g_installed || w[0] < 0 || is_pure(w)) {
        return colors + var<int>(0x0091E000) * 4;
    }

    static float s_color[4];
    for (size_t k = 0; k < 4; ++k) {
        s_color[k] = mix(w, [&](size_t i) { return colors[i * 4 + k]; });
    }
    return s_color;
}

void daytime::release()
{
    drop_copy();
    g_water = nullptr;  // the game releases it itself now
}

void daytime_patch()
{
    mod_events::subscribe(USM_EVENT_DEVICE_LOST, 0, [](void *, const void *) { daytime::release(); }, nullptr, "daytime");

    using namespace modern_ini;
    constexpr auto SECTION = "DayTime";
    // The end of the sky is needed with a fixed time of day too: without it the depth of the dome stays, see forget_sky_depth()
    if (calls(0x0054E357, 0x0076A030)) {
        REDIRECT(0x0054E357, sky_end);
    }
    if (get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }
    if (get_int("Look", "TimeOfDay", -1) >= 0) {
        log_line("[Look] TimeOfDay is set, the time of day stays fixed");
        return;
    }

    read_values();
    // without the recovery nobody would release the copy before a reset
    g_cfg.sky_fade = get_int(SECTION, "SkyFade", 1) != 0 && get_int("Render", "DeviceRecovery", 1) != 0;
    g_cfg.log = get_int(SECTION, "Log", 0) != 0;
    auto scripts = get_string(SECTION, "RunDuring", "");
    for (size_t start = 0; start < scripts.size();) {
        const auto end = std::min(scripts.find(',', start), scripts.size());
        auto part = scripts.substr(start, end - start);
        part.erase(std::remove(part.begin(), part.end(), ' '), part.end());
        if (!part.empty()) {
            g_cfg.running_scripts.push_back(part);
        }
        start = end + 1;
    }

    // The core goes in completely or not at all.
    constexpr uint32_t SET = 0x00408790;
    const auto next = call_target(0x0055D761);
    bool ok = next != 0 && matches(SET, {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF});
    ok = calls(0x0055D45E, SET) && ok;
    ok = calls(0x006640FD, SET) && ok;
    ok = calls(0x0074143A, SET) && ok;
    for (const uint32_t address : {0x006421CF, 0x006425DA, 0x0061428F, 0x00614A63}) {
        ok = calls(address, SET) && ok;
    }
    ok = matches(0x00413857, {0xA1, 0x00, 0xE0, 0x91, 0x00, 0x8B, 0x4C, 0x24, 0x24, 0xC1, 0xE0, 0x04, 0x8B, 0x54, 0x08, 0x1C, 0x8D,
                              0x44, 0x08, 0x1C}) && ok;
    ok = matches(0x004080C3, {0x8B, 0x0D, 0x00, 0xE0, 0x91, 0x00, 0xC1, 0xE1, 0x04, 0xD9, 0x44, 0x01, 0x28}) && ok;
    if (!ok) {
        log_line("not installed, the time of day stays as in the original");
        return;
    }

    g_next_frame = reinterpret_cast<frame_t>(next);
    REDIRECT(0x0055D761, frame);
    REDIRECT(0x0055D45E, set_by_level);
    REDIRECT(0x006640FD, set_by_script);
    REDIRECT(0x0074143A, set_by_cut_scene);
    REDIRECT(0x006421CF, viewer_enter);
    REDIRECT(0x006425DA, viewer_enter);
    REDIRECT(0x0061428F, viewer_leave);
    REDIRECT(0x00614A63, viewer_leave);

    // mov ecx, [esp+24h]; call; mov edx, [eax]; nop...
    std::memset(&mem<uint8_t>(0x00413857), 0x90, 20);
    write(0x00413857, {0x8B, 0x4C, 0x24, 0x24, 0xE8});
    REDIRECT(0x0041385B, color_for_mesh);
    write(0x00413860, {0x8B, 0x10});
    // mov ecx, eax; call; xor ecx, ecx
    write(0x004080C3, {0x8B, 0xC8, 0xE8});
    REDIRECT(0x004080C5, color_for_world);
    write(0x004080CA, {0x33, 0xC9});

    // Extras, each on its own
    if (matches(0x00418675, {0x8B, 0x15, 0x00, 0xE0, 0x91, 0x00})) {
        write(0x00418675, {0xE8, 0, 0, 0, 0, 0x90});
        REDIRECT(0x00418675, texture_look);
    }
    if (g_cfg.streaks > 0 && calls(0x0054E56D, 0x0076A030)) {
        REDIRECT(0x0054E56D, world_end);
    }
    bool water = true;
    for (size_t i = 0; i < 4; ++i) {
        water = matches(WATER_CODE[i], {0x81, 0xCE, WATER_COLORS[i][0], WATER_COLORS[i][1], WATER_COLORS[i][2], 0}) && water;
    }
    if (water) {
        const auto variable = reinterpret_cast<uint32_t>(&daytime_water_color);
        for (const auto address : WATER_CODE) {  // or esi, [variable]
            write(address, {0x0B, 0x35});
            std::memcpy(&mem<uint8_t>(address + 2), &variable, 4);
        }
    }

    g_weather_left = random_minutes(g_cfg.dry_minutes);
    g_installed = true;
    if (g_cfg.log) {
        log_line("installed: %.1f minutes per day, time scale %.1f, weather %d", static_cast<double>(g_cfg.cycle_minutes),
                 static_cast<double>(g_cfg.time_scale), g_cfg.weather ? 1 : 0);
    }
}

void reload::daytime()
{
    if (g_installed) {
        read_values();
    }
}
