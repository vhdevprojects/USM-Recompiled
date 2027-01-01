// Follow camera of the hero (spiderman_camera, "CHASE_CAM") with the original camera code.
//
// spiderman_camera::frame_advance (0x004B60B0) builds a camera_target_info and a camera_frame and runs a
// chain of camera modes, outermost first: shake 0x4B6CE0, jitter filter 0x4B2EB0, fixed script camera
// 0x4B4B90, smoothing 0x4B4EB0, combat transition 0x4B2FF0, view direction 0x4B48E0, distance smoothing
// 0x4B4D80, walls 0x4B6EF0, recentering 0x4B70C0, look around 0x4B5480, combat 0x4B7F90, passive 0x4B7400.
//
// Look around keeps the camera only as long as the stick is deflected. With the stick at rest and the hero
// moving it hands over to combat/passive, and passive drags the camera behind the hero. The hooks here sit
// around the original modes, so walls, scripts and combat keep working as before. Cutscenes use another
// camera (MARKY_CAM) and never get here.

#include "camera.h"

#include "camera_frame.h"
#include "camera_mode.h"
#include "camera_target_info.h"
#include "controller_ini.h"
#include "func_wrapper.h"
#include "spiderman_camera.h"
#include "utility.h"
#include "variable.h"
#include "settings_reload.h"
#include "speed_feel.h"
#include "code_patch.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>

namespace {

constexpr const char *SECTION = "Camera";

struct config_t {
    bool enabled;
    float auto_center_delay;
    float stick_smoothing;
    float mouse_smoothing;
    float distance;
    float height;
    float speed_fov;
    float speed_fov_start;
    float speed_fov_full;
};

// Values of spiderman_camera::field_1C0
enum mode_t {
    MODE_FIXED = 0,
    MODE_COMBAT = 2,
};

enum loco_t {
    LOCO_RUN = 1,
    LOCO_SWING = 3,
    LOCO_FALL = 5,
    LOCO_JUMP = 6,
    LOCO_WEB_ZIP = 9,
    LOCO_13 = 13,  // the original keeps the view here
};

struct state_t {
    spiderman_camera *camera;
    bool holding;       // the player has turned the camera, keep that view
    float idle_time;    // since the last input
    float stick[2];     // smoothed input
    bool combat;        // the last regular frame belonged to the combat camera
    float height;       // eased height offset
    float speed_blend;  // eased 0..1
};

state_t g_state{};
bool g_axes_done = false;  // the axes were updated before the original function was called
float g_fov_scale = 1.0f;

// Limit of the change of the stick per frame (original 0.25) and its square
float g_stick_limit = 4.0f;
float g_stick_limit_sq = 16.0f;

bool is_set(float value)
{
    return std::fabs(value) > 0.0001f;
}

config_t read_config()
{
        const auto read = [](const char *key, float fallback, float low, float high) {
            const float value = modern_ini::get_float(SECTION, key, fallback);
            return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
        };

        config_t c{};
        c.enabled = modern_ini::get_int(SECTION, "Enabled", 1) != 0;
        c.auto_center_delay = read("AutoCenterDelay", 0.0f, -1.0f, 60.0f);
        c.stick_smoothing = read("StickSmoothing", 0.0f, 0.0f, 0.5f);
        c.mouse_smoothing = read("MouseSmoothing", 0.0f, 0.0f, 0.5f);
        c.distance = read("Distance", 0.0f, -1.0f, 4.0f);
        c.height = read("Height", 0.0f, -0.5f, 1.0f);
        c.speed_fov = read("SpeedFov", 0.0f, 0.0f, 0.5f);
        c.speed_fov_start = read("SpeedFovStart", 12.0f, 0.0f, 100.0f);
        c.speed_fov_full = std::max(read("SpeedFovFull", 30.0f, 1.0f, 200.0f), c.speed_fov_start + 1.0f);
        if (!(c.speed_fov > 0.0f)) {  // not chosen here: belongs to the sense of speed
            c.speed_fov = speed_feel::field_of_view();
            c.speed_fov_start = 22.0f;
            c.speed_fov_full = 46.0f;
        }
        return c;
}

config_t &stored_config()
{
    static config_t s_config = read_config();
    return s_config;
}

const config_t &config()
{
    return stored_config();
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Camera] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

// ---------------------------------------------------------------------------------------------
// Original functions

using mode_advance_t = void(__fastcall *)(camera_mode *, void *, float, camera_frame *, camera_target_info *);
using axis_update_t = void(__fastcall *)(game_axis *, void *, float);
using recenter_position_t = vector3d *(__fastcall *)(void *, void *, vector3d *, camera_target_info *);

const auto original_shake = reinterpret_cast<mode_advance_t>(0x004B6CE0);
const auto original_lookaround = reinterpret_cast<mode_advance_t>(0x004B5480);
const auto original_passive = reinterpret_cast<mode_advance_t>(0x004B7400);
const auto original_axis_update = reinterpret_cast<axis_update_t>(0x0051D900);
const auto original_recenter_position = reinterpret_cast<recenter_position_t>(0x004B5020);

int loco_mode(camera_target_info *target)
{
    using function_t = int(__fastcall *)(camera_target_info *);
    return reinterpret_cast<function_t>(0x004B28A0)(target);
}

// Copies of the original structures without running constructors
template <typename T>
struct raw_copy {
    alignas(T) unsigned char bytes[sizeof(T)];

    explicit raw_copy(const T *source)
    {
        std::memcpy(this->bytes, static_cast<const void *>(source), sizeof(T));
    }

    T *get()
    {
        return reinterpret_cast<T *>(this->bytes);
    }

    void store(T *destination) const
    {
        std::memcpy(static_cast<void *>(destination), this->bytes, sizeof(T));
    }
};

// Part of the old value that remains after dt seconds, independent of the frame rate
float remaining(float dt, float time_constant)
{
    return time_constant > 0.0f ? std::exp(-dt / time_constant) : 0.0f;
}

float approach(float value, float goal, float dt, float time_constant)
{
    return goal + (value - goal) * remaining(dt, time_constant);
}

void add_distance(camera_target_info *target)
{
    target->min_look_dist = std::max(target->min_look_dist + config().distance * 0.5f, target->radius + 0.1f);
    target->max_look_dist = std::max(target->max_look_dist + config().distance, target->min_look_dist + 0.1f);
}

// ---------------------------------------------------------------------------------------------
// Hooks

// Both calls inside the look around mode
void __fastcall axis_update(game_axis *axis, void *, float dt)
{
    if (!g_axes_done) {
        original_axis_update(axis, nullptr, dt);
    }
}

// Reads the axes and writes the smoothed input back. Returns true if the player uses stick or mouse.
bool update_input(camera_mode_lookaround *self, float dt, bool &residual)
{
    auto &x = self->field_10;
    auto &y = self->field_40;
    original_axis_update(&x, nullptr, dt);
    original_axis_update(&y, nullptr, dt);

    const bool active = !(x.field_2D && y.field_2D);
    const float input[2] = {active ? x.field_10 : 0.0f, active ? y.field_10 : 0.0f};
    const bool mouse_look = var<bool>(0x00965BF4);
    const float time_constant = mouse_look ? config().mouse_smoothing : config().stick_smoothing;

    residual = false;
    for (int i = 0; i < 2; ++i) {
        auto &value = g_state.stick[i];
        value = approach(value, input[i], dt, time_constant);
        if (!active && std::fabs(value) < 0.01f) {
            value = 0.0f;
        }
        residual = residual || is_set(value);
    }

    if (active || residual) {
        x.field_10 = g_state.stick[0];
        y.field_10 = g_state.stick[1];
    }

    return active;
}

// While the player holds the view nothing else restores the distance (after a wall, or when the camera was
// close to a standing hero).
void ease_distance(camera_frame *frame, const camera_target_info *target, float dt, int loco, bool moving)
{
    raw_copy<camera_target_info> limits{target};
    add_distance(limits.get());

    const float lift = (loco == LOCO_RUN ? target->radius * 1.25f : 0.0f);
    float offset[3];
    float length = 0.0f;
    for (int i = 0; i < 3; ++i) {
        offset[i] = frame->eye[i] + target->field_24[i] * dt - (target->pos[i] + target->up[i] * lift);
        length += offset[i] * offset[i];
    }

    length = std::sqrt(length);
    if (!(length > 0.5f)) {
        return;
    }

    const float high = limits.get()->max_look_dist;
    const float goal = moving ? high : std::clamp(length, limits.get()->min_look_dist, high);
    const float change = approach(length, goal, dt, 0.35f) - length;
    for (int i = 0; i < 3; ++i) {
        frame->eye[i] += offset[i] / length * change;
    }
}

void __fastcall lookaround_advance(camera_mode *mode, void *, float dt, camera_frame *frame,
                                   camera_target_info *target)
{
    auto *self = static_cast<camera_mode_lookaround *>(mode);
    auto *camera = self->slave;

    // Controls locked by a script or a menu: original
    if (camera->field_1BC || !self->field_C) {
        g_state.holding = false;
        g_state.stick[0] = g_state.stick[1] = 0.0f;
        original_lookaround(mode, nullptr, dt, frame, target);
        g_state.combat = (camera->field_1C0 == MODE_COMBAT);
        return;
    }

    const float delay = config().auto_center_delay;
    bool residual = false;
    const bool active = update_input(self, dt, residual);
    if (active) {
        g_state.holding = true;
        g_state.idle_time = 0.0f;
    } else {
        g_state.idle_time += dt;
    }

    const bool hold = (delay < 0.0f || (g_state.holding && g_state.idle_time < delay));
    if (!hold && !active) {
        g_state.holding = false;
    }

    const int loco = loco_mode(target);
    const bool moving = target->sub_4B2980();

    if (!active && hold) {
        // Where the original would give up the view, the combat camera may still take over. Combat and
        // passive run on copies, passive's result is dropped.
        const bool released =
            g_state.combat ||
            ((loco == LOCO_SWING || loco == LOCO_FALL || loco == LOCO_JUMP || moving) && loco != LOCO_13);
        auto *child = self->field_8;
        if (released && child != nullptr) {
            const int last_mode = camera->field_1C0;
            const int previous_mode = camera->field_1C4;
            raw_copy<camera_frame> child_frame{frame};
            raw_copy<camera_target_info> child_target{target};
            child->m_vtbl->frame_advance(child, nullptr, dt, child_frame.get(), child_target.get());

            if (camera->field_1C0 == MODE_COMBAT) {
                child_frame.store(frame);
                child_target.store(target);
                camera->field_1CC = false;
                self->field_70[0] = self->field_70[1] = 0.0f;
                g_state.stick[0] = g_state.stick[1] = 0.0f;
                g_state.holding = false;
                g_state.combat = true;
                return;
            }

            camera->field_1C0 = last_mode;
            camera->field_1C4 = previous_mode;

            // The horizon stays level while the view is held, passive starts to lean from there.
            auto *passive = static_cast<camera_mode_passive *>(child->field_8);
            if (passive != nullptr && reinterpret_cast<uint32_t>(passive->m_vtbl) == 0x00882408) {
                passive->field_1C[0] = 0.0f;
                passive->field_1C[1] = 1.0f;
                passive->field_1C[2] = 0.0f;
            }
        }
    }

    if (!active && (hold || residual)) {
        // "Not at rest": the original turns the view by the values set here (0 = keep it).
        self->field_10.field_10 = g_state.stick[0];
        self->field_40.field_10 = g_state.stick[1];
        self->field_10.field_2D = false;
        self->field_40.field_2D = false;
    }

    if ((active || hold) && (is_set(delay) || is_set(config().distance))) {
        ease_distance(frame, target, dt, loco, moving);
    }

    g_axes_done = true;
    original_lookaround(mode, nullptr, dt, frame, target);
    g_axes_done = false;

    g_state.combat = (camera->field_1C0 == MODE_COMBAT);
}

void __fastcall passive_advance(camera_mode *mode, void *, float dt, camera_frame *frame,
                                camera_target_info *target)
{
    add_distance(target);
    original_passive(mode, nullptr, dt, frame, target);
}

// Position of the "center camera" button and of scripts, called every frame until it is reached
vector3d *__fastcall recenter_position(void *self, void *, vector3d *out, camera_target_info *target)
{
    g_state.holding = false;

    raw_copy<camera_target_info> copy{target};
    if (!g_state.combat) {
        add_distance(copy.get());
    }

    return original_recenter_position(self, nullptr, out, copy.get());
}

void update_fov(const spiderman_camera *camera, camera_target_info *target, float dt)
{
    const auto &c = config();
    const int loco = loco_mode(target);
    const bool airborne =
        (loco == LOCO_SWING || loco == LOCO_FALL || loco == LOCO_JUMP || loco == LOCO_WEB_ZIP);

    float goal = 0.0f;
    if (airborne && !camera->field_1BC && camera->field_1C0 != MODE_FIXED && camera->field_1C0 != MODE_COMBAT) {
        const auto &velocity = target->field_24;
        const float speed =
            std::sqrt(velocity[0] * velocity[0] + velocity[1] * velocity[1] + velocity[2] * velocity[2]);
        const float t =
            std::clamp((speed - c.speed_fov_start) / (c.speed_fov_full - c.speed_fov_start), 0.0f, 1.0f);
        goal = t * t * (3.0f - 2.0f * t);
    }

    g_state.speed_blend = approach(g_state.speed_blend, goal, dt, goal > g_state.speed_blend ? 0.4f : 0.6f);
    g_fov_scale = 1.0f + c.speed_fov * g_state.speed_blend;
}

// Outermost mode: every frame of the follow camera passes here once.
void __fastcall shake_advance(camera_mode *mode, void *, float dt, camera_frame *frame,
                              camera_target_info *target)
{
    auto *camera = mode->slave;
    if (g_state.camera != camera) {
        g_state = {};
        g_state.camera = camera;
    }

    // The camera circles around a raised point. The original position has to come back afterwards, because
    // it is the start value of the next frame.
    const bool own_view = (camera->field_1C0 != MODE_FIXED && camera->field_1C0 != MODE_COMBAT);
    g_state.height = approach(g_state.height, own_view ? config().height : 0.0f, dt, 0.3f);

    float position[3];
    for (int i = 0; i < 3; ++i) {
        position[i] = target->pos[i];
        target->pos[i] += target->up[i] * g_state.height;
    }

    original_shake(mode, nullptr, dt, frame, target);

    for (int i = 0; i < 3; ++i) {
        target->pos[i] = position[i];
    }

    if (config().speed_fov > 0.0f) {
        update_fov(camera, target, dt);
    }
}

// ---------------------------------------------------------------------------------------------
// Patching helpers: all original bytes are compared before anything is changed.

bool expect(uint32_t address, std::initializer_list<uint8_t> bytes)
{
    if (modern_ini::bytes_match(address, bytes.begin(), bytes.size())) {
        return true;
    }

    log_line("0x%08X: unexpected bytes", static_cast<unsigned>(address));
    return false;
}

bool expect_pointer(uint32_t address, uint32_t original)
{
    if (var<uint32_t>(address) == original) {
        return true;
    }

    log_line("0x%08X: unexpected pointer", static_cast<unsigned>(address));
    return false;
}

constexpr uint32_t SHAKE_SLOT = 0x00881EAC;
constexpr uint32_t LOOKAROUND_SLOT = 0x008820BC;
constexpr uint32_t PASSIVE_SLOT = 0x00882418;

bool original_code_present()
{
    return expect_pointer(SHAKE_SLOT, 0x004B6CE0) && expect_pointer(LOOKAROUND_SLOT, 0x004B5480) &&
           expect_pointer(PASSIVE_SLOT, 0x004B7400) && expect(0x004B54E6, {0xE8, 0x15, 0x84, 0x06, 0x00}) &&
           expect(0x004B54F3, {0xE8, 0x08, 0x84, 0x06, 0x00}) &&
           expect(0x004B71B9, {0xE8, 0x62, 0xDE, 0xFF, 0xFF}) &&
           expect(0x004B5693, {0xD8, 0x15, 0xD8, 0x20, 0x88, 0x00}) &&
           expect(0x004B56A2, {0xD8, 0x3D, 0x28, 0x1B, 0x88, 0x00});
}

}  // namespace

bool modern_camera_uses_fov()
{
    return config().enabled && config().speed_fov > 0.0f;
}

float modern_camera_fov_scale()
{
    if (!is_set(g_fov_scale - 1.0f)) {
        return 1.0f;
    }

    auto *game = var<uint8_t *>(0x009682E0);
    auto *camera = var<void *>(0x00959A70);
    if (game == nullptr || camera == nullptr || var<void *>(reinterpret_cast<uint32_t>(game) + 0x50) == nullptr) {
        return 1.0f;
    }

    // game::get_current_view_camera: cutscenes, comic panels and debug cameras return another one.
    using function_t = void *(__fastcall *)(void *, void *, int);
    return reinterpret_cast<function_t>(0x00514A50)(game, nullptr, 0) == camera ? g_fov_scale : 1.0f;
}

void modern_camera_patch()
{
    const auto &c = config();
    const bool input = (is_set(c.auto_center_delay) || c.stick_smoothing > 0.0f || c.mouse_smoothing > 0.0f);
    const bool distance = is_set(c.distance);
    if (!c.enabled || (!input && !distance && !is_set(c.height) && !modern_camera_uses_fov())) {
        return;
    }

    // Also called later, when a value is changed in the menu. Hooks that are in once stay and do nothing with 0.
    static bool s_tested = false;
    static bool s_known = false;
    if (!s_tested) {
        s_tested = true;
        s_known = original_code_present();
        if (!s_known) {
            log_line("follow camera stays original");
        } else {
            code_patch::pointer(SHAKE_SLOT, &shake_advance);
        }
    }
    if (!s_known) {
        return;
    }

    static bool s_input = false;
    if ((input || distance) && !s_input) {
        s_input = true;
        code_patch::call(0x004B54E6, &axis_update);
        code_patch::call(0x004B54F3, &axis_update);
        code_patch::pointer(LOOKAROUND_SLOT, &lookaround_advance);
        code_patch::call(0x004B71B9, &recenter_position);
    }

    static bool s_distance = false;
    if (distance && !s_distance) {
        s_distance = true;
        code_patch::pointer(PASSIVE_SLOT, &passive_advance);
    }

    // fcom [0.25 * 0.25] and fdivr [0.25]: limit per frame, replaced by the smoothing in seconds
    static bool s_limit = false;
    if (c.stick_smoothing > 0.0f && !s_limit) {
        code_patch::pointer(0x004B5695, &g_stick_limit_sq);
        code_patch::pointer(0x004B56A4, &g_stick_limit);
    } else if (!(c.stick_smoothing > 0.0f) && s_limit) {
        code_patch::pointer(0x004B5695, reinterpret_cast<const void *>(0x008820D8));
        code_patch::pointer(0x004B56A4, reinterpret_cast<const void *>(0x00881B28));
    }
    s_limit = c.stick_smoothing > 0.0f;
}

void reload::camera()
{
    stored_config() = read_config();
    if (!config().enabled) {
        stored_config() = {};  // everything original, the hooks stay
        stored_config().speed_fov_full = 1.0f;
    }
    if (!(config().speed_fov > 0.0f)) {
        g_fov_scale = 1.0f;
    }
    modern_camera_patch();
}
