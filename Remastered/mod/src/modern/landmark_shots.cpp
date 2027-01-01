// See landmark_shots.h. For every landmark: hero to a free place beside the building, wait for the districts, set hour and
// weather, let the world run for some seconds, then stop it and take three pictures: the chosen view, 15 percent closer,
// a little from the side and higher. Result: photos\landmark_<name>_<1..3>.png, every step is written to usm_modern.log.

#include "landmark_shots.h"

#include "controller_ini.h"
#include "daytime.h"
#include "liberty.h"
#include "look_menu.h"
#include "photo.h"

#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>

extern "C" {
extern float modern_render_fov;  // render.cpp
extern float modern_render_aspect;
}

namespace {

constexpr float DEGREE = 3.14159265f / 180;
constexpr float HERO_HEIGHT = 1.0f;
constexpr int VIEWS = 3;
constexpr uint32_t VISIBLE = 0x200;  // flag of an entity

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Landmarks] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double precise(float value)
{
    return static_cast<double>(value);
}

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename R, typename... Args>
R tcall(uint32_t address, uint32_t object, Args... args)
{
    using func_t = R(__fastcall *)(uint32_t, uint32_t, Args...);
    return reinterpret_cast<func_t>(address)(object, 0, args...);
}

template <typename R, typename... Args>
R ccall(uint32_t address, Args... args)
{
    using func_t = R(__cdecl *)(Args...);
    return reinterpret_cast<func_t>(address)(args...);
}

struct vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

vec3 operator-(vec3 a, vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float length(vec3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }

constexpr float DAY = 13;
constexpr float SUNSET = 19;
constexpr float NIGHT = 23;

struct landmark {
    const char *name;  // as in the texture U_I_FULL_<name>
    vec3 hero;         // some metres above free ground, away from the landmark token so that it is not collected
    vec3 eye;
    vec3 target;
    float fov;  // vertical, degrees
    float hour;
    float side;  // direction of the third view
};

constexpr landmark LANDMARKS[] = {
    {"BAXTERBLDG", {-239.4f, 6, 45.2f}, {-440, 175, 175}, {-255, 162, 40}, 62, DAY, 1},
    {"DAILYBUGLE", {112.8f, 6, 348}, {60, 130, 300}, {130, 80, 350}, 50, DAY, 1},
    {"DOCSTRANGE", {202.7f, 6, 770.5f}, {285, 8, 785}, {245, 17, 771}, 55, NIGHT, 1},
    {"EASTTUNELL", {-332.2f, -10, -416.5f}, {-306, 20, -432}, {-352, -5, -424}, 50, DAY, 1},
    {"ESAM", {-4.7f, 8, -367.9f}, {-122, 24, -334}, {-52, 13, -378}, 50, DAY, 1},
    {"ESU", {237.3f, 6, -1110}, {237, 75, -1060}, {232, 10, -1190}, 50, DAY, -1},
    {"LATVERIAN", {384.9f, 6, 226.2f}, {402, 5, 228}, {365, 15, 218}, 60, DAY, 1},
    {"MIDTWNHIGH", {-991.5f, 6, -713.4f}, {-999, 5, -707}, {-977, 9, -727}, 55, DAY, 1},
    {"PARKCASTLE", {145.5f, 12, -658}, {100, 30, -690}, {137, 12, -642}, 45, DAY, 1},
    {"PARKRHOUSE", {-1273.1f, 5, -798.1f}, {-1251, 6, -785}, {-1277, 8.5f, -789}, 55, NIGHT, 1},
    {"QUENBRIDGE", {-641.6f, 43, -153.9f}, {-600, 60, -260}, {-440, 48, -165}, 60, DAY, -1},
    {"REEDRICH", {150.9f, 6, -1212.3f}, {153, 4, -1210}, {139, 10, -1240}, 60, DAY, 1},
    {"STULIBERTY", {250, 8, 1687}, {165, 72, 1632}, {232, 90, 1745}, 66, DAY, 1},
    {"THESPOT", {-930.9f, 6, -1055.6f}, {-938, 17, -1040}, {-890, 11, -1032}, 50, SUNSET, -1},
    {"TRASKTOWER", {-131.3f, 6, 1316.2f}, {60, 130, 1560}, {-125, 140, 1380}, 60, DAY, 1},
    // The torch of the statue, for mods\\menu\\torch.dds. Take them with [Liberty] Landmark=0, its token would be in the picture
    {"TORCH_SUNSET", {250, 8, 1687}, {262, 152, 1774}, {226, 142, 1737}, 45, SUNSET, 1},
    {"TORCH_NIGHT", {250, 8, 1687}, {262, 152, 1774}, {226, 142, 1737}, 45, NIGHT, 1},
    {"TORCH_FRONT", {250, 8, 1687}, {205, 134, 1700}, {229, 141, 1741}, 50, DAY, 1},
};
constexpr int COUNT = static_cast<int>(std::size(LANDMARKS));
constexpr vec3 SOUTH_TIP{-80, 20, 1600};  // for the statue, if its island cannot be entered

enum class phase { off, waiting, loading, settling, posing, going_home, finished };

struct run_t {
    phase now = phase::off;
    float time = 0;
    int next = 0;
    int view = 0;
    int calm = 0;
    int tries = 0;  // places for the hero that had no ground
    bool started = false;
    bool placed = false;
    bool ready = false;   // the next complete picture is saved
    bool saving = false;
    int frames = 0;       // of this view
    int saved = 0;
    float tangent = 0;    // of half the field of view the camera gets
    vec3 place;
    // Put back at the end
    vec3 home;
    float hour = DAY;
    // Put back after every landmark
    bool posed = false;
    uint32_t camera = 0;
    uint32_t hero = 0;
    bool visible = true;
    bool hud_off = false;
    int style = 0;
    uint8_t matrix[64]{};
    float fov = 1;
};

run_t g;

uint32_t hero()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 ? mem<uint32_t>(world + 0x230) : 0;
}

uint32_t terrain()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 ? mem<uint32_t>(world + 0x1AC) : 0;
}

uint32_t matrix_of(uint32_t entity)
{
    if ((mem<uint32_t>(entity + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    return mem<uint32_t>(entity + 0x14);
}

vec3 hero_position()
{
    return mem<vec3>(matrix_of(hero()) + 0x30);
}

void put_hero(vec3 position)
{
    ccall<void>(0x0064D280, &position, 1);
}

bool ray_down(vec3 from, float depth, vec3 &point)
{
    if (var<uint32_t>(0x00960070) == 0 || var<uint32_t>(0x00960064) == 0) {
        return false;
    }
    const vec3 to{from.x, from.y - depth, from.z};
    vec3 normal;
    uint32_t region = 0;
    uint32_t entity = 0;
    uint32_t box = 0;
    return ccall<bool>(0x005C4DD0, &from, &to, var<uint32_t>(0x00960070), var<uint32_t>(0x00960064), &point, &normal, &region,
                       &entity, &box, false);
}

bool is_loaded(vec3 position)
{
    const auto region = tcall<uint32_t>(0x0052DFF0, terrain(), &position, 0u);
    return region != 0 && (mem<uint32_t>(region + 0x50) & 0x10) != 0;
}

void change(phase to)
{
    g.now = to;
    g.time = 0;
}

// ---------------------------------------------------------------------------------------------
// Camera and hero

struct view_t {
    vec3 eye;
    vec3 target;
};

view_t view_of(const landmark &l, int number)
{
    const auto d = l.eye - l.target;
    if (number == 1) {  // 15 percent closer
        return {{l.target.x + d.x * 0.85f, l.target.y + d.y * 0.85f, l.target.z + d.z * 0.85f}, l.target};
    }
    if (number == 2) {  // 10 degrees around the target and a little higher
        const float c = std::cos(10 * DEGREE);
        const float s = std::sin(10 * DEGREE) * l.side;
        return {{l.target.x + d.x * c + d.z * s, l.eye.y + std::max(1.0f, length(d) * 0.06f), l.target.z - d.x * s + d.z * c}, l.target};
    }
    return {l.eye, l.target};
}

void set_fov(float fov)
{
    using set_t = void(__fastcall *)(uint32_t, uint32_t, float);
    reinterpret_cast<set_t>(mem<uint32_t>(mem<uint32_t>(g.camera) + 0x29C))(g.camera, 0, fov);
    ccall<void>(0x0053FFF0, fov);
}

void refresh_view()
{
    using adjust_t = void(__fastcall *)(uint32_t, uint32_t, bool);
    reinterpret_cast<adjust_t>(mem<uint32_t>(mem<uint32_t>(g.camera) + 0x298))(g.camera, 0, false);
}

// Half of the height of the last picture at a distance of 1, with everything the settings make of the field of view
float shown_tangent()
{
    const bool patched = std::abs(modern_render_fov - 1.0f) > 0.0001f || std::abs(modern_render_aspect - 1.0f) > 0.0001f;
    return std::tan((patched ? modern_render_fov : var<float>(0x0095FC5C)) * 0.5f) / (patched ? std::max(modern_render_aspect, 0.1f) : 4.0f / 3);
}

void place_camera(const landmark &l)
{
    // The field of view of the picture is compared with the wanted one, so [Camera] and [Render] do not matter.
    const float wanted = std::tan(l.fov * DEGREE * 0.5f);
    const float shown = shown_tangent();
    if (shown > 0.01f && shown < 20) {
        g.tangent = std::clamp(g.tangent * std::clamp(wanted / shown, 0.5f, 2.0f), 0.05f, 6.0f);
    }

    const auto view = view_of(l, g.view);
    const auto way = view.target - view.eye;
    const float yaw = std::atan2(way.x, way.z);
    const float pitch = std::asin(std::clamp(way.y / length(way), -1.0f, 1.0f));
    const float cy = std::cos(yaw), sy = std::sin(yaw);
    const float cp = std::cos(pitch), sp = std::sin(pitch);
    const auto matrix = matrix_of(g.camera);
    mem<vec3>(matrix) = {cy, 0, -sy};
    mem<vec3>(matrix + 0x10) = {-sy * sp, cp, -cy * sp};
    mem<vec3>(matrix + 0x20) = {sy * cp, sp, cy * cp};
    mem<vec3>(matrix + 0x30) = view.eye;
    set_fov(2 * std::atan(g.tangent));
    refresh_view();
}

void show_hero(bool on)
{
    using show_t = void(__fastcall *)(uint32_t, uint32_t, bool, bool);
    reinterpret_cast<show_t>(mem<uint32_t>(mem<uint32_t>(g.hero) + 0x44))(g.hero, 0, on, false);
    // With some companions the game keeps him visible.
    auto &flags = mem<uint32_t>(g.hero + 4);
    flags = on ? flags | VISIBLE : flags & ~VISIBLE;
}

void pose()
{
    g.posed = true;
    g.camera = var<uint32_t>(0x00959A70);
    g.hero = hero();
    std::memcpy(g.matrix, &mem<uint8_t>(matrix_of(g.camera)), sizeof(g.matrix));
    g.fov = var<float>(0x0095FC5C);
    g.tangent = std::tan(g.fov * 0.5f);
    g.hud_off = var<bool>(0x0095C879);
    var<bool>(0x0095C879) = true;
    g.visible = (mem<uint32_t>(g.hero + 4) & VISIBLE) != 0;
    show_hero(false);
    g.style = modern_look_get_style();
    if (g.style == 0) {
        modern_look_set_style(2);  // the gallery shows the comic look, never the original one
    }
    g.ready = g.saving = false;
    g.frames = 0;
    change(phase::posing);
}

void unpose()
{
    if (!g.posed) {
        return;
    }
    g.posed = g.ready = g.saving = false;
    var<bool>(0x0095C879) = g.hud_off;
    if (modern_look_get_style() != g.style) {
        modern_look_set_style(g.style);
    }
    if (hero() == g.hero && g.hero != 0 && g.visible) {
        show_hero(true);
    }
    if (var<uint32_t>(0x00959A70) == g.camera && mem<uint32_t>(g.camera + 0x14) != 0) {
        std::memcpy(&mem<uint8_t>(matrix_of(g.camera)), g.matrix, sizeof(g.matrix));
        set_fov(g.fov);
        refresh_view();
    }
}

// ---------------------------------------------------------------------------------------------
// Steps

void begin_place()
{
    g.placed = false;
    g.calm = g.tries = 0;
    if (g.next >= COUNT) {
        log_line("%d of %d pictures saved, back to %.1f %.1f %.1f", g.saved, COUNT * VIEWS, precise(g.home.x), precise(g.home.y),
                 precise(g.home.z));
        g.place = g.home;
        g.placed = true;
        put_hero(g.home);
        change(phase::going_home);
        return;
    }

    const auto &l = LANDMARKS[g.next];
    g.view = 0;
    g.place = l.hero;
    if (std::strcmp(l.name, "STULIBERTY") == 0 && !liberty::has_island()) {
        g.place = SOUTH_TIP;
    }
    log_line("%d/%d %s: hero to %.1f %.1f %.1f, loading", g.next + 1, COUNT, l.name, precise(g.place.x), precise(g.place.y),
             precise(g.place.z));
    put_hero(g.place);
    change(phase::loading);
}

void next_place()
{
    ++g.next;
    begin_place();
}

bool wait_for_districts(float dt, float longest)
{
    tcall<void>(0x00556FF0, terrain(), dt);
    g.calm = is_loaded(g.place) && tcall<bool>(0x0053A850, terrain()) ? g.calm + 1 : 0;
    return g.calm >= 10 || g.time > longest;
}

void load(float dt)
{
    const auto &l = LANDMARKS[g.next];
    if (!wait_for_districts(dt, 25)) {
        return;
    }

    if (!g.placed) {
        vec3 ground;
        if (is_loaded(g.place) && ray_down({g.place.x, g.place.y + 1, g.place.z}, 200, ground)) {
            g.place = {ground.x, ground.y + HERO_HEIGHT, ground.z};
            g.placed = true;
            g.calm = 0;
            put_hero(g.place);
            change(phase::loading);
            return;
        }
        if (g.time < 3) {
            return;  // the walls may come a little later than the pictures
        }
        if (++g.tries == 1) {
            g.place = l.eye;
            g.calm = 0;
            log_line("%s: no ground there, trying below the camera", l.name);
            put_hero(g.place);
            change(phase::loading);
        } else {
            log_line("%s: FAILED, no ground for the hero, left out", l.name);
            next_place();
        }
        return;
    }

    daytime::clear_rain();  // shown with the next hour
    const bool hour = daytime::set_hour(l.hour);
    log_line("%s: districts %s after %.1f s, at the landmark %s, hour %.0f %s", l.name, g.calm >= 10 ? "complete" : "NOT complete",
             precise(g.time), is_loaded({l.target.x, 0, l.target.z}) ? "loaded" : "MISSING", precise(l.hour),
             hour ? "set" : "NOT set (is [DayTime] on?)");
    change(phase::settling);
}

void settle()
{
    // Neighbours, cars and people come in, light and sky change
    if (g.time < 6) {
        return;
    }
    const auto at = hero_position();
    log_line("%s: hero %.1f %.1f %.1f, %.1f m from his place, night %.2f rain %.2f", LANDMARKS[g.next].name, precise(at.x), precise(at.y),
             precise(at.z), precise(length(at - g.place)), precise(daytime::now().night), precise(daytime::now().rain));
    pose();
}

void take_pictures()
{
    const auto &l = LANDMARKS[g.next];
    var<bool>(0x0095C879) = true;
    place_camera(l);
    ++g.frames;
    if (g.ready) {
        if (g.time > 20) {
            log_line("%s_%d: FAILED, no picture was drawn", l.name, g.view + 1);
        } else {
            return;
        }
    } else if (g.saving) {
        const auto result = photo_save_result();
        if (result == photo_save::busy && g.time < 20) {
            return;
        }
        const auto view = view_of(l, g.view);
        g.saved += result == photo_save::done;
        log_line("%s_%d: %s, camera %.1f %.1f %.1f to %.1f %.1f %.1f, vertical field of view %.1f (wanted %.0f)", l.name, g.view + 1,
                 result == photo_save::done ? "saved" : "FAILED to save", precise(view.eye.x), precise(view.eye.y), precise(view.eye.z),
                 precise(view.target.x), precise(view.target.y), precise(view.target.z), precise(2 * std::atan(shown_tangent()) / DEGREE),
                 precise(l.fov));
    } else {
        // Distant parts, exposure and shadows need a moment after the camera has jumped.
        if (g.time > (g.view == 0 ? 5.0f : 3.0f) && g.frames > 30) {
            g.ready = true;
            g.time = 0;
        }
        return;
    }

    g.ready = g.saving = false;
    g.frames = 0;
    g.time = 0;
    if (++g.view >= VIEWS) {
        unpose();
        next_place();
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------

namespace landmark_shots {

void configure(bool on)
{
    if (on) {
        g.next = std::clamp(modern_ini::get_int("Photo", "TestLandmarks", 0), 1, static_cast<int>(std::size(LANDMARKS))) - 1;
        g.now = phase::waiting;
        log_line("test run is on, %d landmarks, starts 6 s after a game was loaded", COUNT);
    }
}

bool is_on()
{
    return g.now != phase::off && g.now != phase::finished;
}

bool is_holding()
{
    return g.now == phase::loading || g.now == phase::posing || g.now == phase::going_home;
}

bool step(float dt)
{
    if (!photo_world_is_normal()) {
        if (g.now == phase::posing) {  // a question or the map: again from the same view afterwards
            log_line("%s: interrupted", LANDMARKS[g.next].name);
            unpose();
            change(phase::settling);
        } else if (g.now == phase::waiting || g.now == phase::settling) {
            g.time = 0;
        }
        return false;
    }

    g.time += dt;
    switch (g.now) {
    case phase::waiting:
        if (g.time > 6) {
            g.home = hero_position();
            g.hour = daytime::now().hour;
            log_line("start at %.1f %.1f %.1f, hour %.1f, picture style %d", precise(g.home.x), precise(g.home.y), precise(g.home.z),
                     precise(g.hour), modern_look_get_style());
            begin_place();
        }
        break;
    case phase::loading: load(dt); break;
    case phase::settling: settle(); break;
    case phase::posing: take_pictures(); break;
    case phase::going_home:
        if (wait_for_districts(dt, 25)) {
            put_hero(g.home);
            daytime::set_hour(g.hour);
            log_line("landmarks done");
            change(phase::finished);
        }
        break;
    case phase::off:
    case phase::finished: break;
    }
    return is_holding();
}

void picture(IDirect3DDevice9 *dev)
{
    if (!g.ready || g.now != phase::posing) {
        return;
    }
    if (photo_save_result() == photo_save::busy) {
        return;
    }
    g.ready = false;
    g.saving = true;
    g.time = 0;
    wchar_t name[64]{};
    std::swprintf(name, std::size(name), L"landmark_%hs_%d", LANDMARKS[g.next].name, g.view + 1);
    photo_save_picture(dev, name);
}

}  // namespace landmark_shots
