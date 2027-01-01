// Three things on top of the original swinging:
//   - The boost of the original (square while swinging) gets lines, a gust of wind and vibration. Its strength is not touched.
//     It is noticed by its own timer (0x00958100), which jumps to boost_cooldown.
//   - The faster the hero, the wider the view (camera.cpp), the louder the wind and the softer the outermost edge of the
//     picture (look.cpp). A few faint lines only at the very highest speed. Nothing of it changes his speed.
//   - Good release: jump_state::initiate_from_swing (0x0044ADA0) sets the speed after letting go of the web. Whoever lets go
//     on the way up gets a little more of it, never beyond the limit of the original (0x0091F670, 35 m/s over ground).

#include "speed_feel.h"

#include "controller_ini.h"
#include "hud.h"
#include "photo.h"
#include "render_choice.h"
#include "settings_reload.h"
#include "ui_canvas.h"

#include "../string_hash.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

extern "C" {
extern float modern_render_fov;
extern float modern_render_aspect;
}

namespace {

using ui::vec2;

constexpr const char *SECTION = "SpeedFeel";
constexpr float PI = 3.14159265f;
constexpr int LOCO_SWINGING = 3;

// m/s. Running is about 10, a calm swing 20 to 25, a fast one 35 to 45
constexpr float LINES_FROM = 40;
constexpr float LINES_FULL = 54;
constexpr float BLUR_FROM = 26;
constexpr float BLUR_FULL = 48;
constexpr float WIND_FROM = 12;
constexpr float WIND_FULL = 42;

// Good releases may give at most this much speed
constexpr float BONUS = 0.1f;

constexpr float BOOST_SECONDS = 0.6f;
constexpr float RELEASE_SECONDS = 0.38f;

// The best angle of the flight at the moment of letting go, in degrees above the horizon
constexpr float RISE_FROM = 10;
constexpr float RISE_GOOD = 25;
constexpr float RISE_END = 45;
constexpr float RISE_LATE = 65;

struct config_t {
    float feel = 1;      // lines, wind and view
    bool release = true;
    bool log = false;
};
config_t g_cfg;

struct state_t {
    uint32_t hero = 0;
    float place[3]{};
    float velocity[3]{};
    float speed = 0;    // smoothed
    float timer = 0;    // of the boost
    float lines = 0;    // 0 to 1, eased
    float blur = 0;     // 0 to 1, eased
    float boost = 0;    // seconds left
    float release = 0;  // seconds left
    float quality = 0;  // of the last release
    bool playing = false;
    bool boost_felt = false;
    bool release_felt = false;
    bool release_sound = false;
    float clock = 0;    // for the lines, stands still while paused
};
state_t g;

uint32_t g_set_velocity = 0;
uint32_t g_original_picture = 0;
bool g_wind_known = false;

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string s_path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(s_path.c_str(), "a")) {
        std::fprintf(file, "%10lu [SpeedFeel] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double precise(float f)
{
    return static_cast<double>(f);
}

float ramp(float value, float low, float high)
{
    const float t = std::clamp((value - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

bool differs(float a, float b)
{
    return std::abs(a - b) > 0.0001f;
}

float approach(float value, float goal, float dt, float seconds)
{
    return goal + (value - goal) * std::exp(-dt / seconds);
}

uint32_t hero()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 && mem<int>(world + 0x238) > 0 ? mem<uint32_t>(world + 0x230) : 0;
}

uint32_t call_target(uint32_t address)
{
    if (mem<uint8_t>(address) != 0xE8) {
        return 0;
    }
    return address + 5 + static_cast<uint32_t>(mem<int32_t>(address + 1));
}

// ---------------------------------------------------------------------------------------------
// Good release

float release_quality(const float (&v)[3])
{
    const float speed = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (speed < 10) {
        return 0;
    }
    const float rise = std::asin(std::clamp(v[1] / speed, -1.0f, 1.0f)) * 180 / PI;
    return ramp(rise, RISE_FROM, RISE_GOOD) * (1 - ramp(rise, RISE_END, RISE_LATE));
}

// Single sound of the hero, silent if he does not have it
void play(const char *name, float volume, float pitch)
{
    using play_t = void *(__cdecl *)(void *result, uint32_t name, float volume, float pitch);
    uint32_t result = 0;
    reinterpret_cast<play_t>(0x0060B960)(&result, static_cast<uint32_t>(string_hash{name}.source_hash_code), volume, pitch);
}

// Instead of physics_inode::set_velocity at the end of the calculation for the jump out of the swing. The original has
// already applied its limit and weakened a swing of less than 0.4 seconds.
void __fastcall set_release_velocity(uint32_t physics, void *, const float *velocity, int flag)
{
    using get_t = float *(__fastcall *)(uint32_t, void *, float *);
    using set_t = void(__fastcall *)(uint32_t, void *, const float *, int);

    float v[3]{velocity[0], velocity[1], velocity[2]};
    if (g_cfg.release) {
        float before[3]{};
        reinterpret_cast<get_t>(0x0068B120)(physics, nullptr, before);
        const auto size = [](const float (&a)[3]) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); };
        const float ground = std::hypot(v[0], v[2]);
        const float limit = var<float>(0x0091F670);
        // Weaker without having reached the limit: the swing was too short
        const bool weakened = size(v) < size(before) * 0.95f && ground < limit * 0.99f;
        const float quality = weakened ? 0 : release_quality(before);
        if (quality > 0) {
            const float factor = std::max(std::min(1 + BONUS * quality, ground > 0.1f ? limit / ground : 2.0f), 1.0f);
            for (auto &part : v) {
                part *= factor;
            }
            if (quality > 0.5f) {
                g.release = RELEASE_SECONDS;
                g.quality = quality;
                g.release_felt = true;
                g.release_sound = true;
            }
            if (g_cfg.log) {
                log_line("release: %.1f m/s, %.1f over ground, quality %.2f, factor %.3f", precise(size(before)), precise(ground), precise(quality),
                         precise(factor));
            }
        } else if (g_cfg.log) {
            log_line("release: %.1f m/s, %.1f over ground, no bonus%s", precise(size(before)), precise(ground), weakened ? ", too short" : "");
        }
    }
    reinterpret_cast<set_t>(g_set_velocity)(physics, nullptr, v, flag);
}

// ---------------------------------------------------------------------------------------------
// Wind of the original (0x00556210): silent at the first speed, full at the second one

struct wind_t {
    float from = 20;
    float full = 60;
    float step = 0.05f;  // change of volume and pitch per picture
};

void set_wind(const wind_t &wind)
{
    static wind_t s_last;
    auto &from = var<float>(0x00921D58);
    auto &full = var<float>(0x00921D5C);
    if (!g_wind_known || differs(from, s_last.from) || differs(full, s_last.full)) {
        return;  // a script has chosen something else
    }
    s_last = wind;
    from = wind.from;
    full = wind.full;
    var<float>(0x00921D6C) = wind.step;
}

void update_wind(float dt)
{
    if (g_cfg.feel <= 0 || !g.playing) {
        set_wind({});
        return;
    }
    // A gust: for a moment as if he was much faster
    const float gust = std::max(ramp(g.boost, 0, BOOST_SECONDS * 0.7f), 0.7f * ramp(g.release, 0, RELEASE_SECONDS));
    const float part = std::min(g_cfg.feel, 1.0f);
    const float from = 20 + (WIND_FROM - 20) * part;
    const float full = 60 + (WIND_FULL - 60) * part;
    set_wind({from - 14 * gust, full - 22 * gust, std::clamp((gust > 0 ? 6.0f : 3.0f) * dt, 0.005f, 0.3f)});
}

// ---------------------------------------------------------------------------------------------

// The player sees the city through the camera behind the hero, no cutscene or comic panel
bool follows_hero()
{
    const auto game = var<uint32_t>(0x009682E0);
    const auto camera = var<uint32_t>(0x00959A70);
    if (game == 0 || camera == 0 || mem<uint32_t>(game + 0x50) == 0) {
        return false;
    }
    using function_t = uint32_t(__fastcall *)(uint32_t, void *, int);
    return reinterpret_cast<function_t>(0x00514A50)(game, nullptr, 0) == camera;
}

void calm_down()
{
    g.speed = g.lines = g.blur = g.boost = g.release = 0;
    g.boost_felt = g.release_felt = g.release_sound = false;
    std::fill(std::begin(g.velocity), std::end(g.velocity), 0.0f);
}

void update(float real)
{
    const auto h = hero();
    const auto controller = h != 0 ? mem<uint32_t>(h + 0x8C) : 0;
    const auto matrix = h != 0 ? mem<uint32_t>(h + 0x14) : 0;
    const bool was_playing = g.playing;
    g.playing = controller != 0 && matrix != 0 && photo_in_normal_play() && follows_hero();
    const auto &timer = var<float>(0x00958100);
    if (!g.playing) {
        g.timer = timer;
        if (h != g.hero) {
            g.hero = 0;
            calm_down();
        }
        update_wind(real);
        return;
    }

    const auto *place = &mem<float>(matrix + 0x30);
    const float dt = std::clamp(var<float>(0x009682D0), 0.0f, 0.1f);
    if (h != g.hero) {
        g.hero = h;
        g.timer = timer;
        calm_down();
    } else if (was_playing && dt > 0.0001f) {
        float now[3];
        float square = 0;
        for (int i = 0; i < 3; ++i) {
            now[i] = (place[i] - g.place[i]) / dt;
            square += now[i] * now[i];
        }
        if (square < 120.0f * 120.0f) {  // otherwise he was put somewhere else
            for (int i = 0; i < 3; ++i) {
                g.velocity[i] = approach(g.velocity[i], now[i], dt, 0.08f);
            }
        } else {
            calm_down();
        }
    }
    std::copy(place, place + 3, g.place);
    g.speed = std::sqrt(g.velocity[0] * g.velocity[0] + g.velocity[1] * g.velocity[1] + g.velocity[2] * g.velocity[2]);

    if (timer > g.timer + 0.3f && mem<int>(controller + 0x0C) == LOCO_SWINGING) {
        g.boost = BOOST_SECONDS;
        g.boost_felt = true;
        if (g_cfg.log) {
            log_line("boost at %.1f m/s", precise(g.speed));
        }
    }
    g.timer = timer;

    if (std::exchange(g.release_sound, false)) {
        play("WebZip_1", 0.35f + 0.2f * g.quality, 1.35f);
    }

    g.clock += dt;
    g.boost = std::max(g.boost - dt, 0.0f);
    g.release = std::max(g.release - dt, 0.0f);
    // Noir is calm: no lines, half the blur
    const bool calm = render_choice::shown_style() == render_choice::STYLE_NOIR;
    const float push = ramp(g.boost, 0, BOOST_SECONDS) * ramp(g.speed, 30, LINES_FROM);
    const float lines = calm ? 0.0f : std::min(ramp(g.speed, LINES_FROM, LINES_FULL) + 0.3f * push, 1.0f);
    g.lines = approach(g.lines, lines, dt, lines > g.lines ? 0.35f : 0.7f);
    const float blur = (calm ? 0.5f : 1.0f) * std::min(ramp(g.speed, BLUR_FROM, BLUR_FULL) + 0.3f * push, 1.0f);
    g.blur = approach(g.blur, blur, dt, blur > g.blur ? 0.25f : 0.5f);
    update_wind(dt);
}

// ---------------------------------------------------------------------------------------------
// Picture

// Even numbers from 0 to 1
float random_part(uint32_t a, uint32_t b)
{
    uint32_t x = a * 0x9E3779B1u ^ (b + 1) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    x *= 0x297A2D39u;
    x ^= x >> 15;
    return static_cast<float>(x & 0xFFFF) / 65535.0f;
}

// Stroke of a brush: thick above, a point below. outlined: paper with an ink edge, otherwise white for a colour of the caller
IDirect3DTexture9 *paint_stroke(IDirect3DDevice9 *dev, bool outlined)
{
    constexpr int W = 32;
    constexpr int H = 256;
    IDirect3DTexture9 *texture = nullptr;
    if (FAILED(IDirect3DDevice9_CreateTexture(dev, W, H, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr))) {
        return nullptr;
    }
    D3DLOCKED_RECT locked{};
    if (FAILED(IDirect3DTexture9_LockRect(texture, 0, &locked, nullptr, 0))) {
        IDirect3DTexture9_Release(texture);
        return nullptr;
    }
    for (int y = 0; y < H; ++y) {
        auto *row = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(locked.pBits) + y * locked.Pitch);
        const float t = (static_cast<float>(y) + 0.5f) / H;
        const float half = (W * 0.5f - 2) * std::pow(1 - t, 0.8f) * std::min(t / 0.06f, 1.0f);
        const float bend = std::sin(t * 7 + 0.6f) * 0.7f;  // drawn by hand
        for (int x = 0; x < W; ++x) {
            const float off = std::abs(static_cast<float>(x) + 0.5f - W * 0.5f - bend * (1 - t));
            const float cover = std::clamp(half - off + 0.5f, 0.0f, 1.0f);
            const float inner = outlined ? std::clamp(half * 0.6f - off + 0.5f, 0.0f, 1.0f) : 1.0f;
            const auto gray = static_cast<uint32_t>(12 + 243 * inner);
            row[x] = static_cast<uint32_t>(cover * 255) << 24 | gray << 16 | gray << 8 | gray;
        }
    }
    IDirect3DTexture9_UnlockRect(texture, 0);
    return texture;
}

struct strokes_t {
    IDirect3DTexture9 *ink = nullptr;
    IDirect3DTexture9 *paper = nullptr;
};

const strokes_t &strokes()
{
    static strokes_t s_strokes;
    static bool s_tried = false;
    if (auto *dev = ui::device(); !s_tried && dev != nullptr) {
        s_tried = true;
        s_strokes.ink = paint_stroke(dev, false);
        s_strokes.paper = paint_stroke(dev, true);
    }
    return s_strokes;
}

void stroke(ui::canvas &p, IDirect3DTexture9 *texture, vec2 thick, vec2 point, float width, uint32_t color)
{
    static constexpr vec2 UV[4]{{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    const float x = point.x - thick.x;
    const float y = point.y - thick.y;
    const float size = std::max(std::hypot(x, y), 0.001f);
    const vec2 side{-y / size * width * 0.5f, x / size * width * 0.5f};
    const vec2 corners[4]{{thick.x - side.x, thick.y - side.y}, {thick.x + side.x, thick.y + side.y},
                          {point.x - side.x, point.y - side.y}, {point.x + side.x, point.y + side.y}};
    p.image(texture, corners, UV, color);
}

// How far it is from the middle to the edge of the picture in this direction
float to_edge(vec2 middle, vec2 way, float width, float height)
{
    const float x = way.x > 0 ? (width - middle.x) / way.x : way.x < 0 ? -middle.x / way.x : 1e9f;
    const float y = way.y > 0 ? (height - middle.y) / way.y : way.y < 0 ? -middle.y / way.y : 1e9f;
    return std::min(x, y);
}

// The hero in the picture and the size of a metre there
bool project_hero(const ui::canvas &p, vec2 &out, float &metre)
{
    const auto camera = var<uint32_t>(0x00959A70);
    const auto m = camera != 0 ? mem<uint32_t>(camera + 0x14) : 0;
    if (m == 0) {
        return false;
    }
    const auto dot = [m](uint32_t row, const float (&a)[3]) {
        const auto *r = &mem<float>(m + row * 0x10);
        return a[0] * r[0] + a[1] * r[1] + a[2] * r[2];
    };
    const auto *eye = &mem<float>(m + 0x30);
    const float way[3]{g.place[0] - eye[0], g.place[1] - eye[1], g.place[2] - eye[2]};
    const float z = dot(2, way);
    if (z < 0.5f) {
        return false;
    }
    const bool patched = std::abs(modern_render_fov - 1.0f) > 0.0001f || std::abs(modern_render_aspect - 1.0f) > 0.0001f;
    const float fov = patched ? modern_render_fov : var<float>(0x0095FC5C);
    const float tan_x = std::tan(std::clamp(fov, 0.1f, 3.0f) * 0.5f);
    const float tan_y = tan_x / (patched ? std::max(modern_render_aspect, 0.1f) : 4.0f / 3);
    out = {(dot(0, way) / (z * tan_x) * 0.5f + 0.5f) * p.width, (0.5f - dot(1, way) / (z * tan_y) * 0.5f) * p.height};
    metre = p.height * 0.5f / (z * tan_y);
    return true;
}

// Lines at the edge that point to the middle. Every line lives for a moment of its own and moves outwards meanwhile, so
// nothing flickers and nothing covers the hero.
void draw_lines(ui::canvas &p, float amount, float strong)
{
    constexpr int COUNT = 18;
    vec2 him;
    float metre = 0;
    const bool seen = project_hero(p, him, metre);
    const vec2 middle{p.width * 0.5f, p.height * 0.47f};
    const float u = p.height / 1080;
    const float full = p.alpha;
    for (uint32_t i = 0; i < COUNT; ++i) {
        // The lines come one after the other as the amount rises
        const float own = std::clamp(amount * 1.25f - 0.25f * random_part(i, 7) - static_cast<float>(i) / COUNT * 0.9f, 0.0f, 0.25f) * 4;
        if (own <= 0.02f) {
            continue;
        }
        const float life = 0.4f + 0.3f * random_part(i, 3);
        const float at = g.clock / life + random_part(i, 5);
        const auto turn = static_cast<uint32_t>(at);
        const float t = at - static_cast<float>(turn);
        // Spread evenly with a little disorder. Fewer above and below the hero, there the road and the sky matter
        const float angle = (static_cast<float>((i * 17) % COUNT) + 0.9f * random_part(i, turn * 3 + 11)) / COUNT * 2 * PI;
        const vec2 way{std::cos(angle), std::sin(angle)};
        const float edge = to_edge(middle, way, p.width, p.height);
        const float reach = (0.05f + 0.07f * random_part(i, turn * 3 + 12)) * (0.7f + 0.3f * amount) * p.height;
        const float inner = edge - reach * (1 - 0.75f * t);
        const float width = (3 + 3 * random_part(i, turn * 3 + 13)) * u;
        if (seen && std::hypot(middle.x + way.x * inner - him.x, middle.y + way.y * inner - him.y) < 1.8f * metre) {
            continue;  // never over the figure
        }
        const float outer = edge + 30 * u;
        p.alpha = full * own * (0.26f + 0.2f * strong) * std::min(t / 0.35f, 1.0f) * std::min((1 - t) / 0.5f, 1.0f);
        stroke(p, strokes().ink, {middle.x + way.x * outer, middle.y + way.y * outer},
               {middle.x + way.x * inner, middle.y + way.y * inner}, width, ui::PAPER);
    }
    p.alpha = full;
}

// Lies below everything else of the HUD
void draw(ui::canvas &p)
{
    if (!g.playing || strokes().ink == nullptr || strokes().paper == nullptr) {
        return;
    }
    if (g_cfg.feel > 0 && g.lines > 0.01f) {
        draw_lines(p, g.lines * std::min(g_cfg.feel, 1.0f), std::max(g_cfg.feel - 1, 0.0f));
    }
}

// Between two pictures, also in menus
void __cdecl finish_picture()
{
    reinterpret_cast<void(__cdecl *)()>(g_original_picture)();
    static LARGE_INTEGER s_frequency{};
    static LARGE_INTEGER s_last{};
    if (s_frequency.QuadPart == 0) {
        QueryPerformanceFrequency(&s_frequency);
    }
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    const double passed = static_cast<double>(now.QuadPart - s_last.QuadPart) / static_cast<double>(s_frequency.QuadPart);
    s_last = now;
    update(static_cast<float>(std::clamp(passed, 0.0, 0.1)));
}

void read_config()
{
    using namespace modern_ini;
    g_cfg.feel = std::clamp(get_float(SECTION, "Speed", 100), 0.0f, 200.0f) * 0.01f;
    g_cfg.release = get_int(SECTION, "GoodRelease", 1) != 0;
    g_cfg.log = get_int(SECTION, "Log", 0) != 0;
}

}  // namespace

namespace speed_feel {

float field_of_view()
{
    return 0.13f * std::min(std::clamp(modern_ini::get_float(SECTION, "Speed", 100), 0.0f, 200.0f) * 0.01f, 1.4f);
}

float edge_blur()
{
    return g.playing ? g.blur * g_cfg.feel : 0.0f;
}

bool take_boost()
{
    return std::exchange(g.boost_felt, false) && g_cfg.feel > 0;
}

bool take_release()
{
    return std::exchange(g.release_felt, false);
}

}  // namespace speed_feel

void reload::speed_feel()
{
    read_config();
    reload::camera();
}

void speed_feel_patch()
{
    read_config();

    constexpr uint32_t PICTURE = 0x0076E999;
    if (call_target(PICTURE) == 0) {
        log_line("unknown USM.exe, nothing changed");
        return;
    }
    g_original_picture = call_target(PICTURE);
    REDIRECT(PICTURE, finish_picture);

    g_wind_known = !differs(var<float>(0x00921D58), 20) && !differs(var<float>(0x00921D5C), 60) && !differs(var<float>(0x00921D6C), 0.05f);

    constexpr uint32_t RELEASE = 0x0044B08D;
    static constexpr uint8_t BEFORE[]{0x6A, 0x00, 0x8D, 0x54, 0x24, 0x2C, 0x52, 0x8B, 0xCF};  // push 0; lea edx, [esp+2C]; push edx; mov ecx, edi
    if (modern_ini::bytes_match(RELEASE - sizeof(BEFORE), BEFORE, sizeof(BEFORE)) && call_target(RELEASE) != 0) {
        g_set_velocity = call_target(RELEASE);
        REDIRECT(RELEASE, set_release_velocity);
    } else {
        log_line("unknown code at the release, it stays original");
    }

    ui::prepare();
    hud_set_under_layer(draw);
}
