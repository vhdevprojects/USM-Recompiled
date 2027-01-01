// Grey screen after a web zip from a wall
//
// The matrix of the hero turns into zeros and NaN, the camera follows and nothing of the world is visible any more.
// Two parts:
//  - the motion compensator of the zip from a wall (type 504, vtable 0x00878730): flight time and step are checked
//  - safety net: after every step of the simulation that moves something, hero and camera are compared with their
//    last valid state. The first step that breaks them is named in usm_modern.log, then the valid state comes back.
// Every correction is logged, nothing is repaired silently.

#include "pose_guard.h"

#include "controller_ini.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>
#include <string>
#include <utility>

namespace {

constexpr const char *SECTION = "Guard";

constexpr uint32_t ZIP_VTABLE = 0x00878730;
constexpr uint32_t ZIP_SPEED = 0x009599E4;        // float, read once per session by the original
constexpr uint32_t ZIP_SPEED_GUARD = 0x009599E8;  // bit 0: has been read
constexpr float FALLBACK_ZIP_SPEED = 30.0f;
constexpr float SHORTEST_FLIGHT = 0.001f;
constexpr float MAX_COORDINATE = 20000.0f;
constexpr float MAX_ZIP_DISTANCE = 500.0f;

struct matrix {
    float m[4][4];
};

struct {
    bool enabled = true;
    bool log_zips = false;
    float test_fault = 0.0f;
    int test_missing = 0;  // 1: every figure asks the mission for its animations, 2: the same without the guard
} g_config;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Guard] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

// First 40 reports in full, then one per second, so a permanent fault does not fill the disk
bool may_log()
{
    static int s_count = 0;
    static DWORD s_last = 0;
    const auto now = GetTickCount();
    if (s_count >= 40 && now - s_last < 1000) {
        return false;
    }

    ++s_count;
    s_last = now;
    return true;
}

// By the bits: does not depend on the floating point options of the compiler
bool finite(const float &value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return (bits & 0x7F800000) != 0x7F800000;
}

bool finite3(const float *v)
{
    return finite(v[0]) && finite(v[1]) && finite(v[2]);
}

float length(const float *v)
{
    return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

bool usable(const matrix &po)
{
    for (int row = 0; row < 3; ++row) {
        if (!finite3(po.m[row])) {
            return false;
        }

        const float size = length(po.m[row]);
        if (!(size > 0.01f && size < 100.0f)) {
            return false;
        }
    }

    const float *p = po.m[3];
    return finite3(p) && std::fabs(p[0]) < MAX_COORDINATE && std::fabs(p[1]) < MAX_COORDINATE &&
           std::fabs(p[2]) < MAX_COORDINATE;
}

template <typename T>
T &at(void *object, uint32_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

uint32_t slot(void *object, uint32_t offset)
{
    return *reinterpret_cast<uint32_t *>(at<uint32_t>(object, 0) + offset);
}

const matrix *abs_po(void *entity)
{
    if (at<uint32_t>(entity, 0x8) & 0x10000000) {
        reinterpret_cast<void(__fastcall *)(void *, void *, bool)>(0x004DB590)(entity, nullptr, true);
    }

    return at<const matrix *>(entity, 0x14);
}

void set_abs_po(void *entity, const matrix &po)
{
    reinterpret_cast<void(__cdecl *)(void *, const matrix *)>(0x004E1100)(entity, &po);
}

void *hero()
{
    auto *world = var<void *>(0x0095C770);
    return world != nullptr ? at<void *>(world, 0x230) : nullptr;
}

void *physics_of(void *entity)
{
    using has_t = bool(__fastcall *)(void *);
    using get_t = void *(__fastcall *)(void *);
    return reinterpret_cast<has_t>(slot(entity, 0x124))(entity) ? reinterpret_cast<get_t>(slot(entity, 0x128))(entity)
                                                                : nullptr;
}

int loco_mode()
{
    auto *entity = hero();
    auto *controller = entity != nullptr ? at<void *>(entity, 0x8C) : nullptr;
    return controller != nullptr ? at<int>(controller, 0xC) : -1;
}

int camera_mode()
{
    auto *camera = var<void *>(0x00959A70);
    return camera != nullptr ? at<int>(camera, 0x1C0) : -1;
}

// Keeps the last finite value of every number of an object. After a fault only values that turned from a finite
// number into NaN or infinity go back, everything else stays as it is.
template <size_t SIZE>
struct number_keeper {
    void *owner = nullptr;
    uint32_t values[SIZE / 4]{};

    static bool broken(uint32_t bits)
    {
        return (bits & 0x7F800000) == 0x7F800000 && bits != 0xFFFFFFFF;
    }

    void keep(void *object)
    {
        owner = object;
        std::memcpy(values, object, SIZE);
    }

    int repair(void *object)
    {
        if (owner != object) {
            return 0;
        }

        auto *current = static_cast<uint32_t *>(object);
        int count = 0;
        for (size_t i = 0; i < std::size(values); ++i) {
            if (broken(current[i]) && !broken(values[i])) {
                current[i] = values[i];
                ++count;
            }
        }

        return count;
    }
};

struct {
    // Zip from a wall
    float hit_pos[3]{};
    float hit_norm[3]{};
    float flight_time = 0.0f;
    float progress = 0.0f;
    float speed = 0.0f;
    DWORD zip_time = 0;

    // Last valid state
    matrix hero_po{};
    matrix camera_po{};
    bool hero_known = false;
    void *camera = nullptr;
    number_keeper<0x1B0> physics;
    number_keeper<0x204> camera_numbers;
    float played = 0.0f;
} g;

void describe(const char *what, const char *where, const matrix &bad, const matrix *good, float seconds)
{
    if (!may_log()) {
        return;
    }

    const auto &b = bad.m;
    log_line("%s invalid after %s: [%g %g %g] [%g %g %g] [%g %g %g] pos [%g %g %g], dt %g, camera mode %d, loco mode %d",
             what, where, b[0][0], b[0][1], b[0][2], b[1][0], b[1][1], b[1][2], b[2][0], b[2][1], b[2][2], b[3][0],
             b[3][1], b[3][2], seconds, camera_mode(), loco_mode());
    if (good != nullptr) {
        log_line("  restored pos [%g %g %g] | last wall zip %lu ms ago: target [%g %g %g] normal [%g %g %g] time %g "
                 "progress %g speed %g",
                 good->m[3][0], good->m[3][1], good->m[3][2],
                 static_cast<unsigned long>(g.zip_time != 0 ? GetTickCount() - g.zip_time : 0), g.hit_pos[0],
                 g.hit_pos[1], g.hit_pos[2], g.hit_norm[0], g.hit_norm[1], g.hit_norm[2], g.flight_time, g.progress,
                 g.speed);
    } else {
        log_line("  no valid state known yet, left as it is");
    }
}

void check(const char *where, float seconds)
{
    if (auto *entity = hero(); entity != nullptr && at<void *>(entity, 0x14) != nullptr) {
        const matrix now = *abs_po(entity);
        auto *physics = physics_of(entity);
        if (usable(now)) {
            g.hero_po = now;
            g.hero_known = true;
            if (physics != nullptr) {
                g.physics.repair(physics);
                g.physics.keep(physics);
            }
        } else {
            describe("hero", where, now, g.hero_known ? &g.hero_po : nullptr, seconds);
            if (g.hero_known) {
                set_abs_po(entity, g.hero_po);
                if (physics != nullptr) {
                    g.physics.repair(physics);
                }
            }
        }
    } else {
        g.hero_known = false;
    }

    auto *camera = var<void *>(0x00959A70);
    if (camera == nullptr || at<void *>(camera, 0x14) == nullptr) {
        g.camera = nullptr;
        return;
    }

    const matrix now = *abs_po(camera);
    if (usable(now)) {
        g.camera_po = now;
        g.camera = camera;
        g.camera_numbers.repair(camera);
        g.camera_numbers.keep(camera);
    } else {
        const bool known = g.camera == camera;
        describe("camera", where, now, known ? &g.camera_po : nullptr, seconds);
        if (known) {
            set_abs_po(camera, g.camera_po);
            g.camera_numbers.repair(camera);
        }
    }
}

// ---- Zip from a wall ----

using activate_t = void(__fastcall *)(void *, void *, void *);
using advance_t = void(__fastcall *)(void *, void *, float);
using apply_t = void(__fastcall *)(void *, void *, void *, matrix *);

activate_t g_zip_activate = nullptr;
advance_t g_zip_advance = nullptr;
apply_t g_zip_apply = nullptr;

void remember_zip(void *self)
{
    std::memcpy(g.hit_norm, &at<float>(self, 0x44), sizeof(g.hit_norm));
    std::memcpy(g.hit_pos, &at<float>(self, 0x50), sizeof(g.hit_pos));
    g.flight_time = at<float>(self, 0x5C);
    g.progress = at<float>(self, 0x60);
    g.speed = var<float>(ZIP_SPEED);
}

void __fastcall zip_activate(void *self, void *, void *als)
{
    // The original keeps the speed of the very first zip for all others, even if it was read before it was set
    auto &speed = var<float>(ZIP_SPEED);
    const float before = speed;
    var<uint32_t>(ZIP_SPEED_GUARD) &= ~1u;

    g_zip_activate(self, nullptr, als);

    const float *from = &at<float>(self, 0x2C);
    float *target = &at<float>(self, 0x50);
    const float delta[3]{target[0] - from[0], target[1] - from[1], target[2] - from[2]};
    const float distance = length(delta);
    const float read = speed;
    const bool speed_ok = finite(read) && read > 0.1f;
    const bool target_ok = finite3(target) && finite(distance) && distance < MAX_ZIP_DISTANCE;
    const float time = at<float>(self, 0x5C);

    if (!speed_ok) {
        speed = finite(before) && before > 0.1f ? before : FALLBACK_ZIP_SPEED;
    }

    g.zip_time = GetTickCount();
    const bool time_ok = finite(time) && time >= SHORTEST_FLIGHT;
    if (g_config.log_zips || !speed_ok || !target_ok || !time_ok) {
        if (may_log()) {
            log_line("wall zip: from [%g %g %g] to [%g %g %g] normal [%g %g %g], %g m, speed %g, time %g%s%s%s", from[0],
                     from[1], from[2], target[0], target[1], target[2], at<float>(self, 0x44), at<float>(self, 0x48),
                     at<float>(self, 0x4C), distance, read, time, speed_ok ? "" : " | bad speed",
                     target_ok ? "" : " | bad target", time_ok ? "" : " | bad time");
        }
    }

    if (!target_ok) {
        std::memcpy(target, from, 3 * sizeof(float));
        at<float>(self, 0x5C) = SHORTEST_FLIGHT;
    } else if (!speed_ok || !time_ok) {
        at<float>(self, 0x5C) = std::max(distance / speed, SHORTEST_FLIGHT);
    }

    remember_zip(self);
}

void __fastcall zip_advance(void *self, void *, float seconds)
{
    g_zip_advance(self, nullptr, seconds);
    remember_zip(self);
}

// Adds the movement of the animation to the hero
void __fastcall zip_apply(void *self, void *, void *entity, matrix *delta)
{
    if (!usable(*delta)) {
        if (may_log()) {
            const auto &d = delta->m;
            log_line("wall zip: movement of the animation invalid [%g %g %g] [%g %g %g] [%g %g %g] pos [%g %g %g], left out",
                     d[0][0], d[0][1], d[0][2], d[1][0], d[1][1], d[1][2], d[2][0], d[2][1], d[2][2], d[3][0], d[3][1],
                     d[3][2]);
        }

        *delta = matrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
    }

    remember_zip(self);
    const matrix before = *abs_po(entity);
    if (!usable(before) && may_log()) {
        log_line("wall zip: hero invalid before the movement of the animation, time %g, progress %g, speed %g",
                 g.flight_time, g.progress, g.speed);
    }

    g_zip_apply(self, nullptr, entity, delta);
}

template <typename T>
void hook_slot(uint32_t offset, uint32_t original, T &previous, T replacement)
{
    auto &entry = var<uint32_t>(ZIP_VTABLE + offset);
    if (entry != original) {
        log_line("unexpected entry 0x%08X at 0x%08X, left as it is", static_cast<unsigned>(entry),
                 static_cast<unsigned>(ZIP_VTABLE + offset));
        return;
    }

    previous = reinterpret_cast<T>(entry);
    set_vfunc(ZIP_VTABLE + offset, reinterpret_cast<uint32_t>(replacement));
}

// ---- Steps of the simulation, world_dynamics_system::frame_advance (0x00558320) ----

using step_t = void(__cdecl *)(float);

struct step {
    uint32_t address;
    const char *name;
};

constexpr step STEPS[]{
    {0x00558442, "AI (0x558442)"},
    {0x0055844B, "AI paths (0x55844B)"},
    {0x00558451, "animation (0x558451)"},
    {0x00558457, "0x558457"},
    {0x005584B2, "physics (0x5584B2)"},
    {0x005584B8, "standing (0x5584B8)"},
    {0x005584DC, "0x5584DC"},
    {0x005584F4, "0x5584F4"},
    {0x0055850C, "0x55850C"},
    {0x0055853B, "end of the step (0x55853B)"},
};

step_t g_steps[std::size(STEPS)]{};

template <size_t INDEX>
void __cdecl run_step(float seconds)
{
    if constexpr (INDEX == 0) {
        check("the previous frame", seconds);
        if (g_config.test_fault > 0.0f && hero() != nullptr) {
            const bool waiting = g.played < g_config.test_fault;
            g.played += seconds;
            if (waiting && g.played >= g_config.test_fault) {
                log_line("test: position of the hero destroyed");
                matrix fault{};
                fault.m[3][0] = fault.m[3][1] = fault.m[3][2] = std::numeric_limits<float>::quiet_NaN();
                fault.m[3][3] = 1.0f;
                set_abs_po(hero(), fault);
            }
        }
    }

    g_steps[INDEX](seconds);
    check(STEPS[INDEX].name, seconds);
}

template <size_t... INDEX>
void hook_steps(std::index_sequence<INDEX...>)
{
    const auto hook = [](size_t index, step_t replacement) {
        const uint32_t address = STEPS[index].address;
        if (var<uint8_t>(address) != 0xE8) {
            log_line("no call at 0x%08X, step not watched", static_cast<unsigned>(address));
            return;
        }

        // May already lead to one of our own functions
        g_steps[index] = reinterpret_cast<step_t>(address + 5 + var<uint32_t>(address + 1));
        REDIRECT(address, replacement);
    };
    (hook(INDEX, &run_step<INDEX>), ...);
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// A figure that is thrown (car on a policeman, 27 December) gets a push for its loose body. The original reads the
// weight of the first body without asking whether there is one: crash at 0x004A4BB5. Without a body the push is left
// out, as 0x007A09A0 does a few lines later for the same list.

extern "C" [[gnu::used]] void __cdecl pose_guard_no_body()
{
    if (may_log()) {
        log_line("thrown figure without a loose body, push left out");
    }
}

[[gnu::naked]] void throw_push()
{
    asm("test ebp, ebp\n\t"
        "je 1f\n\t"
        "mov ecx, [ebp + 0x28]\n\t"
        "test ecx, ecx\n\t"
        "je 1f\n\t"
        "cmp dword ptr [ecx], 0\n\t"
        "je 1f\n\t"
        "fld dword ptr ds:[0x0086F840]\n\t"
        "push 0x004A4BBE\n\t"
        "ret\n\t"
        "1:\n\t"
        "call _pose_guard_no_body\n\t"
        "push 0x004A4BF4\n\t"
        "ret");
}

void hook_throw()
{
    constexpr uint8_t ORIGINAL[] = {0x8B, 0x4D, 0x28, 0xD9, 0x05, 0x40, 0xF8, 0x86, 0x00};
    auto *code = reinterpret_cast<uint8_t *>(0x004A4BB5);
    if (std::memcmp(code, ORIGINAL, sizeof(ORIGINAL)) != 0) {
        log_line("throw: unknown code, not guarded");
        return;
    }
    DWORD old = 0;
    if (VirtualProtect(code, sizeof(ORIGINAL), PAGE_EXECUTE_READWRITE, &old)) {
        const auto distance = static_cast<int32_t>(reinterpret_cast<intptr_t>(&throw_push) - (0x004A4BB5 + 5));
        code[0] = 0xE9;
        std::memcpy(code + 1, &distance, sizeof(distance));
        std::memset(code + 5, 0x90, sizeof(ORIGINAL) - 5);
        VirtualProtect(code, sizeof(ORIGINAL), old, &old);
    }
}

// ---------------------------------------------------------------------------------------------
// A figure whose animation is not in its own pack (0x006C0A60) looks for it in the pack of the mission. In the free city that
// place can be empty, and the original reads its missing list of contents: crash at 0x0051F571 (28 December). Without a list
// the answer is "not found". The caller knows that answer and takes the default animation.

uint8_t *__cdecl find_in_context(const uint32_t *key, int *size, void **slot)
{
    const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    if (g_config.test_missing > 0 && caller == 0x006C0AB0) {
        return nullptr;  // test: the pack of the figure has nothing, so the mission is asked
    }

    auto *const *first = var<void **>(0x00960160);
    auto *const *last = var<void **>(0x00960164);
    auto *context = first != nullptr && last != first ? last[-1] : nullptr;
    auto *contents = context != nullptr ? at<void *>(context, 0x1C) : nullptr;
    if (g_config.test_missing > 0 && caller == 0x006C0ADB) {
        if (may_log()) {
            log_line("test: 0x%08X asked in the pack of the mission, contents %p", static_cast<unsigned>(key[0]), contents);
        }
        contents = nullptr;
    }
    if (contents == nullptr && g_config.test_missing != 2) {
        if (may_log()) {
            log_line("no pack to look in for 0x%08X, type %u: not found", static_cast<unsigned>(key[0]), static_cast<unsigned>(key[1]));
        }
        return nullptr;
    }

    using find_t = uint8_t *(__fastcall *)(void *, void *, const uint32_t *, int *, void **);
    return reinterpret_cast<find_t>(0x0052AA70)(contents, nullptr, key, size, slot);
}

void hook_find_in_context()
{
    constexpr uint8_t ORIGINAL[] = {0x8B, 0x15, 0x60, 0x01, 0x96, 0x00};
    if (std::memcmp(reinterpret_cast<const void *>(0x00531B30), ORIGINAL, sizeof(ORIGINAL)) != 0) {
        log_line("lookup in a pack: unknown code, not guarded");
        return;
    }
    SET_JUMP(0x00531B30, find_in_context);
}

void pose_guard_patch()
{
    g_config.test_missing = modern_ini::get_int(SECTION, "TestMissingAnimation", 0);
    hook_find_in_context();
    hook_throw();
    g_config.enabled = true;  // a repair, no setting

    g_config.log_zips = modern_ini::get_int(SECTION, "LogZips", 0) != 0;
    g_config.test_fault = static_cast<float>(modern_ini::get_int(SECTION, "TestFault", 0));

    hook_slot(0x18, 0x004A2880, g_zip_activate, &zip_activate);
    hook_slot(0x24, 0x004959D0, g_zip_advance, &zip_advance);
    hook_slot(0x2C, 0x004A9390, g_zip_apply, &zip_apply);

    hook_steps(std::make_index_sequence<std::size(STEPS)>{});
}
