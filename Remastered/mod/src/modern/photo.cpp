// Photo mode
//
// The simulation step of the game (game::frame_advance) is left out while the mode is active, everything else
// (pictures, input, loading of the surroundings) goes on. So nothing in the world changes and only the camera,
// the field of view, the switch of the HUD and the sounds have to be put back at the end.

#include "photo.h"

#include "battle_damage.h"

#include "face_expression.h"
#include "arena.h"
#include "landmark_shots.h"
#include "rich_text.h"
#include "stats.h"
#include "suits.h"

#include "controller.h"
#include "controller_ini.h"
#include "pad_names.h"
#include "menu_shared.h"
#include "func_wrapper.h"
#include "language.h"
#include "look_menu.h"
#include "render_choice.h"
#include "ui_canvas.h"
#include "utility.h"
#include "variable.h"
#include "settings_reload.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

extern "C" {
extern float modern_render_fov;  // render.cpp
extern float modern_render_aspect;
}

namespace {

constexpr const char *SECTION = "Photo";
constexpr float PI = 3.14159265f;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Photo] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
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

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

// ---------------------------------------------------------------------------------------------
// Vectors. World of the game: x to the right, y up, z forward (left-handed), metres.

struct vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

vec3 operator+(vec3 a, vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
vec3 operator-(vec3 a, vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
vec3 operator*(vec3 a, float f) { return {a.x * f, a.y * f, a.z * f}; }
float dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(vec3 a) { return std::sqrt(dot(a, a)); }

struct axes {
    vec3 right;
    vec3 up;
    vec3 forward;
};

axes make_axes(float yaw, float pitch, float roll)
{
    const float cy = std::cos(yaw), sy = std::sin(yaw);
    const float cp = std::cos(pitch), sp = std::sin(pitch);
    const float cr = std::cos(roll), sr = std::sin(roll);
    const vec3 right{cy, 0, -sy};
    const vec3 up{-sy * sp, cp, -cy * sp};
    return {right * cr + up * sr, up * cr - right * sr, {sy * cp, sp, cy * cp}};
}

void find_angles(vec3 up, vec3 forward, float &yaw, float &pitch, float &roll)
{
    yaw = std::atan2(forward.x, forward.z);
    pitch = std::asin(std::clamp(forward.y, -1.0f, 1.0f));
    const auto level = make_axes(yaw, pitch, 0);
    roll = std::atan2(-dot(up, level.right), dot(up, level.up));
}

// ---------------------------------------------------------------------------------------------

struct settings {
    int key = VK_F10;
    std::vector<std::string> pad;
    bool clicks = false;  // L3 + R3: known to controller.cpp, also ends the mode
    float speed = 6;
    float max_distance = 25;
    float mouse = 1;
    bool invert_y = false;
    bool collision = true;
    float blur = 1;
    bool help = true;
    bool mute = true;
};

settings g_cfg;

int parse_key(const std::string &text)
{
    if (text.empty()) {
        return 0;
    }
    if ((text[0] == 'F' || text[0] == 'f') && text.size() > 1) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 24 ? VK_F1 + number - 1 : 0;
    }
    if (text.size() == 1 && std::isalpha(static_cast<unsigned char>(text[0])) != 0) {
        return std::toupper(static_cast<unsigned char>(text[0]));
    }
    const int number = std::atoi(text.c_str());
    return number > 0 && number < 256 ? number : 0;
}

void read_config()
{
    using namespace modern_ini;
    const auto range = [](const char *key, float def, float low, float high) {
        return std::clamp(get_float(SECTION, key, def), low, high);
    };
    g_cfg.key = parse_key(get_string(SECTION, "Key", "F10"));
    g_cfg.speed = range("Speed", 6, 0.5f, 30);
    g_cfg.max_distance = range("MaxDistance", 25, 2, 60);
    g_cfg.mouse = range("MouseSensitivity", 1, 0.1f, 5);
    g_cfg.invert_y = get_int(SECTION, "InvertY", 0) != 0;
    g_cfg.collision = get_int(SECTION, "Collision", 1) != 0;
    g_cfg.blur = range("BlurStrength", 100, 0, 200) * 0.01f;
    g_cfg.help = get_int(SECTION, "Help", 1) != 0;
    g_cfg.mute = get_int(SECTION, "Mute", 1) != 0;

    std::string name;
    for (const char c : get_string(SECTION, "Pad", "l3+r3") + "+") {
        if (c == '+') {
            if (!name.empty() && name != "0" && name != "none") {
                g_cfg.pad.push_back(name);
            }
            name.clear();
        } else if (c != ' ') {
            name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Input

enum command {
    CMD_TOGGLE, CMD_LEAVE, CMD_SHOOT, CMD_STYLE, CMD_STYLE_BACK, CMD_BLUR, CMD_HELP, CMD_RESET, CMD_SUIT, CMD_SUIT_BACK, CMD_WEAR, CMD_MASK, CMD_ARMS, CMD_DAMAGE, CMD_FACE, CMD_WEAKER, CMD_STRONGER, CMD_KEEP_STYLE, CMD_COUNT
};

struct input_t {
    bool down[CMD_COUNT]{};
    bool pressed[CMD_COUNT]{};
    vec3 move;        // right, up, forward: -1..1
    float yaw = 0;    // radians
    float pitch = 0;
    float roll = 0;   // -1..1
    float zoom = 0;   // > 0 narrower, in steps of the wheel
    float focus = 0;  // -1..1
    bool fast = false;
    bool slow = false;
};

struct reader_t {
    bool down[CMD_COUNT]{};
    bool pad_blur = false;       // square is held
    bool pad_blur_used = false;  // for the distance, so it does not switch
    bool pad_keep = false;
    bool pad_face = false;       // the same for the right stick
    bool pad_wear = false;       // triangle was pressed together with square
    bool pad_damage = false;  // the same for cross
    bool pad_last = false;       // for the names in the help
};

reader_t g_reader;

bool window_is_active()
{
    const auto window = var<HWND>(0x00971F98);
    return window != nullptr && GetForegroundWindow() == window;
}

bool key_down(int key)
{
    return key != 0 && (GetAsyncKeyState(key) & 0x8000) != 0;
}

bool pad_combination()
{
    if (g_cfg.clicks) {
        return gamepad_combination_down();
    }
    return !g_cfg.pad.empty() && std::all_of(g_cfg.pad.begin(), g_cfg.pad.end(), [](const std::string &name) {
        return gamepad_button_down(name.c_str());
    });
}

bool mouse_is_scaled()
{
    // render.cpp (MouseFix) turns the movement into "per 1/30 s"
    int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void *>(0x0081D24B), 4);
    return 0x0081D24Fu + static_cast<uint32_t>(rel) != 0x00820C70u;
}

// The keys have to be read in every step, otherwise a key that is held already would count as pressed.
input_t read_input(float dt, bool active)
{
    input_t in;
    const bool front = window_is_active();
    const auto key = [front](int code) { return front && key_down(code); };
    const auto pad = [](const char *name) { return gamepad_button_down(name); };

    // Other combinations than L3 + R3 only start the mode, their buttons have other tasks there
    in.down[CMD_TOGGLE] = key(g_cfg.key) || ((!active || g_cfg.clicks) && pad_combination());
    if (active) {
        const auto axis = [](bool less, bool more) { return (more ? 1.0f : 0.0f) - (less ? 1.0f : 0.0f); };
        in.move = {axis(key('A'), key('D')), axis(key('Q'), key('E')), axis(key('S'), key('W'))};
        in.roll = axis(key('R'), key('F'));
        in.zoom = axis(key(VK_NEXT), key(VK_PRIOR)) * dt * 8;
        in.focus = axis(key('N'), key('M'));
        in.fast = key(VK_SHIFT);
        in.slow = key(VK_MENU) || key(VK_CONTROL);
        in.down[CMD_LEAVE] = key(VK_ESCAPE);
        in.down[CMD_SHOOT] = key(VK_RETURN) || key(VK_LBUTTON);
        in.down[CMD_STYLE] = (key(VK_TAB) && !key(VK_MENU)) || key(VK_RBUTTON);
        in.down[CMD_WEAKER] = key('U');
        in.down[CMD_STRONGER] = key('I');
        in.down[CMD_KEEP_STYLE] = key('O') || key(VK_MBUTTON);
        in.down[CMD_BLUR] = key('B');
        in.down[CMD_HELP] = key('H');
        in.down[CMD_RESET] = key(VK_BACK);
        in.down[CMD_SUIT] = key('K');
        in.down[CMD_SUIT_BACK] = key('J');
        in.down[CMD_WEAR] = key('L');
        in.down[CMD_MASK] = key('G');
        in.down[CMD_ARMS] = key('T');
        in.down[CMD_DAMAGE] = key('V');
        in.down[CMD_FACE] = key('X');
        bool keys_used = length(in.move) > 0 || std::any_of(std::begin(in.down) + 1, std::end(in.down), [](bool b) { return b; });

        if (const auto input = var<uint32_t>(0x00987948); front && input != 0) {
            const float unit = 0.0022f * g_cfg.mouse * (mouse_is_scaled() ? 30 * dt : 1.0f);
            in.yaw = static_cast<float>(mem<LONG>(input + 0x4C4)) * unit;
            in.pitch = -static_cast<float>(mem<LONG>(input + 0x4C8)) * unit;
            in.zoom += static_cast<float>(mem<LONG>(input + 0x4CC)) / 120.0f;
            keys_used = keys_used || std::abs(in.yaw) + std::abs(in.pitch) > 0.01f;
        }

        if (g_cfg.invert_y) {
            in.pitch = -in.pitch;
        }

        float sticks[4]{};
        float l2 = 0;
        float r2 = 0;
        if (gamepad_axes(sticks, l2, r2)) {
            const bool holds_blur = pad("square");
            const float cross_up = axis(pad("dpad_down"), pad("dpad_up"));
            const float cross_right = axis(pad("dpad_left"), pad("dpad_right"));
            const bool combination = pad_combination();
            in.move = in.move + vec3{sticks[0], holds_blur ? 0.0f : r2 - l2, sticks[1]};  // with Square both are for the strength of the style
            gamepad_options options;
            gamepad_get_options(options);
            in.yaw += (options.invert_x ? -sticks[2] : sticks[2]) * 2.2f * dt;
            in.pitch += (options.invert_y ? -sticks[3] : sticks[3]) * 1.8f * dt;
            in.roll += holds_blur ? 0.0f : axis(pad("l1"), pad("r1"));
            g_reader.pad_wear = pad("triangle") && (holds_blur || g_reader.pad_wear);  // until it is let go
            if (holds_blur) {
                in.focus += cross_up;
                in.down[CMD_SUIT] = in.down[CMD_SUIT] || cross_right > 0;
                in.down[CMD_SUIT_BACK] = in.down[CMD_SUIT_BACK] || cross_right < 0;
                in.down[CMD_DAMAGE] = in.down[CMD_DAMAGE] || pad("cross");
                in.down[CMD_WEAR] = in.down[CMD_WEAR] || pad("triangle");
                in.down[CMD_WEAKER] = in.down[CMD_WEAKER] || l2 > 0.5f;
                in.down[CMD_STRONGER] = in.down[CMD_STRONGER] || r2 > 0.5f;
                in.down[CMD_KEEP_STYLE] = in.down[CMD_KEEP_STYLE] || pad("circle");
                g_reader.pad_keep = pad("circle") || g_reader.pad_keep;
                g_reader.pad_blur_used = g_reader.pad_blur_used || l2 > 0.5f || r2 > 0.5f || pad("circle");
                const bool arms = suits::wears_arms_costume();  // otherwise both are for the mask
                in.down[CMD_MASK] = in.down[CMD_MASK] || pad("r1") || (pad("l1") && !arms);
                in.down[CMD_ARMS] = in.down[CMD_ARMS] || (pad("l1") && arms);
                in.down[CMD_FACE] = in.down[CMD_FACE] || gamepad_click_down("r3");
                g_reader.pad_face = gamepad_click_down("r3") || g_reader.pad_face;
                g_reader.pad_blur_used = g_reader.pad_blur_used || gamepad_click_down("r3");
                g_reader.pad_blur_used = g_reader.pad_blur_used || std::abs(cross_up) + std::abs(cross_right) > 0 || pad("triangle") || pad("r1") || pad("l1") || pad("cross");
                g_reader.pad_damage = pad("cross") || g_reader.pad_damage;
            } else if (!combination) {
                in.zoom += cross_up * dt * 8;
                in.down[CMD_STYLE] = in.down[CMD_STYLE] || cross_right > 0;
                in.down[CMD_STYLE_BACK] = cross_right < 0;
            }
            // Switches when it is let go, it is also held to change the distance
            if (!holds_blur && g_reader.pad_blur && !g_reader.pad_blur_used) {
                in.pressed[CMD_BLUR] = true;
            }
            if (!holds_blur) {
                g_reader.pad_blur_used = false;
            }
            g_reader.pad_blur = holds_blur;
            in.fast = in.fast || gamepad_click_down("l3");
            g_reader.pad_keep = pad("circle") && g_reader.pad_keep;  // until it is let go
            in.down[CMD_LEAVE] = in.down[CMD_LEAVE] || (pad("circle") && !g_reader.pad_keep);
            g_reader.pad_damage = pad("cross") && g_reader.pad_damage;  // until it is let go
            in.down[CMD_SHOOT] = in.down[CMD_SHOOT] || (pad("cross") && !g_reader.pad_damage);
            in.down[CMD_HELP] = in.down[CMD_HELP] || (pad("triangle") && !g_reader.pad_wear);
            g_reader.pad_face = gamepad_click_down("r3") && g_reader.pad_face;  // until it is let go
            in.down[CMD_RESET] = in.down[CMD_RESET] || (gamepad_click_down("r3") && !g_reader.pad_face);

            const float used = std::abs(sticks[0]) + std::abs(sticks[1]) + std::abs(sticks[2]) + std::abs(sticks[3]) + l2 + r2;
            if (keys_used) {
                g_reader.pad_last = false;
            } else if (used > 0.3f || pad("cross") || holds_blur || pad("triangle") || std::abs(cross_up) + std::abs(cross_right) > 0) {
                g_reader.pad_last = true;
            }
        } else {
            g_reader.pad_last = false;
        }

        in.roll = std::clamp(in.roll, -1.0f, 1.0f);
        const float size = length(in.move);
        if (size > 1) {
            in.move = in.move * (1 / size);
        }
    }

    for (int i = 0; i < CMD_COUNT; ++i) {
        in.pressed[i] = in.pressed[i] || (in.down[i] && !g_reader.down[i]);
        g_reader.down[i] = in.down[i];
    }
    return in;
}

// ---------------------------------------------------------------------------------------------
// State of the game

uint32_t game()
{
    return var<uint32_t>(0x009682E0);
}

uint32_t view_camera()
{
    return tcall<uint32_t>(0x00514A50, game(), 0);
}

uint32_t hero()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 ? mem<uint32_t>(world + 0x230) : 0;
}

// Position of an entity. The flag tells that its absolute matrix is out of date.
uint32_t matrix_of(uint32_t entity)
{
    if ((mem<uint32_t>(entity + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    return mem<uint32_t>(entity + 0x14);
}

// The player controls the hero and sees him with the normal camera: no menu, cutscene, question or loading
bool in_normal_play()
{
    const auto g = game();
    if (g == 0 || !mem<bool>(g + 0x168) || mem<bool>(g + 0x16C) || mem<bool>(g + 0x16D) || mem<bool>(g + 0x172)) {
        return false;
    }
    for (const uint32_t flag : {0x161u, 0x162u, 0x164u, 0x165u, 0x167u}) {
        if (mem<bool>(g + flag)) {
            return false;
        }
    }

    const auto last = mem<uint32_t>(g + 0x74);  // end of the list of processes
    if (last == 0 || last == mem<uint32_t>(g + 0x70)) {
        return false;
    }
    const auto table = mem<uint32_t>(last - 0x14);
    const auto index = mem<int>(last - 0x10);
    if (table == 0 || index < 0 || index >= mem<int>(last - 0x0C) || mem<int>(table + static_cast<uint32_t>(index) * 4) != 6) {
        return false;
    }

    const auto scene = ccall<uint32_t>(0x007411C0);
    if (scene == 0 || mem<bool>(scene + 0xE1) || mem<bool>(scene + 0xE2) || ccall<uint32_t>(0x00731150, 0) != 0) {
        return false;
    }

    if (hero() == 0 || mem<uint32_t>(hero() + 0x14) == 0) {
        return false;
    }

    if (const auto menu = var<uint32_t>(0x00937B1C); menu != 0 && tcall<bool>(0x0060C160, menu)) {
        return false;
    }
    if (const auto menu = var<uint32_t>(0x00937B20); menu != 0 && tcall<bool>(0x0060C230, menu)) {
        return false;
    }
    // Large map
    if (const auto front = var<uint32_t>(0x00937B18); front != 0) {
        const auto map = mem<uint32_t>(front + 0x44);
        if (map != 0 && (mem<bool>(map + 0x5C3) || mem<bool>(map + 0x5C4))) {
            return false;
        }
    }
    if (const auto missions = var<uint32_t>(0x00968518); missions != 0 && mem<float>(missions + 0xF4) > 0.01f) {
        return false;  // black picture of a mission
    }

    const auto camera = var<uint32_t>(0x00959A70);
    return camera != 0 && view_camera() == camera && mem<uint32_t>(camera + 0x14) != 0;
}

// ---------------------------------------------------------------------------------------------
// Camera

enum class phase { off, active, letting_go };

struct photo_t {
    phase now = phase::off;
    float wait = 0;  // letting_go: seconds left
    // What has to be put back
    uint32_t camera = 0;
    uint32_t hero = 0;
    std::array<uint8_t, 64> matrix{};
    float fov = 1;
    bool hud_off = false;
    int style = 0;
    int strength = 100;
    // The free camera
    vec3 position;
    vec3 speed;
    float yaw = 0, pitch = 0, roll = 0;
    float zoom = 1;    // tangent compared with the start
    float start[3]{};  // yaw, pitch, roll
    vec3 start_position;
    float limit = 0;
    bool blur = false;
    float focus = 0;  // 0 = hero
    bool help = true;
    float flash = 0;
    float note = 0;
    bool shoot = false;
    bool saved = false;
    std::string suit_note;
    float suit_note_time = 0;
};

photo_t g_photo;

vec3 hero_position()
{
    return mem<vec3>(matrix_of(g_photo.hero) + 0x30);
}

bool region_is_loaded(vec3 position)
{
    const auto world = var<uint32_t>(0x0095C770);
    const auto terrain = mem<uint32_t>(world + 0x1AC);
    if (terrain == 0) {
        return false;
    }
    const auto region = tcall<uint32_t>(0x0052DFF0, terrain, &position, 0u);
    return region != 0 && (mem<uint32_t>(region + 0x50) & 0x10) != 0;
}

bool line_is_blocked(vec3 from, vec3 to, vec3 &point)
{
    vec3 normal{};
    uint32_t region = 0;
    uint32_t entity = 0;
    uint32_t box = 0;
    return length(to - from) > 1e-4f &&
           ccall<bool>(0x005C4DD0, &from, &to, var<uint32_t>(0x00960070), var<uint32_t>(0x00960064), &point, &normal, &region, &entity, &box, false);
}

// Goes from a to b and stays 30 cm away from walls, floor and figures
vec3 move_through_world(vec3 a, vec3 b)
{
    constexpr float RADIUS = 0.3f;
    if (g_cfg.collision && var<uint32_t>(0x00960070) != 0 && var<uint32_t>(0x00960064) != 0 &&
        var<uint32_t>(0x00960074) != 0 && var<uint32_t>(0x00960050) != 0) {
        vec3 point{};
        if (line_is_blocked(a, b, point)) {
            return a;
        }

        for (int i = 0;; ++i) {
            vec3 normal{};
            uint32_t entity = 0;
            uint32_t box = 0;
            if (!ccall<bool>(0x005B9F30, &b, RADIUS, var<uint32_t>(0x00960074), var<uint32_t>(0x00960050), &point, &normal, &entity, &box)) {
                break;
            }
            const auto away = b - point;
            const float distance = length(away);
            if (i == 5 || distance < 1e-3f || distance > RADIUS) {
                return a;
            }
            b = b + away * ((RADIUS + 0.01f - distance) / distance);
        }

        // Pushed out on the other side
        if (line_is_blocked(a, b, point)) {
            return a;
        }
    }

    return !region_is_loaded(b) && region_is_loaded(a) ? a : b;
}

vec3 stay_near(vec3 position, vec3 middle, float limit)
{
    const auto offset = position - middle;
    const float distance = length(offset);
    return distance > limit ? middle + offset * (limit / distance) : position;
}

float current_fov()
{
    return 2 * std::atan(std::tan(g_photo.fov * 0.5f) * g_photo.zoom);
}

// The game takes the field of view from the camera for every picture (0x0073A278).
void set_fov(float fov)
{
    using set_t = void(__fastcall *)(uint32_t, uint32_t, float);
    reinterpret_cast<set_t>(mem<uint32_t>(mem<uint32_t>(g_photo.camera) + 0x29C))(g_photo.camera, 0, fov);
    ccall<void>(0x0053FFF0, fov);
}

void refresh_view()
{
    using adjust_t = void(__fastcall *)(uint32_t, uint32_t, bool);
    const auto table = mem<uint32_t>(g_photo.camera);
    reinterpret_cast<adjust_t>(mem<uint32_t>(table + 0x298))(g_photo.camera, 0, false);
}

void place_camera()
{
    const auto matrix = matrix_of(g_photo.camera);
    const auto a = make_axes(g_photo.yaw, g_photo.pitch, g_photo.roll);
    mem<vec3>(matrix) = a.right;
    mem<vec3>(matrix + 0x10) = a.up;
    mem<vec3>(matrix + 0x20) = a.forward;
    mem<vec3>(matrix + 0x30) = g_photo.position;
    set_fov(current_fov());
    refresh_view();
}

void stop_rumble()
{
    if (const auto manager = var<uint32_t>(0x009685DC); manager != 0) {
        const auto rumble = mem<uint32_t>(manager + 4);
        if (rumble != 0 && mem<bool>(rumble + 0x5C)) {
            tcall<void>(0x005BA4E0, rumble);
        }
    }
}

void enter()
{
    auto &p = g_photo;
    const bool help = p.help;
    p = {};
    p.help = help;
    p.now = phase::active;
    p.camera = var<uint32_t>(0x00959A70);
    p.hero = hero();
    const auto matrix = matrix_of(p.camera);
    std::memcpy(p.matrix.data(), &mem<uint8_t>(matrix), p.matrix.size());
    p.fov = var<float>(0x0095FC5C);
    p.hud_off = var<bool>(0x0095C879);
    p.style = modern_look_get_style();
    p.strength = modern_look_get_strength();
    p.position = p.start_position = mem<vec3>(matrix + 0x30);
    find_angles(mem<vec3>(matrix + 0x10), mem<vec3>(matrix + 0x20), p.yaw, p.pitch, p.roll);
    p.start[0] = p.yaw;
    p.start[1] = p.pitch;
    p.start[2] = p.roll;
    p.limit = std::max(g_cfg.max_distance, length(p.position - hero_position()) + 0.5f);

    // Keys that are held already do not count
    std::fill(std::begin(g_reader.down), std::end(g_reader.down), true);

    var<bool>(0x0095C879) = true;
    stop_rumble();
    if (g_cfg.mute) {
        ccall<void>(0x0050FA50, 0x7F, 0.0f, 0.13333334f, 1);
    }
    log_line("on, camera %.1f %.1f %.1f", static_cast<double>(p.position.x), static_cast<double>(p.position.y),
             static_cast<double>(p.position.z));
}

void leave()
{
    auto &p = g_photo;
    p.now = phase::letting_go;
    p.wait = 1.5f;
    suits::take_off(suits::PHOTO);
    var<bool>(0x0095C879) = p.hud_off;
    if (modern_look_get_style() != p.style) {
        modern_look_set_style(p.style);
    }
    if (modern_look_get_strength() != p.strength) {
        modern_look_set_strength(p.strength);
    }

    if (var<uint32_t>(0x00959A70) == p.camera && mem<uint32_t>(p.camera + 0x14) != 0) {
        std::memcpy(&mem<uint8_t>(matrix_of(p.camera)), p.matrix.data(), p.matrix.size());
        set_fov(p.fov);
        refresh_view();
    }

    // The pause menu keeps the sounds stopped and starts them itself.
    if (g_cfg.mute && !mem<bool>(game() + 0x16C)) {
        ccall<void>(0x00520520);
        ccall<void>(0x0050FA50, 0xFF, 1.0f, 0.5f, 0);
    }
    log_line("off");
}

const char *suit_name(const suits::suit_t *suit)
{
    return suits::title(suit);
}

void show_suit_note(const std::string &text)
{
    g_photo.suit_note = text;
    g_photo.suit_note_time = 1.8f;
}

void change_suit(int step)
{
    if (!suits::is_visible()) {
        show_suit_note(tr<"This costume of the game keeps its look", "Ce costume du jeu garde son apparence", "Dieses Kostüm des Spiels behält sein Aussehen", "Este traje del juego conserva su aspecto", "Questo costume del gioco mantiene il suo aspetto">());
        return;
    }
    const auto figure = suits::playing();
    if (suits::unlocked(figure).size() < 2) {
        show_suit_note(tr<"No suit unlocked yet", "Aucun costume débloqué", "Noch kein Anzug freigeschaltet", "Aún no hay trajes desbloqueados", "Nessun costume sbloccato">());
        return;
    }
    const auto *suit = suits::neighbour(figure, suits::worn(figure), step);
    suits::put_on(suits::PHOTO, figure, suit);
    show_suit_note(suit_name(suit));
}

const char *mask_state(bool on)
{
    return on ? tr<"With mask", "Avec masque", "Mit Maske", "Con máscara", "Con maschera">() : tr<"Without mask", "Sans masque", "Ohne Maske", "Sin máscara", "Senza maschera">();
}

void change_mask()
{
    if (!suits::wears_mask_costume()) {
        show_suit_note(tr<"No mask to take off", "Pas de masque à enlever", "Keine Maske zum Abnehmen", "No hay máscara que quitar", "Nessuna maschera da togliere">());
        return;
    }
    const bool on = suits::is_unmasked(suits::SPIDER, suits::seen_suit());
    suits::photo_mask(on);
    show_suit_note(mask_state(on));
}

const char *arms_state(bool on)
{
    return on ? tr<"With arms", "Avec bras", "Mit Armen", "Con brazos", "Con braccia">() : tr<"Without arms", "Sans bras", "Ohne Arme", "Sin brazos", "Senza braccia">();
}

void change_arms()
{
    if (!suits::wears_arms_costume()) {
        return;
    }
    const bool on = suits::is_armless(suits::SPIDER, suits::seen_suit());
    suits::photo_arms(on);
    show_suit_note(arms_state(on));
}

const char *damage_state(int level)
{
    switch (level) {
    case 0: return tr<"none", "aucun", "keine", "ninguno", "nessuno">();
    case 1: return tr<"light", "léger", "leicht", "leve", "lieve">();
    case 2: return tr<"medium", "moyen", "mittel", "medio", "medio">();
    case 3: return tr<"heavy", "lourd", "schwer", "grave", "grave">();
    default: return tr<"as in the game", "comme en jeu", "wie im Spiel", "como en el juego", "come nel gioco">();
    }
}

void change_damage()
{
    if (!battle_damage::can_change()) {
        show_suit_note(tr<"This costume does not tear", "Ce costume ne se déchire pas", "Dieser Anzug reißt nicht", "Este traje no se rompe", "Questo costume non si strappa">());
        return;
    }
    const int level = battle_damage::photo_level() >= 3 ? -1 : battle_damage::photo_level() + 1;
    battle_damage::set_photo_level(level);
    show_suit_note(std::string{tr<"Damage: ", "Dégâts : ", "Schäden: ", "Daños: ", "Danni: ">()} + damage_state(level));
}

const char *face_state(int expression)
{
    switch (expression) {
    case face_expression::CALM: return tr<"calm", "calme", "ruhig", "tranquilo", "calmo">();
    case face_expression::FOCUSED: return tr<"focused", "concentré", "konzentriert", "concentrado", "concentrato">();
    case face_expression::FIGHTING: return tr<"determined", "déterminé", "entschlossen", "decidido", "deciso">();
    case face_expression::STRIKING: return tr<"strained", "crispé", "angestrengt", "esforzado", "teso">();
    case face_expression::HURT: return tr<"in pain", "douleur", "Schmerz", "dolor", "dolore">();
    case face_expression::SMILING: return tr<"smile", "sourire", "Lächeln", "sonrisa", "sorriso">();
    case face_expression::LAUGHING: return tr<"grin", "grand sourire", "Grinsen", "sonrisa amplia", "gran sorriso">();
    case face_expression::EXHAUSTED: return tr<"exhausted", "épuisé", "erschöpft", "agotado", "esausto">();
    case face_expression::EYES_CLOSED: return tr<"eyes closed", "yeux fermés", "Augen zu", "ojos cerrados", "occhi chiusi">();
    default: return tr<"automatic", "automatique", "automatisch", "automático", "automatico">();
    }
}

void change_face()
{
    if (!face_expression::can_change()) {
        show_suit_note(tr<"No face to be seen", "Aucun visage visible", "Kein Gesicht zu sehen", "No se ve ningún rostro", "Nessun volto visibile">());
        return;
    }
    face_expression::set_photo_expression(face_expression::photo_expression() + 1);
    show_suit_note(std::string{tr<"Face: ", "Visage : ", "Gesicht: ", "Rostro: ", "Volto: ">()} + face_state(face_expression::photo_expression()));
}

void wear_suit()
{
    if (suits::wears_arms_costume()) {
        const auto *seen = suits::seen_suit();
        suits::set_armless(suits::SPIDER, seen, suits::is_armless(suits::SPIDER, seen));
    }
    if (suits::wears_mask_costume()) {  // the mask is kept together with the costume
        const auto *seen = suits::seen_suit();
        const bool bare = suits::is_unmasked(suits::SPIDER, seen);
        suits::set_unmasked(suits::SPIDER, seen, bare);
        if (!suits::is_visible()) {
            show_suit_note(mask_state(!bare));
        }
    }
    if (!suits::is_visible()) {
        return;
    }
    const auto figure = suits::playing();
    const auto *suit = suits::worn(figure);
    if (arena::is_session() ? suits::choose_arena_suit(figure, suit) : suits::equip(figure, suit)) {
        show_suit_note(std::string{tr<"Equipped: ", "Porté : ", "Angelegt: ", "Equipado: ", "Indossato: ">()} + suit_name(suit));
    }
}

// Modern has no strength, Original no style
bool style_has_strength()
{
    return modern_look_get_style() > render_choice::STYLE_MODERN;
}

std::string style_text(bool strength)
{
    const int style = modern_look_get_style();
    const char *const STYLES[] = {tr<"Original", "Original", "Original", "Original", "Originale">(), "Modern", "Spider-Verse", "Noir", tr<"Sixties", "Années 60", "Sechziger", "Años 60", "Anni 60">()};
    std::string name = STYLES[std::clamp(style, 0, static_cast<int>(std::size(STYLES)) - 1)];
    if (strength && style_has_strength()) {
        name += ", " + std::to_string(modern_look_get_strength()) + " %";
    }
    return name;
}

void change_style(const input_t &in)
{
    if (in.pressed[CMD_STYLE] || in.pressed[CMD_STYLE_BACK]) {
        modern_look_next_style(in.pressed[CMD_STYLE] ? 1 : -1);
        show_suit_note(style_text(true));
    } else if (in.pressed[CMD_WEAKER] || in.pressed[CMD_STRONGER]) {
        if (style_has_strength()) {
            modern_look_set_strength(modern_look_get_strength() + (in.pressed[CMD_STRONGER] ? 10 : -10));
        }
        show_suit_note(style_text(true));
    } else if (in.pressed[CMD_KEEP_STYLE] && modern_look_get_style() != 0) {  // stays after the mode is left
        g_photo.style = modern_look_get_style();
        g_photo.strength = modern_look_get_strength();
        show_suit_note(std::string{tr<"Kept for the game: ", "Gardé pour le jeu : ", "Bleibt im Spiel: ", "Se queda en el juego: ", "Resta nel gioco: ">()} + style_text(true));
    }
}

void advance(const input_t &in, float dt)
{
    auto &p = g_photo;
    p.suit_note_time = std::max(p.suit_note_time - dt, 0.0f);
    if (!suits::all().empty()) {
        if (in.pressed[CMD_SUIT] || in.pressed[CMD_SUIT_BACK]) {
            change_suit(in.pressed[CMD_SUIT] ? 1 : -1);
        } else if (in.pressed[CMD_WEAR]) {
            wear_suit();
        } else if (in.pressed[CMD_MASK]) {
            change_mask();
        } else if (in.pressed[CMD_ARMS]) {
            change_arms();
        } else if (in.pressed[CMD_DAMAGE]) {
            change_damage();
        }
    }
    if (in.pressed[CMD_FACE]) {
        change_face();
    }
    if (in.pressed[CMD_RESET]) {
        p.position = p.start_position;
        p.speed = {};
        p.yaw = p.start[0];
        p.pitch = p.start[1];
        p.roll = p.start[2];
        p.zoom = 1;
        p.focus = 0;
    }
    change_style(in);
    if (in.pressed[CMD_BLUR]) {
        p.blur = !p.blur;
    }
    if (in.pressed[CMD_HELP]) {
        p.help = !p.help;
    }
    if (in.pressed[CMD_SHOOT]) {
        p.shoot = true;
    }

    // Slower when zoomed in, like a real lens
    p.zoom = std::clamp(p.zoom * std::pow(0.94f, in.zoom), std::tan(5 * PI / 180) / std::tan(p.fov * 0.5f),
                        std::tan(50 * PI / 180) / std::tan(p.fov * 0.5f));
    const float turn = std::min(p.zoom, 1.0f);
    p.yaw = std::remainder(p.yaw + in.yaw * turn, 2 * PI);
    const float steepest = std::max(85 * PI / 180, std::abs(p.start[1]));
    p.pitch = std::clamp(p.pitch + in.pitch * turn, -steepest, steepest);
    p.roll = std::remainder(p.roll + in.roll * 0.8f * dt, 2 * PI);

    const auto a = make_axes(p.yaw, p.pitch, 0);
    const auto wanted = (a.right * in.move.x + vec3{0, in.move.y, 0} + a.forward * in.move.z) *
                        (g_cfg.speed * (in.fast ? 3.0f : 1.0f) * (in.slow ? 0.25f : 1.0f));
    p.speed = p.speed + (wanted - p.speed) * (1 - std::exp(-dt / 0.07f));
    if (length(p.speed) > 0.01f) {
        const auto middle = hero_position();
        const auto goal = stay_near(p.position + p.speed * dt, middle, p.limit);
        auto next = move_through_world(p.position, goal);
        if (length(next - p.position) < 1e-5f) {
            // Slides along: every direction on its own
            const auto way = goal - p.position;
            for (const auto &part : {vec3{way.x, 0, 0}, vec3{0, way.y, 0}, vec3{0, 0, way.z}}) {
                if (length(part) > 1e-5f) {
                    next = move_through_world(next, next + part);
                }
            }
        }
        p.position = next;
    }

    if (std::abs(in.focus) > 0) {
        if (p.focus <= 0) {
            p.focus = std::max(dot(hero_position() - p.position, a.forward), 0.5f);
        }
        p.focus = std::clamp(p.focus * std::exp(in.focus * 1.2f * dt), 0.3f, 500.0f);
    }

    p.flash = std::max(p.flash - dt * 4, 0.0f);
    p.note = std::max(p.note - dt, 0.0f);
}

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_original_step = 0x0055D780;
uint32_t g_original_picture = 0x00781EA0;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    auto &p = g_photo;
    const float passed = std::clamp(dt, 0.0f, 0.1f);
    if (landmark_shots::is_on() && p.now == phase::off) {
        if (landmark_shots::step(passed)) {
            ccall<void>(0x00551C20, dt);
        } else {
            reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
        }
        return;
    }

    const auto in = read_input(std::max(passed, 0.001f), p.now != phase::off);

    if (p.now == phase::off && in.pressed[CMD_TOGGLE] && in_normal_play()) {
        enter();
        place_camera();
        return;
    }

    if (p.now == phase::active) {
        if (!in_normal_play() || p.camera != var<uint32_t>(0x00959A70) || p.hero != hero()) {
            leave();
            p.now = phase::off;
        } else if (in.pressed[CMD_TOGGLE] || in.pressed[CMD_LEAVE]) {
            leave();
        } else {
            var<bool>(0x0095C879) = true;
            advance(in, passed);
            place_camera();
        }
    } else if (p.now == phase::letting_go) {
        // The game must not see the keys that closed the mode: Esc would open the pause menu
        p.wait -= passed;
        if (p.wait <= 0 || !std::any_of(std::begin(in.down), std::end(in.down), [](bool b) { return b; })) {
            p.now = phase::off;
        }
    }

    if (p.now == phase::off) {
        reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
    } else {
        ccall<void>(0x00551C20, dt);  // the sounds fade out and in
    }
}

// ---------------------------------------------------------------------------------------------
// Saving

struct picture {
    int width = 0;
    int height = 0;
    int stride = 0;
    std::vector<uint8_t> pixels;  // blue, green, red
    std::wstring path;            // empty = name with date and time
};

enum save_state { SAVE_NONE, SAVE_BUSY, SAVE_DONE, SAVE_FAILED };
std::atomic<int> g_save{SAVE_NONE};

bool write_png(const picture &image, const std::wstring &path)
{
    struct startup {
        UINT32 version;
        void *callback;
        BOOL no_thread;
        BOOL no_codecs;
    };
    const auto module = LoadLibraryA("gdiplus.dll");
    if (module == nullptr) {
        return false;
    }
    const auto find = [module](const char *name) { return reinterpret_cast<void *>(GetProcAddress(module, name)); };
    const auto start = reinterpret_cast<int(WINAPI *)(ULONG_PTR *, const startup *, void *)>(find("GdiplusStartup"));
    const auto stop = reinterpret_cast<void(WINAPI *)(ULONG_PTR)>(find("GdiplusShutdown"));
    const auto create =
        reinterpret_cast<int(WINAPI *)(int, int, int, int, const uint8_t *, void **)>(find("GdipCreateBitmapFromScan0"));
    const auto save =
        reinterpret_cast<int(WINAPI *)(void *, const wchar_t *, const CLSID *, const void *)>(find("GdipSaveImageToFile"));
    const auto dispose = reinterpret_cast<int(WINAPI *)(void *)>(find("GdipDisposeImage"));

    bool ok = false;
    ULONG_PTR token = 0;
    const startup options{1, nullptr, FALSE, FALSE};
    if (start != nullptr && stop != nullptr && create != nullptr && save != nullptr && dispose != nullptr &&
        start(&token, &options, nullptr) == 0) {
        constexpr CLSID PNG{0x557CF406, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}};
        constexpr int RGB24 = 0x00021808;
        void *bitmap = nullptr;
        if (create(image.width, image.height, image.stride, RGB24, image.pixels.data(), &bitmap) == 0) {
            // Only a complete file gets the final name
            const auto part = path + L".tmp";
            ok = save(bitmap, part.c_str(), &PNG, nullptr) == 0 && MoveFileExW(part.c_str(), path.c_str(), image.path.empty() ? 0 : MOVEFILE_REPLACE_EXISTING) != 0;
            dispose(bitmap);
            if (!ok) {
                DeleteFileW(part.c_str());
            }
        }
        stop(token);
    }
    FreeLibrary(module);
    return ok;
}

std::wstring photo_folder()
{
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH - 1);
    std::wstring folder{exe};
    folder.erase(folder.find_last_of(L"\\/") + 1);
    folder += L"photos";
    CreateDirectoryW(folder.c_str(), nullptr);
    return folder;
}

std::wstring new_file_name()
{
    const auto folder = photo_folder();

    SYSTEMTIME t{};
    GetLocalTime(&t);
    wchar_t name[80]{};
    std::swprintf(name, std::size(name), L"\\Ultimate Spider-Man Remastered %04d-%02d-%02d %02d-%02d-%02d", t.wYear, t.wMonth,
                  t.wDay, t.wHour, t.wMinute, t.wSecond);
    auto path = folder + name + L".png";
    for (int i = 2; GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES && i < 100; ++i) {
        path = folder + name + L" " + std::to_wstring(i) + L".png";
    }
    return path;
}

DWORD WINAPI save_thread(void *data)
{
    auto *image = static_cast<picture *>(data);
    const bool ok = write_png(*image, image->path.empty() ? new_file_name() : image->path);
    log_line("photo %d x %d %s", image->width, image->height, ok ? "saved" : "could not be saved");
    delete image;
    g_save = ok ? SAVE_DONE : SAVE_FAILED;
    return 0;
}

bool copy_pixels(IDirect3DSurface9 *surface, D3DFORMAT format, picture &image)
{
    D3DLOCKED_RECT lock{};
    if (FAILED(IDirect3DSurface9_LockRect(surface, &lock, nullptr, D3DLOCK_READONLY))) {
        return false;
    }

    image.stride = (image.width * 3 + 3) & ~3;
    image.pixels.resize(static_cast<size_t>(image.stride) * static_cast<size_t>(image.height));
    for (int y = 0; y < image.height; ++y) {
        const auto *from = static_cast<const uint8_t *>(lock.pBits) + y * lock.Pitch;
        auto *to = image.pixels.data() + y * image.stride;
        for (int x = 0; x < image.width; ++x, to += 3) {
            if (format == D3DFMT_R5G6B5) {
                const unsigned v = from[x * 2] | static_cast<unsigned>(from[x * 2 + 1]) << 8;
                to[0] = static_cast<uint8_t>((v & 31) * 255 / 31);
                to[1] = static_cast<uint8_t>((v >> 5 & 63) * 255 / 63);
                to[2] = static_cast<uint8_t>((v >> 11) * 255 / 31);
            } else {
                std::memcpy(to, from + x * 4, 3);
            }
        }
    }
    IDirect3DSurface9_UnlockRect(surface);
    return true;
}

bool take_photo(IDirect3DDevice9 *dev, IDirect3DSurface9 *back, const std::wstring &path = {})
{
    D3DSURFACE_DESC desc{};
    IDirect3DSurface9_GetDesc(back, &desc);
    if (desc.Format != D3DFMT_X8R8G8B8 && desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_R5G6B5) {
        log_line("format %d of the picture is not supported", static_cast<int>(desc.Format));
        return false;
    }

    IDirect3DSurface9 *plain = nullptr;
    IDirect3DSurface9 *memory = nullptr;
    auto *source = back;
    if (desc.MultiSampleType != D3DMULTISAMPLE_NONE) {
        if (SUCCEEDED(IDirect3DDevice9_CreateRenderTarget(dev, desc.Width, desc.Height, desc.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &plain, nullptr)) &&
            SUCCEEDED(IDirect3DDevice9_StretchRect(dev, back, nullptr, plain, nullptr, D3DTEXF_NONE))) {
            source = plain;
        }
    }

    auto *image = new picture;
    image->path = path;
    image->width = static_cast<int>(desc.Width);
    image->height = static_cast<int>(desc.Height);
    bool ok = SUCCEEDED(IDirect3DDevice9_CreateOffscreenPlainSurface(dev, desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &memory, nullptr)) &&
              SUCCEEDED(IDirect3DDevice9_GetRenderTargetData(dev, source, memory)) && copy_pixels(memory, desc.Format, *image);
    release(memory);
    release(plain);

    if (ok) {
        g_save = SAVE_BUSY;
        const auto thread = CreateThread(nullptr, 0, save_thread, image, 0, nullptr);
        ok = thread != nullptr;
        if (ok) {
            CloseHandle(thread);
            image = nullptr;
        }
    }
    delete image;
    return ok;
}

// ---------------------------------------------------------------------------------------------
// Help

enum text_id {
    TXT_TITLE, TXT_MOVE, TXT_LOOK, TXT_HEIGHT, TXT_ROLL, TXT_ZOOM, TXT_FAST, TXT_STYLE, TXT_BLUR, TXT_FOCUS, TXT_SHOOT,
    TXT_RESET, TXT_HELP, TXT_LEAVE, TXT_SAVED, TXT_FAILED, TXT_ON, TXT_OFF, TXT_NOT_HERE, TXT_ORIGINAL, TXT_MOUSE,
    TXT_WHEEL, TXT_L_STICK, TXT_R_STICK, TXT_DPAD, TXT_ENTER, TXT_BACK, TXT_SHIFT, TXT_ESC,
    TXT_CROSS, TXT_CIRCLE, TXT_SQUARE, TXT_TRIANGLE, TXT_SUIT, TXT_WEAR, TXT_MASK, TXT_ARMS, TXT_DAMAGE, TXT_FACE, TXT_STRENGTH, TXT_KEEP_STYLE, TXT_COUNT
};

const char *text(text_id id)
{
    static constexpr language::phrase TEXTS[] = {
        words<"PHOTO MODE", "MODE PHOTO", "FOTOMODUS", "MODO FOTO", "MODALITÀ FOTO">,
        words<"Move", "Se déplacer", "Bewegen", "Moverse", "Muovi">,
        words<"Look", "Regarder", "Umsehen", "Mirar", "Guarda">,
        words<"Down / up", "Descendre / monter", "Tiefer / höher", "Bajar / subir", "Giù / su">,
        words<"Roll", "Incliner", "Kippen", "Inclinar", "Inclina">,
        words<"Zoom", "Zoom", "Zoom", "Zoom", "Zoom">,
        words<"Faster", "Plus vite", "Schneller", "Más rápido", "Più veloce">,
        words<"Style", "Style", "Stil", "Estilo", "Stile">,
        words<"Blur", "Flou", "Unschärfe", "Desenfoque", "Sfocatura">,
        words<"Focus", "Mise au point", "Schärfepunkt", "Enfoque", "Messa a fuoco">,
        words<"Take photo", "Prendre une photo", "Foto aufnehmen", "Hacer foto", "Scatta foto">,
        words<"Reset", "Réinitialiser", "Zurücksetzen", "Restablecer", "Ripristina">,
        words<"Hide help", "Masquer l'aide", "Hilfe ausblenden", "Ocultar ayuda", "Nascondi aiuto">,
        words<"Leave", "Quitter", "Verlassen", "Salir", "Esci">,
        words<"PHOTO SAVED", "PHOTO ENREGISTRÉE", "FOTO GESPEICHERT", "FOTO GUARDADA", "FOTO SALVATA">,
        words<"PHOTO COULD NOT BE SAVED", "ÉCHEC DE L'ENREGISTREMENT", "FOTO NICHT GESPEICHERT", "NO SE PUDO GUARDAR LA FOTO", "IMPOSSIBILE SALVARE LA FOTO">,
        words<"on", "oui", "an", "sí", "sì">,
        words<"off", "non", "aus", "no", "no">,
        words<"not with Original", "pas avec Original", "nicht bei Original", "no con Original", "non con Original">,
        words<"Original", "Original", "Original", "Original", "Originale">,
        words<"Mouse", "Souris", "Maus", "Ratón", "Mouse">,
        words<"Wheel", "Molette", "Mausrad", "Rueda", "Rotella">,
        words<"Left stick", "Stick gauche", "Linker Stick", "Stick izquierdo", "Levetta sinistra">,
        words<"Right stick", "Stick droit", "Rechter Stick", "Stick derecho", "Levetta destra">,
        words<"D-pad", "Croix directionnelle", "Steuerkreuz", "Cruceta", "Croce direzionale">,
        words<"Enter", "Entrée", "Eingabe", "Intro", "Invio">,
        words<"Backspace", "Retour arrière", "Rücktaste", "Retroceso", "Backspace">,
        words<"Shift", "Maj", "Umschalt", "Mayús", "Maiusc">,
        words<"Esc", "Échap", "Esc", "Esc", "Esc">,
        words<"Cross", "Croix", "Kreuz", "Equis", "Croce">,
        words<"Circle", "Rond", "Kreis", "Círculo", "Cerchio">,
        words<"Square", "Carré", "Quadrat", "Cuadrado", "Quadrato">,
        words<"Triangle", "Triangle", "Dreieck", "Triángulo", "Triangolo">,
        words<"Suit", "Costume", "Anzug", "Traje", "Costume">,
        words<"Keep suit", "Garder le costume", "Anzug anlegen", "Conservar traje", "Tieni il costume">,
        words<"Mask", "Masque", "Maske", "Máscara", "Maschera">,
        words<"Arms", "Bras", "Arme", "Brazos", "Braccia">,
        words<"Damage", "Dégâts", "Schäden", "Daños", "Danni">,
        words<"Face", "Visage", "Gesicht", "Rostro", "Volto">,
        words<"Style strength", "Intensité du style", "Stärke des Stils", "Intensidad del estilo", "Intensità dello stile">,
        words<"Keep style", "Garder le style", "Stil behalten", "Conservar estilo", "Tieni lo stile">,
    };
    static_assert(std::size(TEXTS) == TXT_COUNT);
    return TEXTS[id].get();
}

// "[L3]" is a key, "~%" a symbol of the button font, everything else is written as it is.
rich_text::layout keys_of(const ui::canvas &c, const std::string &keys, float size)
{
    rich_text::paragraph pieces;
    for (size_t at = 0; at < keys.size();) {
        const size_t end = std::min(keys.find(' ', at), keys.size());
        const std::string part = keys.substr(at, end - at);
        rich_text::piece piece;
        piece.space = !pieces.empty();
        if (part.size() == 2 && part[0] == '~') {
            if (rich_text::pad_symbol(piece, part[1])) {
                pieces.push_back(piece);
            }
        } else if (part.size() > 2 && part.front() == '[' && part.back() == ']') {
            piece.kind = rich_text::piece::key;
            piece.text = part.substr(1, part.size() - 2);
            pieces.push_back(piece);
        } else if (!part.empty()) {
            piece.text = part;
            pieces.push_back(piece);
        }
        at = end + 1;
    }
    return rich_text::arrange(c, {pieces}, size, 10000);
}

void draw_help(ui::canvas &c, pad_style pad_kind)
{
    const auto &p = g_photo;
    const float u = c.u;
    const bool pad = g_reader.pad_last;
    const auto button = [pad_kind](const char *before, const char *name) {
        return std::string{before} + "[" + pad_button_name(name, pad_kind) + "]";
    };
    const std::string cross = text(TXT_DPAD);

    const int style = modern_look_get_style();
    const std::string blur_state = style == 0 && p.blur ? text(TXT_NOT_HERE) : text(p.blur ? TXT_ON : TXT_OFF);

    struct row {
        std::string keys;
        std::string label;
        std::string value;
    };
    std::vector<row> rows{
        {pad ? text(TXT_L_STICK) : "W A S D", text(TXT_MOVE), ""},
        {pad ? text(TXT_R_STICK) : text(TXT_MOUSE), text(TXT_LOOK), ""},
        {pad ? std::string{"~& / ~!"} : "Q / E", text(TXT_HEIGHT), ""},
        {pad ? std::string{"~( / ~'"} : "R / F", text(TXT_ROLL), ""},
        {pad ? cross + " \x96 +" : text(TXT_WHEEL), text(TXT_ZOOM), ""},
        {pad ? button("", "l3") : text(TXT_SHIFT), text(TXT_FAST), ""},
        {pad ? cross + " < >" : "Tab", text(TXT_STYLE), style_text(false)}};
    if (style != 0) {
        if (style_has_strength()) {
            rows.push_back({pad ? "~# + ~& / ~!" : "U / I", text(TXT_STRENGTH), std::to_string(modern_look_get_strength()) + " %"});
        }
        rows.push_back({pad ? "~# + ~%" : "O", text(TXT_KEEP_STYLE), ""});
    }
    if (g_cfg.blur > 0) {
        rows.push_back({pad ? "~#" : "B", text(TXT_BLUR), blur_state});
        rows.push_back({pad ? "~# + " + cross : "N / M", text(TXT_FOCUS), ""});
    }
    if (!suits::all().empty()) {
        std::string name = suits::is_visible() ? suit_name(suits::worn(suits::playing())) : "";
        if (name.size() > 22) {
            name = name.substr(0, 20) + "..";
        }
        rows.push_back({pad ? "~# + < >" : "J / K", text(TXT_SUIT), name});
        if (suits::wears_mask_costume()) {
            rows.push_back({pad ? "~# + ~'" : "G", text(TXT_MASK), text(suits::is_unmasked(suits::SPIDER, suits::seen_suit()) ? TXT_OFF : TXT_ON)});
        }
        if (suits::wears_arms_costume()) {
            rows.push_back({pad ? "~# + ~(" : "T", text(TXT_ARMS), text(suits::is_armless(suits::SPIDER, suits::seen_suit()) ? TXT_OFF : TXT_ON)});
        }
        if (battle_damage::can_change()) {
            rows.push_back({pad ? "~# + ~\"" : "V", text(TXT_DAMAGE), damage_state(battle_damage::photo_level())});
        }
        rows.push_back({pad ? "~# + ~$" : "L", text(TXT_WEAR), ""});
    }
    if (face_expression::can_change()) {
        rows.push_back({pad ? button("~# + ", "r3") : "X", text(TXT_FACE), face_state(face_expression::photo_expression())});
    }
    rows.push_back({pad ? button("", "r3") : text(TXT_BACK), text(TXT_RESET), ""});
    rows.push_back({pad ? "~$" : "H", text(TXT_HELP), ""});
    const auto both = g_cfg.clicks ? button(" / ", "l3") + button(" + ", "r3") : std::string{};
    rows.push_back({pad ? "~%" + both : text(TXT_ESC), text(TXT_LEAVE), ""});
    rows.push_back({pad ? "~\"" : text(TXT_ENTER), text(TXT_SHOOT), ""});

    constexpr float SIZE = 24;
    constexpr float LINE = 33;
    float keys = 0;
    float labels = 0;
    std::vector<rich_text::layout> layouts;
    for (const auto &r : rows) {
        if (pad) {
            layouts.push_back(keys_of(c, r.keys, SIZE * u));
        }
        keys = std::max(keys, pad ? layouts.back().width : c.text_width(ui::FONT_NARROW, r.keys.c_str(), SIZE * u));
        const float value = r.value.empty() ? 0 : c.text_width(ui::FONT_TEXT, r.value.c_str(), SIZE * u) + 14 * u;
        labels = std::max(labels, c.text_width(ui::FONT_TEXT, r.label.c_str(), SIZE * u) + value);
    }

    const float margin = ui::standard_margin(c.width, c.height);
    const float w = keys + labels + 76 * u;
    const float h = (static_cast<float>(rows.size()) * LINE + 84) * u;
    const float x = margin;
    const float y = c.height - margin * 0.75f - h;
    c.panel(x, y, w, h, 0, ui::with_alpha(ui::NIGHT, 0.86f));
    c.dots(x, y, w, 56 * u, 0, ui::NIGHT_LIGHT, ui::NIGHT_DOTS, 12 * u, true);
    c.title(text(TXT_TITLE), x + 22 * u, y + 46 * u, 50 * u, 3 * u);

    float line = y + 94 * u;
    for (size_t i = 0; i < rows.size(); ++i, line += LINE * u) {
        const auto &r = rows[i];
        const bool shoot = i + 1 == rows.size();
        if (shoot) {
            c.box(x + 12 * u, line - 25 * u, w - 24 * u, LINE * u, 0, ui::RED);
        }
        if (pad) {
            // on the same baseline as the label
            const float top = line - (rich_text::LINE_HEIGHT * 0.5f + 0.35f) * SIZE * u;
            rich_text::draw(c, layouts[i], x + 24 * u + keys - layouts[i].width, top, shoot ? ui::PAPER : ui::CYAN);
        } else {
            c.text(ui::FONT_NARROW, r.keys.c_str(), x + 24 * u + keys, line, SIZE * u, shoot ? ui::PAPER : ui::CYAN, 1);
        }
        c.text(ui::FONT_TEXT, r.label.c_str(), x + 48 * u + keys, line, SIZE * u, ui::PAPER);
        if (!r.value.empty()) {
            c.text(ui::FONT_TEXT, r.value.c_str(), x + w - 24 * u, line, SIZE * u, ui::YELLOW, 1);
        }
    }
}

void draw_overlay(ui::canvas &c)
{
    auto &p = g_photo;
    if (p.help) {
        draw_help(c, menu_shared::current_style(true));
    }
    if (p.note > 0) {
        const bool ok = p.saved;
        const char *message = text(ok ? TXT_SAVED : TXT_FAILED);
        const float w = c.text_width(ui::FONT_TEXT, message, 34 * c.u) + 60 * c.u;
        const float x = (c.width - w) * 0.5f;
        const float y = c.height * 0.08f;
        c.alpha = std::min(p.note * 3, 1.0f);
        c.panel(x, y, w, 58 * c.u, ui::TILT, ok ? ui::NIGHT : ui::RED_DARK);
        c.text(ui::FONT_TEXT, message, c.width * 0.5f - 4 * c.u, y + 41 * c.u, 34 * c.u, ui::PAPER, 0.5f);
        c.alpha = 1;
    }
    if (p.suit_note_time > 0 && p.note <= 0) {
        const float w = c.text_width(ui::FONT_TEXT, p.suit_note.c_str(), 34 * c.u) + 70 * c.u;
        const float y = c.height * 0.08f;
        c.alpha = std::min(p.suit_note_time * 3, 1.0f);
        c.panel((c.width - w) * 0.5f, y, w, 58 * c.u, ui::TILT, ui::RED);
        c.text(ui::FONT_TEXT, p.suit_note.c_str(), c.width * 0.5f - 4 * c.u, y + 41 * c.u, 34 * c.u, ui::PAPER, 0.5f);
        c.alpha = 1;
    }
    if (p.flash > 0) {
        c.box(0, 0, c.width, c.height, 0, ui::with_alpha(0xFFFFFFFF, p.flash * 0.7f));
    }
}

// Called between BeginScene and EndScene, the picture is complete
unsigned g_shots = 0;  // photo_shots()
photo_shot g_shot{};

// The view the picture was drawn with
void remember_shot()
{
    const auto matrix = matrix_of(g_photo.camera);
    const auto copy = [matrix](float (&to)[3], uint32_t offset) {
        std::memcpy(to, reinterpret_cast<const void *>(matrix + offset), sizeof(to));
    };
    copy(g_shot.right, 0);
    copy(g_shot.up, 0x10);
    copy(g_shot.forward, 0x20);
    copy(g_shot.position, 0x30);
    const bool patched = std::abs(modern_render_fov - 1.0f) > 0.0001f || std::abs(modern_render_aspect - 1.0f) > 0.0001f;
    g_shot.tan_x = std::tan((patched ? modern_render_fov : var<float>(0x0095FC5C)) * 0.5f);
    g_shot.tan_y = g_shot.tan_x / (patched ? modern_render_aspect : 4.0f / 3);
    ++g_shots;
}

void __cdecl finish_picture()
{
    ccall<void>(g_original_picture);

    auto &p = g_photo;
    auto *dev = ui::device();
    if (dev != nullptr && landmark_shots::is_on()) {
        landmark_shots::picture(dev);  // before anything is drawn above the picture of the game
    }
    if (p.now != phase::active || dev == nullptr) {
        return;
    }

    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }

    static int s_last = SAVE_NONE;
    const int save = g_save;
    if (save != s_last && (save == SAVE_DONE || save == SAVE_FAILED)) {
        p.note = 2;
        p.saved = save == SAVE_DONE;
        if (p.saved) {
            stats::photo_taken();
        }
    }
    s_last = save;

    if (p.shoot && g_save != SAVE_BUSY) {
        p.shoot = false;
        p.note = 0;
        if (take_photo(dev, back)) {
            p.flash = 1;
            remember_shot();
        } else {
            g_save = SAVE_NONE;
            p.note = 2;
            p.saved = false;
        }
    }

    if (ui::ready(dev)) {
        static ui::canvas canvas;
        canvas.begin();
        draw_overlay(canvas);

        IDirect3DSurface9 *old_target = nullptr;
        IDirect3DSurface9 *old_depth = nullptr;
        IDirect3DDevice9_GetRenderTarget(dev, 0, &old_target);
        IDirect3DDevice9_GetDepthStencilSurface(dev, &old_depth);
        D3DVIEWPORT9 view{};
        IDirect3DDevice9_GetViewport(dev, &view);
        IDirect3DDevice9_SetDepthStencilSurface(dev, nullptr);
        IDirect3DDevice9_SetRenderTarget(dev, 0, back);
        canvas.render(dev);
        IDirect3DDevice9_SetRenderTarget(dev, 0, old_target);
        IDirect3DDevice9_SetDepthStencilSurface(dev, old_depth);
        IDirect3DDevice9_SetViewport(dev, &view);
        release(old_target);
        release(old_depth);
    }
    release(back);
}

}  // namespace

// ---------------------------------------------------------------------------------------------

bool photo_in_normal_play()
{
    return !photo_is_active() && in_normal_play();
}

bool photo_world_is_normal()
{
    return in_normal_play();
}

void photo_save_picture(IDirect3DDevice9 *dev, const wchar_t *name)
{
    IDirect3DSurface9 *back = nullptr;
    const bool ok = SUCCEEDED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) && back != nullptr &&
                    take_photo(dev, back, photo_folder() + L"\\" + name + L".png");
    release(back);
    if (!ok) {
        g_save = SAVE_FAILED;
    }
}

photo_save photo_save_result()
{
    switch (g_save) {
    case SAVE_BUSY: return photo_save::busy;
    case SAVE_DONE: g_save = SAVE_NONE; return photo_save::done;
    case SAVE_FAILED: g_save = SAVE_NONE; return photo_save::failed;
    default: return photo_save::none;
    }
}

unsigned photo_shots()
{
    return g_shots;
}

bool photo_last(photo_shot &out)
{
    out = g_shot;
    return g_shots != 0;
}

bool photo_is_active()
{
    return g_photo.now != phase::off || landmark_shots::is_holding();
}

bool photo_focus(float (&out)[4])
{
    const auto &p = g_photo;
    if (p.now != phase::active || !p.blur || g_cfg.blur <= 0) {
        return false;
    }

    const auto a = make_axes(p.yaw, p.pitch, 0);
    const float focus = p.focus > 0 ? p.focus : std::max(dot(hero_position() - p.position, a.forward), 0.5f);
    out[0] = focus;
    out[1] = 0.012f * std::sqrt(g_cfg.blur);
    out[2] = 1.4f * std::sqrt(g_cfg.blur);
    out[3] = 0;
    return true;
}

void photo_patch()
{
    if (modern_ini::get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }

    read_config();
    const bool landmarks = modern_ini::get_int(SECTION, "TestLandmarks", 0) != 0;
    if (g_cfg.key == 0 && g_cfg.pad.empty() && !landmarks) {
        log_line("no key and no buttons, photo mode is off");
        return;
    }

    // mov ecx, [edi + 0x30]; add esp, 8; push esi; call game::frame_advance
    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    // the call before it may lead to another module already (load_screen.cpp)
    constexpr uint8_t AFTER_PICTURE[] = {0xA1, 0x94, 0x1F, 0x97, 0x00};
    if (!modern_ini::bytes_match(0x005D70B1, STEP, sizeof(STEP)) || *reinterpret_cast<const uint8_t *>(0x0076E999) != 0xE8 ||
        !modern_ini::bytes_match(0x0076E99E, AFTER_PICTURE, sizeof(AFTER_PICTURE))) {
        log_line("unexpected code, photo mode is off");
        return;
    }

    // Whatever is called there now stays in the chain.
    int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void *>(0x005D70B9), 4);
    g_original_step = 0x005D70BDu + static_cast<uint32_t>(rel);
    std::memcpy(&rel, reinterpret_cast<const void *>(0x0076E99A), 4);
    g_original_picture = 0x0076E99Eu + static_cast<uint32_t>(rel);
    g_photo.help = g_cfg.help;
    g_cfg.clicks = gamepad_set_combination(g_cfg.pad);
    ui::prepare();
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);
    landmark_shots::configure(landmarks);
}

void reload::photo()
{
    const auto pad = g_cfg.pad;  // reserved at the start
    read_config();
    g_cfg.pad = pad;
}
