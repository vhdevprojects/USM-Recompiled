#include "storm_race.h"

#include "arena.h"
#include "controller.h"
#include "controller_ini.h"
#include "crimes.h"
#include "dialog.h"
#include "focus.h"
#include "hud.h"
#include "language.h"
#include "menu_shared.h"
#include "pad_names.h"
#include "photo.h"
#include "rewards.h"
#include "rich_text.h"
#include "side_jobs.h"
#include "suits.h"
#include "travel.h"
#include "ui_canvas.h"

#include "../event_manager.h"
#include "../game.h"
#include "../mission_stack_manager.h"
#include "../mstring.h"
#include "../resource_key.h"
#include "../resource_manager.h"
#include "../resource_pack_slot.h"
#include "../resource_pack_streamer.h"
#include "../resource_partition.h"
#include "../string_hash.h"
#include "utility.h"
#include "variable.h"
#include "../modapi/mod_events.h"
#include "../modapi/playthrough_records.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

// The races of the story are run by the script LM_STORM_RACES. It counts every win in the savegame
// (gv_torch_race_*_done, gv_total_storm_races_completed) and starts cutscenes by these counters, so it is not used here.
// This is a race of its own from the same parts: Johnny of the game with his own flying, the path graphs of
// PK_LM_FREE_STORM_RACES, the marks and speeds of the story, the spheres, sounds, music and the display of the game.
//
// Course: marker > packs are loaded > Johnny and the player stand at the start > 3-2-1 > race > result, again or away.
// The packs lie on the stack of the missions. A mission only starts when ours are gone, see get_script().

extern "C" {
extern float modern_render_fov;
extern float modern_render_aspect;
}

namespace {

using ui::vec2;

constexpr const char *SECTION = "StormRace";
constexpr float PI = 3.14159265f;
constexpr int COURSES = rewards::STORM_COURSES;
constexpr int GATES = 16;

// ---------------------------------------------------------------------------------------------
// Settings, log and best times

struct config_t {
    bool log = false;
    bool need_story = true;
    bool voices = true;
    bool music = true;
    float speed = 1;
    int key = 'T';
    std::string pad = "dpad_up";
    int test_key = 0;
    bool test_win = false;
    bool test_auto = false;
    float test_start = 0;
};
config_t g_cfg;

// Opening a file can take half a second, so a thread of its own writes (see crimes.cpp).
struct writer_t {
    SRWLOCK lock{};
    HANDLE wake = nullptr;
    bool failed = false;
    std::string log;
    std::string stats;
};
writer_t g_writer;

void write_waiting()
{
    AcquireSRWLockExclusive(&g_writer.lock);
    const std::string log = std::exchange(g_writer.log, {});
    const std::string stats = std::exchange(g_writer.stats, {});
    ReleaseSRWLockExclusive(&g_writer.lock);

    static const std::string dir = modern_ini::exe_dir();
    if (!log.empty()) {
        if (FILE *file = std::fopen((dir + "usm_modern.log").c_str(), "a")) {
            std::fwrite(log.data(), 1, log.size(), file);
            std::fclose(file);
        }
    }
    if (!stats.empty()) {
        // Complete new file first, so that a crash never leaves half of it
        const auto path = dir + "usm_storm.ini";
        const auto fresh = path + ".new";
        if (FILE *file = std::fopen(fresh.c_str(), "w")) {
            const bool complete = std::fwrite(stats.data(), 1, stats.size(), file) == stats.size();
            if (std::fclose(file) == 0 && complete) {
                MoveFileExA(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
            }
        }
    }
}

DWORD WINAPI write_thread(void *)
{
    while (WaitForSingleObject(g_writer.wake, INFINITE) == WAIT_OBJECT_0) {
        write_waiting();
    }
    return 0;
}

void wake_writer()
{
    if (g_writer.wake == nullptr && !g_writer.failed) {
        g_writer.wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        const HANDLE thread = (g_writer.wake != nullptr ? CreateThread(nullptr, 0, write_thread, nullptr, 0, nullptr) : nullptr);
        g_writer.failed = thread == nullptr;
        if (thread != nullptr) {
            CloseHandle(thread);
        }
    }
    if (g_writer.failed) {
        write_waiting();
    } else {
        SetEvent(g_writer.wake);
    }
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_cfg.log) {
        return;
    }
    char line[512];
    const int start = std::snprintf(line, sizeof(line), "%10lu [StormRace] ", GetTickCount());
    va_list args;
    va_start(args, format);
    std::vsnprintf(line + start, sizeof(line) - static_cast<size_t>(start), format, args);
    va_end(args);
    AcquireSRWLockExclusive(&g_writer.lock);
    g_writer.log.append(line).append("\n");
    ReleaseSRWLockExclusive(&g_writer.lock);
    wake_writer();
}

struct times_t {
    uint32_t playthrough = 0;  // see playthrough_records.h
    float best[COURSES]{};  // seconds, 0 = never won
    int wins[COURSES]{};
};

constexpr int UNSAVED = -1;
std::map<int, times_t> g_times;  // savegame slot -> times; UNSAVED is only kept in memory
int g_slot = UNSAVED;

times_t &times()
{
    return g_times[g_slot];
}

void load_times()
{
    FILE *file = std::fopen((modern_ini::exe_dir() + "usm_storm.ini").c_str(), "r");
    if (file == nullptr) {
        return;
    }
    times_t *into = nullptr;
    char line[128];
    while (std::fgets(line, sizeof(line), file) != nullptr) {
        int number = 0;
        int whole = 0;
        int part = 0;
        if (std::sscanf(line, "[Slot%d]", &number) == 1) {
            into = playthrough_records::is_key(number) ? &g_times[number] : nullptr;
        } else if (into == nullptr) {
            continue;
        } else if (std::sscanf(line, "Playthrough=%d", &whole) == 1) {
            into->playthrough = static_cast<uint32_t>(whole);
        } else if (std::sscanf(line, "Best%d=%d.%3d", &number, &whole, &part) == 3 && number >= 1 && number <= COURSES) {
            into->best[number - 1] = std::clamp(static_cast<float>(whole) + static_cast<float>(part) * 0.001f, 0.0f, 3600.0f);
        } else if (std::sscanf(line, "Wins%d=%d", &number, &whole) == 2 && number >= 1 && number <= COURSES) {
            into->wins[number - 1] = std::clamp(whole, 0, 1000000);
        }
    }
    std::fclose(file);
}

void save_times()
{
    if (g_slot == UNSAVED) {
        return;
    }
    std::string text = "; Best times (seconds) and wins of the free races against Johnny Storm, per savegame slot (usm_modern.ini,\n"
                       "; [StormRace]). Deleting this file only resets these.\n";
    for (const auto &[slot, t] : g_times) {
        if (slot == UNSAVED) {
            continue;
        }
        text += "[Slot" + std::to_string(slot) + "]\nPlaythrough=" + std::to_string(t.playthrough) + "\n";
        for (int i = 0; i < COURSES; ++i) {
            const int ms = static_cast<int>(std::lround(t.best[i] * 1000));
            char line[80];
            std::snprintf(line, sizeof(line), "Best%d=%d.%03d\nWins%d=%d\n", i + 1, ms / 1000, ms % 1000, i + 1, t.wins[i]);
            text += line;
        }
    }
    AcquireSRWLockExclusive(&g_writer.lock);
    g_writer.stats = std::move(text);
    ReleaseSRWLockExclusive(&g_writer.lock);
    wake_writer();
}

// ---------------------------------------------------------------------------------------------
// Access to the game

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

    vec3 operator+(vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    vec3 operator-(vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    vec3 operator*(float f) const { return {x * f, y * f, z * f}; }
};

float dot(vec3 a, vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

float length(vec3 a)
{
    return std::sqrt(dot(a, a));
}

double precise(float f)
{
    return static_cast<double>(f);
}

uint32_t world()
{
    return var<uint32_t>(0x0095C770);
}

uint32_t hero()
{
    return world() != 0 && mem<int>(world() + 0x238) > 0 ? mem<uint32_t>(world() + 0x230) : 0;
}

uint32_t matrix_of(uint32_t entity)
{
    if ((mem<uint32_t>(entity + 8) & 0x10000000) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    return mem<uint32_t>(entity + 0x14);
}

vec3 position_of(uint32_t entity)
{
    return mem<vec3>(matrix_of(entity) + 0x30);
}

// Script variables, see crimes.cpp
float *variable(uint32_t pointer, uint32_t offset)
{
    const auto owner = var<uint32_t>(pointer);
    const auto block = owner == 0 ? 0 : mem<uint32_t>(owner + 4);
    return block == 0 ? nullptr : &mem<float>(block + offset);
}

int shared(uint32_t offset)
{
    const auto *value = variable(0x00965EF0, offset);
    return value != nullptr ? static_cast<int>(*value) : -1;
}

// Shared variables are not part of a savegame. Of the saved ones (0x00965EEC) nothing is ever written here.
constexpr uint32_t MISSION_STATUS = 0x84;
constexpr uint32_t AMBIENT_MUSIC_ALLOWED = 0x9C;
constexpr uint32_t MISSION_MUSIC_ACTIVE = 0xA0;
constexpr uint32_t ENABLE_EVENTS = 0x1FC;
constexpr uint32_t NEXT_EVENT_TIME = 0x2E4;
constexpr uint32_t TRICK_RACE_RUNNING = 0x378;
constexpr uint32_t TOUR_ACTIVE = 0x630;

bool g_claimed = false;  // the shared variable for races is set by this module

bool is_free_roam(uint32_t missions)
{
    return shared(MISSION_STATUS) == 0 && shared(ENABLE_EVENTS) == 1 && shared(TOUR_ACTIVE) == 0 && (g_claimed || shared(TRICK_RACE_RUNNING) == 0) &&
           mem<uint8_t>(missions + 0x80) == 0 && mem<int>(missions + 0xF0) == -1 && mem<uint32_t>(missions + 0x3C) == 0 &&
           mem<uint32_t>(missions + 0x40) == 0 && hero() != 0;
}

// --- Rays

struct hit_t {
    vec3 point;
    vec3 normal;
    uint32_t entity = 0;
};

bool ray(vec3 from, vec3 to, hit_t &hit)
{
    if (var<uint32_t>(0x00960070) == 0 || var<uint32_t>(0x00960064) == 0) {
        return false;
    }
    uint32_t region = 0;
    uint32_t box = 0;
    hit.entity = 0;
    return ccall<bool>(0x005C4DD0, &from, &to, var<uint32_t>(0x00960070), var<uint32_t>(0x00960064), &hit.point, &hit.normal, &region,
                       &hit.entity, &box, false);
}

bool ray_down(vec3 from, float depth, hit_t &hit)
{
    return ray(from, {from.x, from.y - depth, from.z}, hit);
}

bool is_flat(vec3 middle, float reach)
{
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * PI / 4;
        hit_t hit;
        if (!ray_down({middle.x + std::cos(angle) * reach, middle.y + 2, middle.z + std::sin(angle) * reach}, 4, hit) ||
            std::abs(hit.point.y - middle.y) > 0.3f) {
            return false;
        }
    }
    return true;
}

bool is_usable(vec3 position)
{
    const auto terrain = world() != 0 ? mem<uint32_t>(world() + 0x1AC) : 0;
    const auto region = terrain != 0 ? tcall<uint32_t>(0x0052DFF0, terrain, &position, 0u) : 0;
    if (region == 0 || (mem<uint32_t>(region + 0x50) & 0x10) == 0 || (mem<uint32_t>(region + 0x50) & 0x40101) != 0) {
        return false;  // not loaded, locked or an interior
    }
    const auto options = var<uint32_t>(0x0096858C);
    const bool limited = var<bool>(0x00921D78) && options != 0 && tcall<bool>(0x005B87E0, options, 0x7A);
    return !limited || ccall<uint32_t>(0x00532FF0, &position) != 0;
}

// --- Camera

struct camera_t {
    vec3 right, up, forward, position;
    float tan_x = 1;
    float tan_y = 1;
};

bool get_camera(camera_t &c)
{
    const auto camera = var<uint32_t>(0x00959A70);
    if (camera == 0 || mem<uint32_t>(camera + 0x14) == 0) {
        return false;
    }
    const auto m = matrix_of(camera);
    c.right = mem<vec3>(m);
    c.up = mem<vec3>(m + 0x10);
    c.forward = mem<vec3>(m + 0x20);
    c.position = mem<vec3>(m + 0x30);
    const auto screen = ui::screen_size();
    const bool patched = std::abs(modern_render_fov - 1.0f) > 0.0001f || std::abs(modern_render_aspect - 1.0f) > 0.0001f;
    const float fov = patched ? modern_render_fov : var<float>(0x0095FC5C);
    c.tan_x = std::tan(std::clamp(fov, 0.1f, 3.0f) * 0.5f);
    c.tan_y = c.tan_x / (patched ? std::max(modern_render_aspect, 0.1f) : 4.0f / 3);
    return screen.x > 0;
}

// x, y: -1 to 1 inside of the picture. false = behind the camera
bool project(const camera_t &c, vec3 point, vec2 &out)
{
    const auto way = point - c.position;
    const float z = dot(way, c.forward);
    out = {dot(way, c.right), dot(way, c.up)};
    if (z < 0.2f) {
        return false;
    }
    out = {out.x / (z * c.tan_x), out.y / (z * c.tan_y)};
    return true;
}

// --- Functions of the script library, called without a script

class script_call {
public:
    script_call &entity(uint32_t handle) { return put(handle); }
    script_call &text(const char *value) { return put(value); }
    script_call &number(float value) { return put(value); }
    script_call &vector(vec3 value) { return put(value.x).put(value.y).put(value.z); }

    // false = not finished, has to be repeated in the next picture with again = true
    bool run(uint32_t function, bool again = false)
    {
        alignas(16) static uint8_t s_thread[0x800]{};
        alignas(16) uint8_t stack[0x200]{};
        std::memcpy(stack + 0x40, data_, used_);
        const auto end = reinterpret_cast<uint32_t>(stack) + 0x40 + used_;
        const auto thread = reinterpret_cast<uint32_t>(s_thread);
        std::memcpy(stack + 0x184, &end, 4);
        std::memcpy(stack + 0x188, &thread, 4);
        using func_t = bool(__fastcall *)(void *, void *, void *, int);
        const bool finished = reinterpret_cast<func_t>(function)(nullptr, nullptr, stack, again ? 1 : 0);
        uint32_t top = 0;
        std::memcpy(&top, stack + 0x184, 4);
        if (finished && top > reinterpret_cast<uint32_t>(stack) + 0x40 && top <= reinterpret_cast<uint32_t>(stack) + 0x184) {
            std::memcpy(&result, reinterpret_cast<const void *>(top - 4), 4);
        }
        return finished;
    }

    float result = 0;

private:
    template <typename T>
    script_call &put(T value)
    {
        static_assert(sizeof(T) == 4);
        std::memcpy(data_ + used_, &value, 4);
        used_ += 4;
        return *this;
    }

    uint8_t data_[64]{};
    uint32_t used_ = 0;
};

constexpr uint32_t PUSH_MACHINE = 0x0066AD70;
constexpr uint32_t POP_MACHINE = 0x0066AF20;
constexpr uint32_t SET_POSITION = 0x0067AFF0;
constexpr uint32_t SET_XZ_FACING = 0x0067B150;
constexpr uint32_t SET_ABS_XZ_FACING = 0x006830E0;    // towards a point
constexpr uint32_t SAY_FILE = 0x0066D1F0;
constexpr uint32_t SET_PATH_GRAPH = 0x0067CD00;
constexpr uint32_t SET_PATH_START = 0x0067CE50;
constexpr uint32_t SET_PARAM_FLOAT = 0x0066A6C0;      // of an inode
constexpr uint32_t SET_AI_PARAM_STR = 0x0066A000;
constexpr uint32_t SET_AI_PARAM_HASH = 0x0066A080;
constexpr uint32_t SET_IFC_NUM = 0x0067D4F0;
constexpr uint32_t SET_IGNORE_LIMBO = 0x0066EB00;
constexpr uint32_t SET_DISTANCE_CLIP = 0x00666D70;
constexpr uint32_t SET_RENDER_COLOR = 0x0066BC20;
constexpr uint32_t SET_RENDER_SCALE = 0x0066BB90;
constexpr uint32_t SET_RENDER_ALPHA = 0x0066BD60;
constexpr uint32_t DISABLE_COLLISIONS = 0x00668F10;
constexpr uint32_t CANCEL_VELOCITY = 0x0066C920;
constexpr uint32_t ENABLE_CONTROLS = 0x00673AF0;
constexpr uint32_t CLEAR_CONTROLS = 0x00673B70;
constexpr uint32_t METER_ON = 0x00672A20;
constexpr uint32_t METER_OFF = 0x00672A40;
constexpr uint32_t METER_HERO = 0x00672A60;
constexpr uint32_t METER_RIVAL = 0x00672A90;
constexpr uint32_t METER_TYPES = 0x00672AC0;

// ---------------------------------------------------------------------------------------------
// Packs

uint32_t stack_manager()
{
    return var<uint32_t>(0x0096851C);
}

bool stack_is_busy()
{
    return tcall<int>(0x005BB640, stack_manager()) != 0;
}

resource_pack_slot *slot_of(const char *pack)
{
    auto *partition = resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION);
    if (partition == nullptr) {
        return nullptr;
    }
    const string_hash wanted{pack};
    for (auto *slot : partition->get_pack_slots()) {
        if (slot != nullptr && slot->get_name_key().m_hash == wanted) {
            return slot;
        }
    }
    return nullptr;
}

struct pack_t {
    std::string name;
    bool optional = false;
    bool pushed = false;
    bool skipped = false;
};
std::vector<pack_t> g_packs;

bool any_pack()
{
    return std::any_of(g_packs.begin(), g_packs.end(), [](const pack_t &p) { return p.pushed; });
}

enum class progress { working, done, failed };

progress load_packs()
{
    if (stack_is_busy()) {
        return progress::working;
    }
    for (auto &pack : g_packs) {
        if (pack.pushed || pack.skipped) {
            continue;
        }
        resource_pack_location location{};
        const resource_key key{string_hash{pack.name.c_str()}, RESOURCE_KEY_TYPE_PACK};
        auto *partition = resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION);
        if (partition == nullptr || slot_of(pack.name.c_str()) != nullptr ||
            !resource_manager::get_pack_file_stats(key, &location, nullptr, nullptr) ||
            !partition->has_room_for_slot(static_cast<int>(location.loc.m_size))) {
            log_line("pack %s: missing, in use or no room", pack.name.c_str());
            if (pack.optional) {
                pack.skipped = true;
                continue;
            }
            return progress::failed;
        }
        const mString name{pack.name.c_str()};
        reinterpret_cast<mission_stack_manager *>(stack_manager())->push_mission_pack(name, name, -1, false);
        pack.pushed = true;
        return progress::working;
    }
    for (const auto &pack : g_packs) {
        if (pack.skipped) {
            continue;
        }
        const auto *slot = slot_of(pack.name.c_str());
        if (slot == nullptr || !slot->is_pack_ready()) {
            log_line("pack %s was not loaded", pack.name.c_str());
            return progress::failed;
        }
    }
    return progress::done;
}

// One pack per call. true = all of them are gone
bool unload_packs()
{
    if (!any_pack()) {
        g_packs.clear();
        return true;
    }
    if (stack_is_busy()) {
        return false;
    }
    for (auto pack = g_packs.rbegin(); pack != g_packs.rend(); ++pack) {
        if (!pack->pushed) {
            continue;
        }
        const auto *slot = slot_of(pack->name.c_str());
        if (slot == nullptr) {
            pack->pushed = false;
            continue;
        }
        const auto &slots = resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION)->get_pack_slots();
        if (slots.empty() || slots.back() != slot) {
            static DWORD s_last = 0;
            if (GetTickCount() - s_last > 5000) {
                s_last = GetTickCount();
                log_line("something lies above %s, waiting", pack->name.c_str());
            }
            return false;
        }
        tcall<void>(0x005D22F0, stack_manager());
        pack->pushed = false;
        return false;
    }
    return false;
}


// ---------------------------------------------------------------------------------------------
// Figures and spheres

uint32_t find(uint32_t handle)
{
    return handle != 0 ? tcall<uint32_t>(0x00601660, reinterpret_cast<uint32_t>(&handle)) : 0;
}

uint32_t create(const char *pack, const char *name, vec3 at)
{
    auto *slot = slot_of(pack);
    if (slot == nullptr || !slot->is_pack_ready()) {
        return 0;
    }
    const string_hash hash{name};
    resource_manager::push_resource_context(slot);
    uint32_t entity = 0;
    const resource_key key{hash, RESOURCE_KEY_TYPE_ENTITY};
    if (resource_manager::get_resource(key, nullptr, nullptr) != nullptr) {
        entity = tcall<uint32_t>(0x005E0D40, world() + 0x74, hash, 0x82000u);
    }
    resource_manager::pop_resource_context();
    if (entity == 0) {
        log_line("%s cannot be created", name);
        return 0;
    }
    const vec3 nowhere{-999, -999, -999};
    tcall<void>(0x0048C600, entity, &nowhere);
    const auto handle = mem<uint32_t>(entity + 0x1C);
    script_call{}.entity(handle).vector(at).run(SET_POSITION);
    return handle;
}

void remove(uint32_t &handle)
{
    if (const auto entity = find(handle); entity != 0) {
        tcall<void>(0x005D6F70, world() + 0x74, entity);
    }
    handle = 0;
}

// --- Sounds of the script library. The owner is a script that gets a call when the sound is over; 0 = none.

uint32_t sound_slot(uint32_t id)
{
    return id != 0 && var<uint32_t>(0x0096BB38) != 0 ? tcall<uint32_t>(0x0064D6C0, reinterpret_cast<uint32_t>(&id)) : 0;
}

uint32_t play_sound(const char *name, bool music)
{
    if (var<uint32_t>(0x0096BB38) == 0) {
        return 0;
    }
    uint32_t id = 0;
    const string_hash hash{name};
    ccall<void>(0x0065F320, &id, 0u, hash, music ? 1 : 0);
    const auto slot = sound_slot(id);
    if (slot == 0) {
        return 0;
    }
    tcall<void>(0x0064DA00, slot, 0, 0);
    return id;
}

void fade_sound(uint32_t &id, float seconds)
{
    if (const auto slot = sound_slot(id); slot != 0) {
        tcall<void>(0x0064DC20, slot, seconds);
    }
    id = 0;
}

void raise(const char *signal)
{
    event_manager::raise_event(string_hash{signal}, entity_base_vhandle{0});
}

// ---------------------------------------------------------------------------------------------
// Courses. Marks, starts and speeds are the values of the story (STORM_RACE000 to STORM_RACE02), same order as in
// PK_LM_FREE_STORM_RACES.

struct gate_t {
    float x, y, z, radius;
};

struct course_t {
    const char *path;
    language::phrase name;
    float speed;     // Johnny, m/s
    vec3 marker;
    vec3 hero;
    vec3 johnny;
    gate_t gates[GATES];
};

constexpr vec3 ROOF{-251.0f, 163.0f, 59.5f};  // Baxter Building

constexpr course_t COURSE[COURSES] = {
    {"TORCHNITS_RACE1",
     words<"HOT PURSUIT", "POURSUITE ARDENTE", "HEISSE JAGD", "PERSECUCIÓN ARDIENTE", "CACCIA ROVENTE">,
     27, ROOF, {-250.028f, 162.982f, 59.971f}, {-246.5f, 164.0f, 60.0f},
     {{-244.29f, 152.98f, -43.55f, 8}, {-302.94f, 34.31f, -159.96f, 8}, {-395.17f, 45.37f, -209.21f, 8}, {-528.66f, 40.74f, -137.89f, 8},
      {-606.41f, 25.8f, -186.88f, 8}, {-711.65f, 45.39f, -317.84f, 8}, {-964.92f, 5.98f, -432.62f, 8}, {-1042.75f, 27.38f, -553.82f, 8},
      {-1063.78f, 29.42f, -701.31f, 8}, {-1025.86f, 0.98f, -843.66f, 10}, {-832.03f, 30.6f, -482.1f, 10}, {-740.27f, 44.8f, -239.01f, 10},
      {-530.67f, 10.57f, -171.77f, 10}, {-409.54f, 10.4f, -149.12f, 10}, {-297.25f, 18.01f, -210.42f, 10}, {-250.6f, 162.98f, 59.59f, 10}}},
    {"TORCHNITS_RACE2",
     words<"TRIAL BY FIRE", "L'ÉPREUVE DU FEU", "FEUERPROBE", "PRUEBA DE FUEGO", "PROVA DEL FUOCO">,
     32, ROOF, {-250.778f, 162.982f, 59.827f}, {-248.1f, 164.1f, 61.0f},
     {{-152.73f, 67.56f, -118.95f, 6}, {83.11f, 85.47f, -127.52f, 6}, {163.6f, 42.85f, -374.97f, 6}, {307.55f, 70.84f, -593.06f, 6},
      {296.63f, 75.13f, -749.24f, 6}, {366.35f, 110.68f, -824.91f, 6}, {206.97f, 21.04f, -1128.42f, 6}, {267.03f, 52.27f, -1231.81f, 6},
      {236.95f, 2.3f, -1256.23f, 6}, {131.82f, 33.98f, -1257.17f, 6}, {129.28f, 47.44f, -1138.11f, 6}, {203.74f, 72.17f, -927.58f, 6},
      {59.17f, 9.98f, -626.49f, 6}, {-215.01f, 55.51f, -400.04f, 6}, {-260.21f, 110.2f, -165.93f, 7.5f}, {-250.33f, 162.98f, 59.93f, 5}}},
    {"TORCHNITS_PATH_000",
     words<"FIRST SPARK", "PREMIÈRE ÉTINCELLE", "ERSTER FUNKE", "PRIMERA CHISPA", "PRIMA SCINTILLA">,
     19, {-985.1f, 17.2f, -737.6f}, {-987.241f, 16.963f, -727.406f}, {-985.5f, 18.9f, -730.4f},
     {{-895.88f, 10.98f, -704.71f, 10}, {-590.74f, 8.31f, -694.99f, 10}, {-596.31f, 6.95f, -535.48f, 10}, {-593.49f, 8.21f, -359.64f, 10},
      {-620.66f, 8.45f, -234.97f, 10}, {-930.08f, 9.41f, -224.78f, 8}, {-940.04f, 7.06f, -149.88f, 10}, {-1115.03f, 9.83f, -160.15f, 10},
      {-1131.7f, 32.7f, -229.07f, 10}, {-1194.27f, 28.99f, -317.82f, 10}, {-1204.43f, 7.06f, -549.98f, 10}, {-1305.91f, 6.1f, -549.21f, 10},
      {-1340.13f, 6.33f, -569.64f, 10}, {-1325.59f, 5.87f, -704.95f, 10}, {-1188.03f, 9.35f, -704.11f, 8}, {-985.28f, 18.44f, -732.08f, 10}}},
    {"TORCHNITS_PATH_00",
     words<"ROOFTOP HEAT", "TOITS EN FEU", "DÄCHER IN FLAMMEN", "AZOTEAS EN LLAMAS", "TETTI IN FIAMME">,
     22, ROOF, {-250.317f, 162.982f, 59.882f}, {-249.4f, 164.0f, 56.9f},
     {{-121.21f, 131.84f, 70.07f, 11}, {-33.11f, 138.98f, 129.03f, 11}, {-11.54f, 134.59f, 216.81f, 8}, {34.34f, 134.7f, 258.19f, 11},
      {82.6f, 113.98f, 291.16f, 10}, {154.04f, 156.48f, 222.47f, 10}, {126.18f, 169.68f, 137.47f, 11}, {110.08f, 152.98f, 72.48f, 10},
      {100.17f, 125.98f, 104.75f, 8}, {45.4f, 45.23f, 112.62f, 8}, {62.52f, 25.78f, 195.07f, 10}, {69.22f, 28.67f, 262.93f, 10},
      {104.95f, 25.78f, 260.29f, 10}, {-9.77f, 60.78f, 89.88f, 11}, {-144.67f, 120.98f, 90.17f, 11}, {-251.63f, 162.98f, 59.18f, 5}}},
};

vec3 place_of(const gate_t &g)
{
    return {g.x, g.y, g.z};
}

constexpr const char *JOHNNY_PACK = "CH_VWR_JOHNNY_STORM";
constexpr const char *COURSE_PACK = "PK_LM_FREE_STORM_RACES";
constexpr const char *SPHERE_PACK = "TORCH_RACE_RES";

// ---------------------------------------------------------------------------------------------
// State

enum class phase { idle, loading, placing, countdown, racing, result, leaving };

struct race_t {
    phase now = phase::idle;
    int course = 0;
    float in_phase = 0;
    bool quiet = false;         // taken away before the countdown, no message
    bool again = false;         // the result was followed by another start
    bool placed = false;        // player was sent to the start

    uint32_t johnny = 0;
    uint32_t spheres[2]{};      // the next mark and the one behind it
    bool flying = false;        // the machine for flying is on top
    bool take_off = false;      // it still has to be put there
    bool unfinished = false;    // the last call for a machine has to be repeated
    bool carried = false;       // moved along the course by this module
    float still = 0;            // seconds without movement
    vec3 johnny_at;
    std::vector<vec3> way;
    std::vector<float> arc;     // metres from the start
    float gate_arc[GATES]{};
    float covered = 0;

    int gates = 0;
    int rival_gates = 0;
    float time = 0;
    float off_course = 0;
    float held = 0;             // seconds the key is held down to give up
    float auto_wait = 0;        // TestAuto: seconds since the last mark
    int flame = 0;              // pictures until the variable for races is set again
    uint32_t music = 0;
    bool music_claimed = false;
    bool meter = false;

    bool won = false;
    bool record = false;
    float old_best = 0;
    int tokens = 0;
};
race_t g_race;

bool g_evict = false;      // a mission wants to start, everything of ours has to go
bool g_locked = false;     // controls of the player
bool g_open = false;       // marks are shown
vec3 g_marks[COURSES];
bool g_marks_known = false;
int g_near = -1;           // course whose start is in reach
int g_next_test = 0;
vec3 g_hero;
bool g_hero_known = false;
float g_warp = 0;          // seconds in which a jump of the player is ours
float g_message = 0;       // seconds the message about a cancelled race stays
DWORD g_drawn = 0;

constexpr float START_DISTANCE = 3.5f;
constexpr float RESULT_SECONDS = 14;
constexpr float GIVE_UP_SECONDS = 1.2f;
constexpr float FAR_AWAY = 220;
constexpr float FAR_SECONDS = 10;

void go(phase next)
{
    g_race.now = next;
    g_race.in_phase = 0;
}

void set_shared(uint32_t offset, float value)
{
    if (auto *v = variable(0x00965EF0, offset); v != nullptr) {
        *v = value;
    }
}

// Tells the scripts, side_jobs.cpp and crimes.cpp that a race is on
void claim(bool on)
{
    if (on != g_claimed) {
        g_claimed = on;
        set_shared(TRICK_RACE_RUNNING, on ? 1.0f : 0.0f);
        crimes_set_hold(on);
    }
}

void lock_controls(bool on)
{
    if (on != g_locked && hero() != 0) {
        script_call{}.number(on ? 0.0f : 1.0f).run(ENABLE_CONTROLS);
        script_call{}.run(CLEAR_CONTROLS);
    }
    g_locked = on;
}

void show_meter(bool on)
{
    if (on != g_race.meter && var<uint32_t>(0x00937B18) != 0) {
        script_call{}.run(on ? METER_ON : METER_OFF);
        if (on) {
            script_call{}.number(0).number(1).run(METER_TYPES);  // Spider-Man against the Torch
        }
    }
    g_race.meter = on;
}

void start_music()
{
    if (!g_cfg.music) {
        return;
    }
    set_shared(AMBIENT_MUSIC_ALLOWED, 0);
    set_shared(MISSION_MUSIC_ACTIVE, 1);
    raise("AMBIENT_MUSIC_FADE_OUT");
    g_race.music_claimed = true;
    g_race.music = play_sound("cit_01rc01_mus", true);
}

void stop_music()
{
    fade_sound(g_race.music, 1);
    if (g_race.music_claimed) {
        set_shared(MISSION_MUSIC_ACTIVE, 0);
        set_shared(AMBIENT_MUSIC_ALLOWED, 1);
        g_race.music_claimed = false;
    }
}

// The lines of both are spoken by the player's figure, as in the story: Johnny may be far away
void say(const char *line)
{
    const auto h = hero();
    if (g_cfg.voices && h != 0 && mem<uint32_t>(h + 0x38) != 0) {
        script_call{}.entity(mem<uint32_t>(h + 0x1C)).text(line).number(0).number(2).run(SAY_FILE);
    }
}

void send_hero(vec3 to)
{
    g_warp = 3;
    ccall<void>(0x0064D280, &to, 1);
}

// The player looks at the first mark, the camera stands behind him: malor, set_abs_xz_facing and
// spiderman_camera_autocorrect(0) of the story race, only that he looks at Johnny there
void face_first_mark(bool always)
{
    const auto h = hero();
    if (h == 0) {
        return;
    }
    const auto mark = place_of(COURSE[g_race.course].gates[0]);
    auto way = mark - position_of(h);
    auto look = mem<vec3>(matrix_of(h) + 0x20);
    way.y = look.y = 0;
    const float size = length(way) * length(look);
    if (!always && size > 0.001f && dot(way, look) > 0.98f * size) {
        return;  // still less than 12 degrees off
    }
    script_call{}.entity(mem<uint32_t>(h + 0x1C)).vector(mark).run(SET_ABS_XZ_FACING);
    if (const auto camera = var<uint32_t>(0x00959A70); camera != 0) {
        tcall<void>(mem<uint32_t>(mem<uint32_t>(camera) + 0x2D0), camera, 0.0f);
    }
}

// ---------------------------------------------------------------------------------------------
// Course and Johnny

// Points of the path graph, as Johnny flies them
bool read_way()
{
    auto &r = g_race;
    r.way.clear();
    r.arc.clear();
    const auto manager = world() + 0x14;
    const string_hash wanted{COURSE[r.course].path};
    uint32_t graph = 0;
    for (auto i = mem<uint32_t>(manager + 4); i != 0 && i < mem<uint32_t>(manager + 8); i += 4) {
        const auto one = mem<uint32_t>(i);
        if (one != 0 && mem<string_hash>(one) == wanted) {
            graph = one;
        }
    }
    const int count = graph != 0 ? mem<int>(graph + 0xC) : 0;
    const auto nodes = graph != 0 ? mem<uint32_t>(graph + 0x10) : 0;
    if (nodes == 0 || count < 2 || count > 1000) {
        log_line("course %s is not there", COURSE[r.course].path);
        return false;
    }
    float way = 0;
    for (int i = 0; i < count; ++i) {
        const auto node = mem<uint32_t>(nodes + static_cast<uint32_t>(i) * 4);
        if (node == 0) {
            return false;
        }
        const auto at = mem<vec3>(node);
        way += r.way.empty() ? 0 : length(at - r.way.back());
        r.way.push_back(at);
        r.arc.push_back(way);
    }

    // How far along the course each mark lies. The last one is the start again, so only the end counts for it.
    float from = 0;
    for (int g = 0; g < GATES; ++g) {
        const auto gate = place_of(COURSE[r.course].gates[g]);
        float nearest = 1e9f;
        float found = from;
        for (size_t i = 1; i < r.way.size(); ++i) {
            if (r.arc[i] < from || (g == GATES - 1 && r.arc[i] < way * 0.95f)) {
                continue;
            }
            const auto a = r.way[i - 1];
            const auto step = r.way[i] - a;
            const float size = dot(step, step);
            const float part = size > 0 ? std::clamp(dot(gate - a, step) / size, 0.0f, 1.0f) : 0;
            if (const float d = length(gate - a - step * part); d < nearest) {
                nearest = d;
                found = r.arc[i - 1] + (r.arc[i] - r.arc[i - 1]) * part;
            }
        }
        if (nearest > 12) {
            log_line("mark %d does not lie on the course", g + 1);
            return false;
        }
        r.gate_arc[g] = from = found;
    }
    return true;
}

vec3 point_of_way(float covered, vec3 &direction)
{
    const auto &r = g_race;
    size_t i = 1;
    while (i + 1 < r.way.size() && r.arc[i] < covered) {
        ++i;
    }
    const auto step = r.way[i] - r.way[i - 1];
    const float size = std::max(r.arc[i] - r.arc[i - 1], 0.001f);
    direction = step * (1 / size);
    return r.way[i - 1] + step * std::clamp((covered - r.arc[i - 1]) / size, 0.0f, 1.0f);
}

// Nearest point of the course a little before or behind the last one
float follow_way(vec3 at, float &distance)
{
    const auto &r = g_race;
    float result = r.covered;
    distance = 1e9f;
    for (size_t i = 1; i < r.way.size(); ++i) {
        if (r.arc[i] < r.covered - 5 || r.arc[i - 1] > r.covered + 60) {
            continue;
        }
        const auto step = r.way[i] - r.way[i - 1];
        const float size = dot(step, step);
        const float part = size > 0 ? std::clamp(dot(at - r.way[i - 1], step) / size, 0.0f, 1.0f) : 0;
        if (const float d = length(at - r.way[i - 1] - step * part); d < distance) {
            distance = d;
            result = r.arc[i - 1] + (r.arc[i] - r.arc[i - 1]) * part;
        }
    }
    return std::max(result, r.covered);
}

bool create_johnny()
{
    auto &r = g_race;
    const auto &course = COURSE[r.course];
    r.johnny = create(JOHNNY_PACK, "JOHNNY_STORM", course.johnny);
    if (r.johnny == 0) {
        return false;
    }
    script_call{}.entity(r.johnny).vector({1, 0.2f, 0}).run(SET_RENDER_COLOR);
    script_call{}.entity(r.johnny).number(500).run(SET_DISTANCE_CLIP);
    script_call{}.entity(r.johnny).number(1).run(SET_IGNORE_LIMBO);
    script_call{}.entity(r.johnny).text("GRAVITY").number(0).run(SET_IFC_NUM);
    script_call{}.entity(r.johnny).text("team").text("SPIDERMAN").run(SET_AI_PARAM_HASH);
    script_call{}.entity(r.johnny).text("path_graph").text(course.path).run(SET_AI_PARAM_STR);
    script_call{}.entity(r.johnny).run(DISABLE_COLLISIONS);
    vec3 way = course.hero - course.johnny;
    way.y = 0;
    if (const float size = length(way); size > 0.1f) {
        script_call{}.entity(r.johnny).vector(way * (1 / size)).run(SET_XZ_FACING);
    }
    r.johnny_at = course.johnny;
    return true;
}

// The library function waits until the machine is there, or answers 0 when it was refused
void take_off()
{
    auto &r = g_race;
    script_call call;
    if (!call.entity(r.johnny).text("electro_fly").run(PUSH_MACHINE, r.unfinished)) {
        r.take_off = r.unfinished = true;
        return;
    }
    r.unfinished = false;
    r.flying = call.result > 0.5f;
    r.take_off = !r.flying;
    if (r.flying) {
        log_line("Johnny flies after %.1f s", precise(r.time));
    }
}

void start_flying()
{
    auto &r = g_race;
    script_call{}.entity(r.johnny).number(0).run(SET_PATH_START);
    script_call{}.entity(r.johnny).text(COURSE[r.course].path).run(SET_PATH_GRAPH);
    script_call{}.entity(r.johnny).text("GRAVITY").number(1).run(SET_IFC_NUM);
    take_off();
    // His script only changes to the long flames while the variable for races is 0
    raise("TOGGLE_JOHNNY_FLAME");
    set_shared(TRICK_RACE_RUNNING, 0);
    r.flame = 4;
}

void stop_flying()
{
    auto &r = g_race;
    r.take_off = r.unfinished = false;
    if (find(r.johnny) == 0) {
        r.flying = false;
        return;
    }
    script_call{}.entity(r.johnny).text("flight_layer").text("default_goto_speed").number(0).run(SET_PARAM_FLOAT);
    if (r.flying) {
        r.unfinished = !script_call{}.entity(r.johnny).run(POP_MACHINE);
        r.flying = false;
    }
    script_call{}.entity(r.johnny).text("GRAVITY").number(0).run(SET_IFC_NUM);
    script_call{}.entity(r.johnny).run(CANCEL_VELOCITY);
}

void move_johnny(float dt)
{
    auto &r = g_race;
    const float speed = COURSE[r.course].speed * g_cfg.speed;
    const auto entity = find(r.johnny);
    if (r.take_off && !r.carried && entity != 0) {
        take_off();
    } else if (r.carried && r.unfinished && entity != 0) {
        r.unfinished = !script_call{}.entity(r.johnny).run(POP_MACHINE, true);
    }
    if (dt <= 0) {
        return;
    }
    if (!r.carried) {
        if (entity == 0) {
            log_line("Johnny is gone, the race goes on without him");
            r.carried = true;
        } else {
            if (r.time < 1.5f) {
                script_call{}.entity(r.johnny).text("flight_layer").text("default_goto_speed").number(speed).run(SET_PARAM_FLOAT);
            }
            const auto at = position_of(entity);
            float distance = 0;
            r.covered = follow_way(at, distance);
            r.still = length(at - r.johnny_at) < speed * dt * 0.1f ? r.still + dt : 0;
            r.johnny_at = at;
            if (r.still > 2.5f || distance > 60) {
                log_line("Johnny does not fly by himself (%.1f s still, %.0f m off), he is carried from %.0f m", precise(r.still),
                         precise(distance), precise(r.covered));
                r.carried = true;
                stop_flying();
            }
        }
    }
    if (r.carried) {
        r.covered = std::min(r.covered + speed * dt, r.arc.back());
        vec3 direction;
        r.johnny_at = point_of_way(r.covered, direction);
        if (entity != 0) {
            script_call{}.entity(r.johnny).run(CANCEL_VELOCITY);
            script_call{}.entity(r.johnny).vector(r.johnny_at).run(SET_POSITION);
            direction.y = 0;
            if (const float size = length(direction); size > 0.1f) {
                script_call{}.entity(r.johnny).vector(direction * (1 / size)).run(SET_XZ_FACING);
            }
        }
    }
    while (r.rival_gates < GATES && r.covered >= r.gate_arc[r.rival_gates] - 1.5f) {
        ++r.rival_gates;
        log_line("Johnny: mark %d after %.1f s", r.rival_gates, precise(r.time));
    }
}

// ---------------------------------------------------------------------------------------------
// Spheres: the next mark in red, the one behind it paler

void place_spheres()
{
    auto &r = g_race;
    const auto *slot = slot_of(SPHERE_PACK);
    for (int i = 0; i < 2; ++i) {
        auto &sphere = r.spheres[i];
        if (slot == nullptr || r.gates + i >= GATES) {
            remove(sphere);
            continue;
        }
        const auto &gate = COURSE[r.course].gates[r.gates + i];
        if (find(sphere) == 0) {
            sphere = create(SPHERE_PACK, "fx_tmsphere", place_of(gate));
            if (sphere == 0) {
                continue;
            }
            script_call{}.entity(sphere).vector(i == 0 ? vec3{1, 0, 0} : vec3{0, 0.25f, 1}).run(SET_RENDER_COLOR);
            script_call{}.entity(sphere).number(i == 0 ? 0.6f : 0.3f).run(SET_RENDER_ALPHA);
            script_call{}.entity(sphere).number(500).run(SET_DISTANCE_CLIP);
        } else {
            script_call{}.entity(sphere).vector(place_of(gate)).run(SET_POSITION);
        }
        const float size = gate.radius - 0.8f;
        script_call{}.entity(sphere).vector({size, size, size}).run(SET_RENDER_SCALE);
    }
}

void remove_figures()
{
    auto &r = g_race;
    for (auto &sphere : r.spheres) {
        remove(sphere);
    }
    remove(r.johnny);
    r.flying = r.take_off = r.unfinished = r.carried = false;
    r.way.clear();
    r.arc.clear();
}

// ---------------------------------------------------------------------------------------------
// Course of a race

void end_presentation()
{
    lock_controls(false);
    show_meter(false);
    stop_music();
    if (g_race.flame > 0) {
        g_race.flame = 0;
        set_shared(TRICK_RACE_RUNNING, g_claimed ? 1.0f : 0.0f);
    }
}

void cancel(const char *reason)
{
    auto &r = g_race;
    if (r.now == phase::idle || r.now == phase::leaving) {
        return;
    }
    log_line("cancelled: %s", reason);
    if (r.now == phase::racing || r.now == phase::countdown) {
        g_message = 4;
    }
    end_presentation();
    stop_flying();
    remove_figures();
    go(phase::leaving);
}

void begin(int course)
{
    g_race = {};
    g_race.course = course;
    g_message = 0;
    g_packs = {{JOHNNY_PACK}, {COURSE_PACK}, {SPHERE_PACK, true}};
    claim(true);
    log_line("course %d (%s) is loaded", course + 1, COURSE[course].path);
    go(phase::loading);
}

void start_again()
{
    auto &r = g_race;
    const int course = r.course;
    end_presentation();
    stop_flying();
    remove_figures();
    g_race = {};
    g_race.course = course;
    g_race.again = true;
    go(phase::placing);
}

void finish(bool won)
{
    auto &r = g_race;
    if (r.now != phase::racing) {
        return;
    }
    r.won = won;
    auto &t = times();
    r.old_best = t.best[r.course];
    if (won) {
        r.record = r.old_best <= 0 || r.time < r.old_best;
        if (r.record && !g_cfg.test_win) {  // the time of a test would be worth nothing
            t.best[r.course] = r.time;
        }
        ++t.wins[r.course];  // before the reward, which may ask for storm_race::wins()
        save_times();
        r.tokens = rewards::storm_race_won(r.course, r.record);
        static constexpr const char *LINES[] = {"cit_rcjs42_spi_ahilovethe", "cit_rcjs43_spi_ohyeah!!", "cit_rcjs50_spi_iwon",
                                                "cit_rcjs39_spi_whompwhomp"};
        say(LINES[GetTickCount() / 16 % 4]);
    } else {
        static constexpr const char *LINES[] = {"cit_rcjs50_joh_winnnah", "cit_rcjs51_joh_yatzhee", "cit_rcjs55_joh_victoryism",
                                                "cit_rcjs56_joh_stingsdont"};
        say(LINES[GetTickCount() / 16 % 4]);
    }
    log_line("%s after %.2f s, marks %d to %d, best before %.2f, record %d, %d tokens, slot %d%s", won ? "won" : "lost",
             precise(r.time), r.gates, r.rival_gates, precise(r.old_best), r.record, r.tokens, g_slot,
             g_cfg.test_win ? " (TestWin, time not kept)" : (g_cfg.test_auto ? " (TestAuto)" : ""));
    end_presentation();
    stop_flying();
    for (auto &sphere : r.spheres) {
        remove(sphere);
    }
    go(phase::result);
}

void pass_gate()
{
    auto &r = g_race;
    ++r.gates;
    play_sound("fx_racewaypoint", false);
    log_line("mark %d after %.1f s, Johnny has %d", r.gates, precise(r.time), r.rival_gates);
    if (r.gates < GATES) {
        place_spheres();
    }
}

float distance_to_line(vec3 point, vec3 from, vec3 to)
{
    const auto step = to - from;
    const float size = dot(step, step);
    const float part = size > 0 ? std::clamp(dot(point - from, step) / size, 0.0f, 1.0f) : 0;
    return length(point - from - step * part);
}

vec3 mark_before(int gate)
{
    const auto &course = COURSE[g_race.course];
    return gate == 0 ? course.hero : place_of(course.gates[gate - 1]);
}

// Marks and the way to the next one, from 0 to 1
float hero_progress()
{
    const auto &r = g_race;
    if (r.gates >= GATES) {
        return 1;
    }
    const auto to = place_of(COURSE[r.course].gates[r.gates]);
    const float whole = std::max(length(to - mark_before(r.gates)), 1.0f);
    return (static_cast<float>(r.gates) + std::clamp(1 - length(to - g_hero) / whole, 0.0f, 0.99f)) / GATES;
}

float rival_progress()
{
    const auto &r = g_race;
    if (r.rival_gates >= GATES) {
        return 1;
    }
    const float from = r.rival_gates == 0 ? 0 : r.gate_arc[r.rival_gates - 1];
    const float whole = std::max(r.gate_arc[r.rival_gates] - from, 1.0f);
    return (static_cast<float>(r.rival_gates) + std::clamp((r.covered - from) / whole, 0.0f, 0.99f)) / GATES;
}

void race(float dt, vec3 before, bool key)
{
    auto &r = g_race;
    if (r.flame > 0 && --r.flame == 0) {
        set_shared(TRICK_RACE_RUNNING, 1);
    }
    r.time += dt;
    if (g_cfg.test_win && r.time > 1.0f) {
        r.gates = GATES;
        finish(true);
        return;
    }

    if (g_cfg.test_auto && r.gates < GATES && (r.auto_wait += dt) >= 3) {
        r.auto_wait = 0;
        send_hero(place_of(COURSE[r.course].gates[r.gates]));  // counts with the next picture
    }

    // Everything between the last picture and this one counts, a fast swing is not missed
    while (r.gates < GATES) {
        const auto &gate = COURSE[r.course].gates[r.gates];
        if (distance_to_line(place_of(gate), before, g_hero) > gate.radius + 0.5f) {
            break;
        }
        pass_gate();
        before = g_hero;
    }
    if (r.gates >= GATES) {
        finish(true);
        return;
    }
    move_johnny(dt);
    if (r.rival_gates >= GATES) {
        finish(false);
        return;
    }

    script_call{}.number(hero_progress()).run(METER_HERO);
    script_call{}.number(rival_progress()).run(METER_RIVAL);
    if (g_cfg.music && r.music != 0 && sound_slot(r.music) == 0) {
        r.music = play_sound("cit_01rc01_mus", true);  // it was over
    }

    const float away = distance_to_line(g_hero, mark_before(r.gates), place_of(COURSE[r.course].gates[r.gates]));
    r.off_course = away > FAR_AWAY ? r.off_course + dt : 0;
    r.held = key ? r.held + dt : 0;
    if (r.off_course > FAR_SECONDS) {
        cancel("too far away");
    } else if (r.held > GIVE_UP_SECONDS) {
        cancel("given up");
    }
}

// ---------------------------------------------------------------------------------------------
// Starts in the city

bool is_story_done()
{
    const auto *total = variable(0x00965EEC, 0x1050);
    const auto *done = variable(0x00965EEC, 0x1054);
    return total != nullptr && done != nullptr && (*total > 4.5f || std::all_of(done, done + 5, [](float f) { return f > 0.5f; }));
}

// Three courses start on the same roof. Their marks stand in a circle around the start of the story, on flat ground.
void find_marks()
{
    if (g_marks_known) {
        return;
    }
    static constexpr float RADII[] = {7, 6, 8, 5, 9, 4};
    const bool near_enough = length(g_hero - ROOF) < 150 && is_usable(ROOF);
    int index = 0;
    for (int i = 0; i < COURSES; ++i) {
        g_marks[i] = COURSE[i].marker;
        if (length(COURSE[i].marker - ROOF) > 1) {
            continue;
        }
        const float middle = static_cast<float>(index++) * 2 * PI / 3;
        g_marks[i] = ROOF + vec3{std::sin(middle) * 4, 0, std::cos(middle) * 4};
        bool found = false;
        for (int k = 0; near_enough && !found && k < 30; ++k) {
            const float angle = middle + static_cast<float>(k % 5 - 2) * 0.22f;
            const float radius = RADII[k / 5];
            const auto at = ROOF + vec3{std::sin(angle) * radius, 0, std::cos(angle) * radius};
            hit_t hit;
            if (ray_down(at + vec3{0, 2, 0}, 5, hit) && std::abs(hit.point.y - ROOF.y) < 2.5f && is_flat(hit.point, 0.8f)) {
                g_marks[i] = hit.point + vec3{0, 1, 0};
                found = true;
            }
        }
        if (near_enough) {
            log_line("start %d at %.1f %.1f %.1f%s", i + 1, precise(g_marks[i].x), precise(g_marks[i].y), precise(g_marks[i].z),
                     found ? "" : " (assumed)");
        }
    }
    g_marks_known = near_enough;
}

// ---------------------------------------------------------------------------------------------
// Keys

bool is_foreground()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

struct button_t {
    bool down = true;  // must be let go first
    bool pressed(bool now)
    {
        const bool result = now && !down;
        down = now;
        return result;
    }
};
bool key_down(int key)
{
    return key != 0 && (GetAsyncKeyState(key) & 0x8000) != 0;
}

button_t g_start;
button_t g_test;

// ---------------------------------------------------------------------------------------------
// Each picture

// Seconds of the game since the last picture: nothing while it is paused, less in slow motion
float game_time(uint32_t missions, float real)
{
    static double s_last = -1;
    const double now = static_cast<double>(mem<uint32_t>(missions + 0x68)) + static_cast<double>(mem<float>(missions + 0x70));
    const double rate = std::max(static_cast<double>(mem<uint32_t>(missions + 0x74)), 1.0);
    const double passed = (now - s_last) / rate;
    const bool known = s_last >= 0;
    s_last = now;
    return known && passed >= 0 && passed < 0.3 ? static_cast<float>(passed) : real;  // otherwise the clock was set
}

using method_t = int(__fastcall *)(void *, void *);
method_t g_after_load = nullptr;
method_t g_after_save = nullptr;
bool g_loaded = false;
bool g_saved = false;

int __fastcall after_load(void *self, void *)
{
    g_loaded = true;
    return g_after_load(self, nullptr);
}

int __fastcall after_save(void *self, void *)
{
    g_saved = true;
    return g_after_save(self, nullptr);
}

// The same way as in suits.cpp and stats.cpp
void follow_slot()
{
    const auto game = mem<uint32_t>(0x009682E0);
    const auto manager = game != 0 ? mem<uint32_t>(game + 0xC0) : 0;
    if (manager == 0 || (!g_loaded && !g_saved)) {
        return;
    }
    const int number = mem<int>(manager + 0x4B8);
    const bool loaded = g_loaded;
    const bool saved = g_saved && !arena::is_session();
    g_loaded = g_saved = false;
    if (number < 0 || number >= 100) {
        return;
    }
    if (!loaded && saved && number != g_slot) {
        playthrough_records::put(g_times, number, times_t{times()}, mod_events::playthrough_saved(number), mod_events::first_playthrough_of(number));  // saved into another slot
    }
    if (loaded || saved) {
        g_slot = number;
        g_times.erase(UNSAVED);
        if (loaded) {
            playthrough_records::take(g_times, number, mod_events::playthrough_of(number), mod_events::first_playthrough_of(number));
        }
        log_line("savegame slot %d", number);
    }
    if (saved && !loaded) {
        save_times();
    }
}

void look_at_hero(float dt)
{
    const auto h = hero();
    if (h == 0) {
        g_hero_known = false;
        return;
    }
    const auto now = position_of(h);
    g_warp -= dt;
    if (g_hero_known && length(now - g_hero) > 60 && g_warp <= 0 && g_race.now >= phase::countdown && g_race.now <= phase::racing) {
        cancel("player travelled");
    }
    g_hero = now;
    g_hero_known = true;
}

// The player and Johnny at the start. true = everything is ready
bool place_all()
{
    auto &r = g_race;
    const auto &course = COURSE[r.course];
    if (r.again && r.in_phase < 0.3f) {
        return false;  // the old Johnny needs a picture to go
    }
    if (length(g_hero - course.hero) > 60 && !r.placed) {
        send_hero(course.hero);
        r.placed = true;
        return false;
    }
    // Far away the district has to be loaded first
    hit_t hit;
    if (!is_usable(course.hero) || !ray_down(course.hero + vec3{0, 1.5f, 0}, 6, hit)) {
        return false;
    }
    if (r.way.empty() && !read_way()) {
        cancel("course");
        return false;
    }
    if (!create_johnny()) {
        cancel("Johnny");
        return false;
    }
    send_hero(course.hero);
    return true;
}

void advance(uint32_t missions)
{
    static DWORD s_last = GetTickCount();
    const DWORD ticks = GetTickCount();
    const float real = std::min(static_cast<float>(ticks - s_last) * 0.001f, 0.1f);
    s_last = ticks;
    const float dt = game_time(missions, real);
    auto &r = g_race;
    g_message -= real;
    r.in_phase += r.now == phase::countdown ? dt : real;

    if (hero() != 0) {
        follow_slot();
    }
    const auto before = g_hero;
    const bool known = g_hero_known;
    const bool there = variable(0x00965EEC, 0) != nullptr && variable(0x00965EF0, 0) != nullptr && !arena::is_session();
    if (!there) {
        cancel("no city");
        g_hero_known = false;
        g_marks_known = false;
    } else {
        look_at_hero(real);
    }

    const bool front = is_foreground() && !modern_dialog_visible() && !photo_is_active();
    const bool held = front && !focus::in_fight() && (key_down(g_cfg.key) || (!g_cfg.pad.empty() && gamepad_button_down(g_cfg.pad.c_str())));
    const bool key = g_start.pressed(held);
    const bool free = there && g_hero_known && is_free_roam(missions) && suits::playing() == suits::SPIDER;
    static float s_free = 0;  // TestStart, once per run of the game
    const float before_now = s_free;
    s_free += free ? real : 0;
    const bool timed = g_cfg.test_start > 0 && before_now < g_cfg.test_start && s_free >= g_cfg.test_start;
    const bool test = g_test.pressed(front && key_down(g_cfg.test_key)) || timed;

    if (r.now != phase::idle && r.now != phase::leaving) {
        if (!free) {
            cancel("city is not free");
        } else if (g_evict) {
            cancel("a mission starts");
        } else if (hud_hero_health() >= 0 && hud_hero_health() < 0.001f) {
            cancel("player is beaten");
        } else if (photo_is_active() && r.now != phase::result) {
            cancel("photo mode");
        } else if (test && r.in_phase > 0.3f) {
            cancel("key");
        } else {
            crimes_set_hold(true);  // side_jobs.cpp lets go of it when a job is put away
        }
    }

    g_open = false;
    g_near = -1;
    switch (r.now) {
    case phase::idle: {
        // A running crime is a script, so the city is not free then. A mere search for one stops as soon as it is held.
        if (!free || side_jobs_running() || travel_covered() || photo_is_active()) {
            break;
        }
        find_marks();
        if (test) {
            begin(g_next_test);
            g_next_test = (g_next_test + 1) % COURSES;
            break;
        }
        g_open = !g_cfg.need_story || is_story_done();
        float nearest = START_DISTANCE;
        for (int i = 0; g_open && i < COURSES; ++i) {
            if (const float d = length(g_marks[i] - g_hero); d < nearest) {
                nearest = d;
                g_near = i;
            }
        }
        if (g_near >= 0 && key && ticks - g_drawn < 500) {
            begin(g_near);
        }
        break;
    }
    case phase::loading:
        // A passer-by who only waves is put away by side_jobs.cpp itself, his packs go first
        if (r.in_phase > 20) {
            cancel("packs take too long");
        } else if (side_jobs_idle() && crimes_idle()) {
            switch (load_packs()) {
            case progress::done: go(phase::placing); break;
            case progress::failed: cancel("packs"); break;
            case progress::working: break;
            }
        }
        break;
    case phase::placing:
        if (r.in_phase > 25) {
            cancel("no place at the start");
        } else if (place_all()) {
            lock_controls(true);
            face_first_mark(true);
            place_spheres();
            say(std::array{"cit_rcjs05_joh_readysetgo", "cit_rcjs19_joh_readysetgo", "cit_rcjs31_joh_readysetgo"}[ticks / 16 % 3]);
            go(phase::countdown);
        }
        break;
    case phase::countdown:
        if (find(r.johnny) == 0) {
            cancel("Johnny is gone");
            break;
        }
        if (dt > 0) {
            face_first_mark(r.in_phase < 0.6f);  // landing and the end of the last move can turn him again
        }
        if (r.in_phase >= 3) {
            lock_controls(false);
            show_meter(true);
            start_music();
            start_flying();
            go(phase::racing);
        }
        break;
    case phase::racing:
        race(dt, known && length(g_hero - before) < 60 ? before : g_hero, held);
        break;
    case phase::result:
        if (r.unfinished && find(r.johnny) != 0) {
            r.unfinished = !script_call{}.entity(r.johnny).run(POP_MACHINE, true);
        }
        if (key && r.in_phase > 0.8f) {
            start_again();
        } else if (r.in_phase > RESULT_SECONDS) {
            stop_flying();
            remove_figures();
            go(phase::leaving);
        }
        break;
    case phase::leaving:
        // The game needs a picture to let go of the figures
        if (r.in_phase > 0.3f && unload_packs()) {
            log_line("everything put away");
            claim(false);
            g_race = {};
            g_evict = false;
        }
        break;
    }
}

// At once, within this call: the world goes away or a script is about to be loaded on top
void put_away_now()
{
    if (g_race.now == phase::idle && !any_pack()) {
        return;
    }
    log_line("put away at once");
    end_presentation();
    stop_flying();
    remove_figures();
    auto *partition = resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION);
    for (int i = 0; i < 12 && any_pack() && partition != nullptr; ++i) {
        partition->get_streamer()->flush(game::render_empty_list);
        unload_packs();
    }
    if (partition != nullptr) {
        partition->get_streamer()->flush(game::render_empty_list);
    }
    if (any_pack()) {
        log_line("a pack is left on the stack");
    }
    g_packs.clear();
    claim(false);
    g_race = {};
    g_evict = false;
}

// ---------------------------------------------------------------------------------------------
// Hooks

using tick_t = void(__fastcall *)(void *, void *);
using get_script_t = bool(__fastcall *)(void *, void *, void *);
tick_t g_tick = nullptr;              // the game, crimes.cpp or side_jobs.cpp
get_script_t g_get_script = nullptr;

void __fastcall tick(void *missions, void *)
{
    const auto address = reinterpret_cast<uint32_t>(missions);
    if (mem<uint32_t>(address + 0x3C) != 0 && any_pack()) {
        put_away_now();
    }
    advance(address);
    g_tick(missions, nullptr);
}

// The same way as in side_jobs.cpp
bool __fastcall get_script(void *missions, void *, void *result)
{
    if (g_race.now == phase::idle && !any_pack()) {
        return g_get_script(missions, nullptr, result);
    }
    if (g_evict || !any_pack()) {
        // While a side job is still being put away its own packs lie there. A mission can wait for these few pictures.
        return false;
    }
    auto *next = variable(0x00965EF0, NEXT_EVENT_TIME);
    const auto *clock = variable(0x00965EEC, 4);
    if (next == nullptr || clock == nullptr) {
        return false;
    }
    const auto address = reinterpret_cast<uint32_t>(missions);
    const auto forced = mem<uint8_t>(address + 0x80);
    const float old = *next;
    *next = *clock + 100000.0f;
    const bool found = reinterpret_cast<get_script_t>(0x005E13D0)(missions, nullptr, result);
    *next = std::max(old, *clock + 20);
    if (found) {
        // It is found again as soon as our packs are gone.
        mem<uint8_t>(address + 0x80) = forced;
        const auto *name = mem<const char *>(reinterpret_cast<uint32_t>(result) + 8);
        if (name != nullptr && _strnicmp(name, "ca0", 3) == 0) {
            return false;  // only scenery, it can wait until the race is over
        }
        log_line("%s wants to start", name != nullptr ? name : "a script");
        g_evict = true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------
// Drawing

constexpr uint32_t FLAME = 0xFFFF7A1A;

std::string key_name(int key)
{
    if (key >= VK_F1 && key <= VK_F24) {
        return "F" + std::to_string(key - VK_F1 + 1);
    }
    return std::string(1, static_cast<char>(key));
}

// Key or button for talking; a pad symbol is drawn as a small word: the font of the game has none for the D-pad
std::string talk_key()
{
    gamepad_usage usage{};
    if (g_cfg.pad.empty() || !gamepad_last_used(usage) || usage.idle_seconds > 20) {
        return key_name(g_cfg.key);
    }
    return pad_button_name(g_cfg.pad.c_str(), menu_shared::current_style(true));
}

// Position on the screen; at the edge when the point is outside. inside = visible
vec2 to_screen(const ui::canvas &p, vec3 point, bool &inside, float &angle)
{
    camera_t c;
    vec2 at;
    if (!get_camera(c)) {
        inside = false;
        return {-1000, -1000};
    }
    const bool front = project(c, point, at);
    inside = front && std::abs(at.x) < 0.94f && std::abs(at.y) < 0.9f;
    angle = 0;
    if (!inside) {
        if (!front) {
            const auto way = point - c.position;
            at = {dot(way, c.right), std::min(dot(way, c.up), 0.0f)};
        }
        const float size = std::max(std::hypot(at.x, at.y), 0.001f);
        const float scale = std::min(0.88f / std::max(std::abs(at.x) / size, 0.001f), 0.72f / std::max(std::abs(at.y) / size, 0.001f));
        at = {at.x / size * scale, at.y / size * scale};
        angle = std::atan2(at.x, at.y);
    }
    return {(at.x * 0.5f + 0.5f) * p.width, (0.5f - at.y * 0.5f) * p.height};
}

ui::text_style over_picture(float size)
{
    return {size * 0.12f, ui::INK, ui::TILT, size * 0.04f};
}

// Comic burst with "!" above the head of the passer-by
void draw_burst(ui::canvas &p, vec2 at, float size, uint32_t color, const char *text)
{
    constexpr int POINTS = 8;
    for (int layer = 0; layer < 3; ++layer) {
        const float r = size * (layer == 0 ? 1.28f : (layer == 1 ? 1.12f : 0.94f));
        const uint32_t c = layer == 0 ? ui::INK : (layer == 1 ? ui::PAPER : color);
        for (int i = 0; i < POINTS; ++i) {
            const float a = (static_cast<float>(i) + 0.5f) * 2 * PI / POINTS;
            p.symbol(ui::SYM_TRIANGLE, {at.x + std::sin(a) * r * 0.75f, at.y - std::cos(a) * r * 0.75f}, r * 0.42f, c, a);
        }
        p.disc(at, r * 0.8f, c);
    }
    p.text(ui::FONT_TEXT, text, at.x, at.y + size * 0.5f, size * 1.4f, ui::INK, 0.5f);
}

void draw_target(ui::canvas &p, vec3 point, uint32_t color, const char *label)
{
    const float u = p.u;
    bool inside = false;
    float angle = 0;
    const auto at = to_screen(p, point, inside, angle);
    const float d = length(point - g_hero);
    char text[24];
    std::snprintf(text, sizeof(text), "%d m", static_cast<int>(d));
    if (inside) {
        const float bob = std::sin(static_cast<float>(GetTickCount() % 100000) * 0.005f) * 4 * u;
        p.symbol(ui::SYM_GEM, {at.x, at.y - 22 * u + bob}, 19 * u, ui::INK);
        p.symbol(ui::SYM_GEM, {at.x, at.y - 22 * u + bob}, 14 * u, color);
        if (label != nullptr) {
            p.text(ui::FONT_TEXT, label, at.x, at.y - 52 * u + bob, 24 * u, ui::PAPER, 0.5f, over_picture(24 * u));
        }
    } else {
        p.symbol(ui::SYM_ARROW, at, 24 * u, ui::INK, angle);
        p.symbol(ui::SYM_ARROW, at, 18 * u, color, angle);
    }
    if (d > 6) {
        p.text(ui::FONT_NARROW, text, at.x, at.y + (inside ? 20 : 44) * u, 24 * u, ui::PAPER, 0.5f, over_picture(24 * u));
    }
}

std::string time_text(float seconds)
{
    const int hundredths = static_cast<int>(std::lround(std::max(seconds, 0.0f) * 100));
    char text[24];
    std::snprintf(text, sizeof(text), "%d:%02d.%02d", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
    return text;
}

// Line with a key at the bottom in the middle
void draw_prompt(ui::canvas &p, const char *text, float line, uint32_t color = ui::PAPER)
{
    const float u = p.u;
    const auto key = talk_key();
    const float kw = rich_text::key_width(p, key, 32 * u);
    const float w = kw + p.text_width(ui::FONT_TEXT, text, 32 * u) + 46 * u;
    const float x = (p.width - w) * 0.5f;
    p.box(x, line - 40 * u, w, 56 * u, ui::TILT, ui::with_alpha(ui::NIGHT, 0.88f));
    p.frame(x, line - 40 * u, w, 56 * u, ui::TILT, 5 * u, ui::INK);
    rich_text::draw_key(p, key, x + 18 * u, line, 32 * u);
    p.text(ui::FONT_TEXT, text, x + 28 * u + kw, line, 32 * u, color);
}

void draw_starts(ui::canvas &p)
{
    const float u = p.u;
    bool roof = false;
    for (int i = 0; i < COURSES; ++i) {
        const float d = length(g_marks[i] - g_hero);
        if (d > 250) {
            continue;
        }
        if (length(COURSE[i].marker - ROOF) < 1 && d > 35) {
            if (roof) {
                continue;  // from far away one sign for all three
            }
            roof = true;
        }
        bool inside = false;
        float angle = 0;
        const auto at = to_screen(p, g_marks[i] + vec3{0, 1.2f, 0}, inside, angle);
        if (!inside) {
            continue;
        }
        const float size = std::clamp(420.0f / (d + 8), 13.0f, 30.0f) * u;
        const float bob = std::abs(std::sin(static_cast<float>(GetTickCount() % 100000) * 0.004f)) * size * 0.3f;
        const vec2 middle{at.x, at.y - size * 1.4f - bob};
        draw_burst(p, middle, size, FLAME, "");
        p.symbol(ui::SYM_FLAG, middle, size * 0.75f);
        if (d < 35 && i != g_near) {
            p.text(ui::FONT_TEXT, COURSE[i].name.get(), at.x, at.y - size * 3.0f - bob, 24 * u, ui::PAPER, 0.5f, over_picture(24 * u));
        }
    }
    if (g_near < 0) {
        return;
    }
    char text[160];
    std::snprintf(text, sizeof(text), "%s: %s", tr<"RACE JOHNNY STORM", "DÉFIER JOHNNY STORM", "GEGEN JOHNNY STORM", "RETAR A JOHNNY STORM", "SFIDA JOHNNY STORM">(),
                  COURSE[g_near].name.get());
    draw_prompt(p, text, p.height - 190 * u);
    const float best = times().best[g_near];
    std::string more = tr<"BEST TIME", "MEILLEUR TEMPS", "BESTZEIT", "MEJOR TIEMPO", "TEMPO MIGLIORE">();
    more += "  " + (best > 0 ? time_text(best) : std::string{"-:--"});
    p.text(ui::FONT_TEXT, more.c_str(), p.width * 0.5f, p.height - 146 * u, 25 * u, ui::YELLOW, 0.5f, over_picture(25 * u));
}

void draw_race(ui::canvas &p, float &y)
{
    const auto &r = g_race;
    const float u = p.u;
    const float middle = p.width * 0.5f;
    char text[96];
    std::snprintf(text, sizeof(text), "%s  %d/%d", tr<"MARK", "REPÈRE", "MARKE", "MARCA", "TAPPA">(), r.gates, GATES);
    const auto time = time_text(r.time);
    const float clock = 128 * u;
    const float w = p.text_width(ui::FONT_TEXT, text, 27 * u, 1 * u) + clock + 56 * u;
    const float x = middle - w * 0.5f;
    const ui::text_style lean{0, ui::INK, ui::TILT, 1 * u};
    p.box(x, y, w, 44 * u, ui::TILT, ui::with_alpha(ui::NIGHT, 0.85f));
    p.box(x, y, clock, 44 * u, ui::TILT, r.rival_gates > r.gates ? FLAME : ui::YELLOW);
    p.frame(x, y, w, 44 * u, ui::TILT, 5 * u, ui::INK);
    p.text(ui::FONT_TEXT, time.c_str(), x + clock * 0.5f, y + 32 * u, 28 * u, ui::INK, 0.5f, lean);
    p.text(ui::FONT_TEXT, text, x + clock + 26 * u, y + 32 * u, 27 * u, ui::PAPER, 0, lean);
    y += 58 * u;

    if (r.off_course > 0.5f) {
        std::snprintf(text, sizeof(text), tr<"BACK TO THE COURSE!  %d", "REVIENS SUR LE PARCOURS !  %d", "ZURÜCK ZUR STRECKE!  %d", "¡VUELVE AL RECORRIDO!  %d", "TORNA SUL PERCORSO!  %d">(),
                      std::max(static_cast<int>(std::ceil(FAR_SECONDS - r.off_course)), 0));
        p.text(ui::FONT_TEXT, text, middle, y + 20 * u, 32 * u, ui::RED, 0.5f, over_picture(32 * u));
        y += 40 * u;
    }
    if (r.held > 0.15f) {
        const float width = 260 * u;
        p.text(ui::FONT_TEXT, tr<"GIVE UP", "ABANDONNER", "AUFGEBEN", "ABANDONAR", "ABBANDONA">(), middle, y + 16 * u, 26 * u, ui::PAPER, 0.5f, over_picture(26 * u));
        p.box(middle - width * 0.5f, y + 26 * u, width, 12 * u, ui::TILT, ui::NIGHT);
        p.bar(middle - width * 0.5f, y + 26 * u, width, 12 * u, ui::TILT, std::min(r.held / GIVE_UP_SECONDS, 1.0f), ui::RED);
        p.frame(middle - width * 0.5f, y + 26 * u, width, 12 * u, ui::TILT, 4 * u, ui::INK);
    } else if (r.time > 1.5f && r.time < 7) {
        draw_prompt(p, tr<"HOLD: GIVE UP", "MAINTENIR : ABANDONNER", "HALTEN: AUFGEBEN", "MANTENER: ABANDONAR", "TIENI PREMUTO: ABBANDONA">(), p.height - 190 * u);
    }

    if (r.gates < GATES) {
        const auto &gate = COURSE[r.course].gates[r.gates];
        const auto mark = place_of(gate);
        camera_t c;
        vec2 at;
        if (find(r.spheres[0]) == 0 && get_camera(c) && project(c, mark, at) && std::abs(at.x) < 1.2f && std::abs(at.y) < 1.2f) {
            // Without the sphere of the game: a ring of the size of the mark
            const float z = std::max(dot(mark - c.position, c.forward), 1.0f);
            const float radius = std::clamp(gate.radius / (z * c.tan_y) * 0.5f * p.height, 16 * u, 0.45f * p.height);
            const vec2 m{(at.x * 0.5f + 0.5f) * p.width, (0.5f - at.y * 0.5f) * p.height};
            p.disc(m, radius + 4 * u, ui::with_alpha(ui::INK, 0.8f), radius - 11 * u);
            p.disc(m, radius, ui::with_alpha(ui::RED, 0.95f), radius - 7 * u);
        }
        draw_target(p, mark, ui::RED, nullptr);
    }
}

void draw_result(ui::canvas &p, float &y)
{
    const auto &r = g_race;
    const float u = p.u;
    const float alpha = p.alpha;
    const float in = std::clamp(r.in_phase * 5, 0.0f, 1.0f);
    p.alpha = alpha * std::min(in, std::clamp((RESULT_SECONDS - r.in_phase) * 3, 0.0f, 1.0f));
    const char *title = r.won ? tr<"YOU BEAT JOHNNY STORM!", "JOHNNY STORM EST BATTU !", "JOHNNY STORM GESCHLAGEN!", "¡HAS VENCIDO A JOHNNY STORM!", "HAI BATTUTO JOHNNY STORM!">()
                              : tr<"JOHNNY STORM WAS FASTER", "JOHNNY STORM A ÉTÉ PLUS RAPIDE", "JOHNNY STORM WAR SCHNELLER", "JOHNNY STORM FUE MÁS RÁPIDO", "JOHNNY STORM È STATO PIÙ VELOCE">();
    std::string times_line = tr<"TIME", "TEMPS", "ZEIT", "TIEMPO", "TEMPO">();
    if (r.won) {
        times_line += "  " + time_text(r.time);
    } else {
        times_line = std::string{tr<"MARK", "REPÈRE", "MARKE", "MARCA", "TAPPA">()} + "  " + std::to_string(r.gates) + "/" + std::to_string(GATES);
    }
    if (r.old_best > 0) {
        times_line += "     ";
        times_line += r.won && r.record ? tr<"BEFORE", "AVANT", "VORHER", "ANTES", "PRIMA">() : tr<"BEST TIME", "MEILLEUR TEMPS", "BESTZEIT", "MEJOR TIEMPO", "TEMPO MIGLIORE">();
        times_line += "  " + time_text(r.old_best);
    }
    std::string extra;
    if (r.won && r.record) {
        extra = tr<"NEW BEST TIME!", "NOUVEAU RECORD !", "NEUE BESTZEIT!", "¡NUEVO RÉCORD!", "NUOVO RECORD!">();
    }
    if (r.tokens > 0) {
        char text[48];
        std::snprintf(text, sizeof(text), tr<"+%d TOKENS", "+%d JETONS", "+%d MARKEN", "+%d FICHAS", "+%d GETTONI">(), r.tokens);
        extra += (extra.empty() ? "" : "     ") + std::string{text};
    }

    const ui::text_style lean{0, ui::INK, ui::TILT, 1.5f * u};
    const char *tag = COURSE[r.course].name.get();
    const float tag_width = p.text_width(ui::FONT_TEXT, tag, 22 * u, 1.5f * u) + 28 * u;
    const float w = std::max({p.text_width(ui::FONT_TEXT, title, 42 * u, 1.5f * u), p.text_width(ui::FONT_TEXT, times_line.c_str(), 28 * u),
                              p.text_width(ui::FONT_TEXT, extra.c_str(), 28 * u), tag_width}) + 90 * u;
    const float h = (extra.empty() ? 112 : 148) * u;
    const float x = (p.width - w) * 0.5f + (1 - in) * (1 - in) * 80 * u;
    y += 22 * u;
    p.panel(x, y, w, h, ui::TILT, ui::with_alpha(ui::NIGHT, 0.88f));
    p.keyline(x, y, w, h, ui::TILT);
    p.text(ui::FONT_TEXT, title, x + w * 0.5f, y + 56 * u, 42 * u, r.won ? ui::YELLOW : ui::MUTED, 0.5f, lean);
    p.text(ui::FONT_TEXT, times_line.c_str(), x + w * 0.5f, y + 92 * u, 28 * u, ui::PAPER, 0.5f);
    if (!extra.empty()) {
        p.text(ui::FONT_TEXT, extra.c_str(), x + w * 0.5f, y + 128 * u, 28 * u, FLAME, 0.5f);
    }
    p.box(x + 24 * u, y - 22 * u, tag_width, 29 * u, ui::TILT, r.won ? 0xFF1E9E5A : ui::RED);
    p.frame(x + 24 * u, y - 22 * u, tag_width, 29 * u, ui::TILT, 5 * u, ui::INK);
    p.text(ui::FONT_TEXT, tag, x + 38 * u, y, 22 * u, ui::PAPER, 0, lean);
    if (r.in_phase > 0.8f) {
        draw_prompt(p, tr<"RACE AGAIN", "RECOMMENCER", "NOCH EINMAL", "OTRA VEZ", "ANCORA UNA VOLTA">(), p.height - 190 * u);
    }
    p.alpha = alpha;
    y += h + 10 * u;
}

void draw(ui::canvas &p, float y)
{
    g_drawn = GetTickCount();
    if (modern_dialog_visible() || photo_is_active()) {
        return;
    }
    const auto &r = g_race;
    const float u = p.u;
    const vec2 middle{p.width * 0.5f, p.height * 0.36f};
    if (g_message > 0) {
        p.text(ui::FONT_TEXT, tr<"RACE CANCELLED", "COURSE ANNULÉE", "RENNEN ABGEBROCHEN", "CARRERA CANCELADA", "GARA ANNULLATA">(), middle.x, y + 30 * u, 34 * u,
               ui::PAPER, 0.5f, over_picture(34 * u));
        y += 50 * u;
    }
    switch (r.now) {
    case phase::idle:
        if (g_open) {
            draw_starts(p);
        }
        break;
    case phase::loading:
    case phase::placing:
        p.text(ui::FONT_TEXT, tr<"JOHNNY STORM IS ON HIS WAY...", "JOHNNY STORM ARRIVE...", "JOHNNY STORM KOMMT...", "JOHNNY STORM ESTÁ EN CAMINO...", "JOHNNY STORM STA ARRIVANDO...">(),
               middle.x, p.height - 190 * u, 32 * u, ui::PAPER, 0.5f, over_picture(32 * u));
        break;
    case phase::countdown: {
        p.title(COURSE[r.course].name.get(), middle.x, p.height * 0.24f, 60 * u, 4 * u, 0.5f);
        const float part = r.in_phase - std::floor(r.in_phase);
        char text[4];
        std::snprintf(text, sizeof(text), "%d", std::clamp(3 - static_cast<int>(r.in_phase), 1, 3));
        const float size = (190 - 60 * std::min(part * 4, 1.0f)) * u;
        p.title(text, middle.x, middle.y + size * 0.5f, size, 6 * u, 0.5f);
        break;
    }
    case phase::racing:
        if (r.time < 1) {
            p.title(tr<"GO!", "PARTEZ !", "LOS!", "¡YA!", "VIA!">(), middle.x, middle.y + 70 * u, 140 * u, 6 * u, 0.5f);
        }
        draw_race(p, y);
        break;
    case phase::result:
        draw_result(p, y);
        break;
    case phase::leaving:
        break;
    }
}

// ---------------------------------------------------------------------------------------------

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
    return 0;
}

// Target of the call that stands there now, 0 = no call
uint32_t call_target(uint32_t address)
{
    int32_t distance = 0;
    std::memcpy(&distance, reinterpret_cast<const void *>(address + 1), 4);
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + static_cast<uint32_t>(distance) : 0;
}

bool code_is_known()
{
    static constexpr uint8_t PLAIN[] = {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x88, 0x84, 0x01};    // most functions of the script library
    static constexpr uint8_t METER[] = {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x90, 0x84, 0x01};
    static constexpr uint8_t FRAMED[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF};
    static constexpr uint8_t WIDGET[] = {0xA1, 0x18, 0x7B, 0x93, 0x00, 0x8B, 0x48, 0x1C};
    static constexpr uint8_t TWO[] = {0x8B, 0x44, 0x24, 0x04, 0x56, 0x8B, 0xB0, 0x84};
    static constexpr struct {
        uint32_t address;
        const uint8_t *bytes;
    } GROUPS[] = {
        {SET_PARAM_FLOAT, PLAIN}, {SET_IGNORE_LIMBO, PLAIN}, {SET_DISTANCE_CLIP, METER}, {SET_RENDER_COLOR, PLAIN},
        {SET_RENDER_SCALE, PLAIN}, {SET_RENDER_ALPHA, PLAIN}, {DISABLE_COLLISIONS, PLAIN}, {CANCEL_VELOCITY, PLAIN},
        {METER_HERO, METER}, {METER_RIVAL, METER}, {METER_TYPES, TWO}, {ENABLE_CONTROLS, TWO}, {METER_ON, WIDGET}, {METER_OFF, WIDGET},
        {SET_PATH_GRAPH, FRAMED}, {SET_IFC_NUM, FRAMED}, {0x0064D280, FRAMED},
    };
    static constexpr struct {
        uint32_t address;
        uint8_t bytes[8];
    } CODE[] = {
        {0x005E0D40, {0x6A, 0xFF, 0x68, 0x83, 0x45, 0x83, 0x00, 0x64}}, {0x005D6F70, {0x56, 0x8B, 0x74, 0x24, 0x08, 0x8B, 0x06, 0x57}},
        {SET_POSITION, {0x83, 0xEC, 0x0C, 0x53, 0x8B, 0x5C, 0x24, 0x14}}, {SET_XZ_FACING, {0x83, 0xEC, 0x58, 0x53, 0x56, 0x57, 0x8B, 0x7C}},
        {SET_ABS_XZ_FACING, {0x83, 0xEC, 0x58, 0x53, 0x56, 0x57, 0x8B, 0x7C}},
        {PUSH_MACHINE, {0x83, 0xEC, 0x10, 0x53, 0x56, 0x57, 0xC7, 0x44}}, {POP_MACHINE, {0x51, 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x10, 0x8B}},
        {SET_PATH_START, {0x6A, 0xFF, 0x68, 0x0E, 0xDB, 0x83, 0x00, 0x64}}, {SAY_FILE, {0x6A, 0xFF, 0x68, 0x08, 0xD8, 0x83, 0x00, 0x64}},
        {SET_AI_PARAM_HASH, {0x8B, 0x44, 0x24, 0x04, 0x83, 0xEC, 0x08, 0x56}}, {SET_AI_PARAM_STR, {0x51, 0x8B, 0x44, 0x24, 0x08, 0x56, 0x8B, 0xB0}},
        {CLEAR_CONTROLS, {0xA1, 0x70, 0xC7, 0x95, 0x00, 0x8B, 0x80, 0x30}},
        {0x0065F320, {0x51, 0x8B, 0x15, 0x38, 0xBB, 0x96, 0x00, 0x56}}, {0x0064DA00, {0x57, 0x8B, 0xF9, 0x8A, 0x47, 0x39, 0x84, 0xC0}},
        {0x0064DC20, {0x56, 0x57, 0x8B, 0xF1, 0xE8, 0xD7, 0x12, 0xEC}}, {0x0064D6C0, {0x8B, 0x01, 0x0F, 0xB7, 0x49, 0x02, 0x25, 0xFF}},
        {0x005D22F0, {0x56, 0x57, 0x6A, 0x03, 0x8B, 0xF9, 0xE8, 0xA5}}, {0x005BB640, {0x83, 0x39, 0x00, 0x53, 0x0F, 0x94, 0xC3, 0xE8}},
        {0x00601660, {0x8B, 0x09, 0x85, 0xC9, 0x74, 0x20, 0x8B, 0xC1}}, {0x005C4DD0, {0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0x8B, 0x84}},
    };
    bool good = true;
    const auto check = [&good](uint32_t address, const uint8_t *bytes) {
        // A jump at the start is one of our own versions.
        if (!modern_ini::bytes_match(address, bytes, 8) && mem<uint8_t>(address) != 0xE9) {
            log_line("0x%08X: unexpected code", static_cast<unsigned>(address));
            good = false;
        }
    };
    for (const auto &c : GROUPS) {
        check(c.address, c.bytes);
    }
    for (const auto &c : CODE) {
        check(c.address, c.bytes);
    }
    return good;
}

}  // namespace

void storm_race_patch()
{
    using namespace modern_ini;
    if (get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }
    g_cfg.log = get_int(SECTION, "Log", 0) != 0;
    g_cfg.need_story = get_int(SECTION, "NeedStory", 1) != 0;
    g_cfg.voices = get_int(SECTION, "Voices", 1) != 0;
    g_cfg.music = get_int(SECTION, "Music", 1) != 0;
    g_cfg.speed = std::clamp(get_float(SECTION, "Speed", 100), 30.0f, 200.0f) * 0.01f;
    if (get_int("SpiderMoves", "Enabled", 1) != 0 && get_int("SpiderMoves", "RaceTimes", 1) != 0) {
        g_cfg.speed *= 1.04f;  // the mean of what the new moves are worth in a race, see race_times.cpp
    }
    g_cfg.key = parse_key(get_string(SECTION, "Key", "T"));
    g_cfg.pad = get_string(SECTION, "Pad", "dpad_up");
    if (g_cfg.pad == "none" || g_cfg.pad == "0") {
        g_cfg.pad.clear();
    }
    g_cfg.test_key = parse_key(get_string(SECTION, "TestKey", ""));
    g_cfg.test_win = get_int(SECTION, "TestWin", 0) != 0;
    g_cfg.test_auto = get_int(SECTION, "TestAuto", 0) != 0;
    g_cfg.test_start = get_float(SECTION, "TestStart", 0);

    // crimes.cpp, side_jobs.cpp, suits.cpp and stats.cpp may have taken over these calls already
    constexpr uint32_t TICK = 0x005E1A65;
    constexpr uint32_t GET_SCRIPT = 0x005E1B04;
    constexpr uint32_t AFTER_LOAD = 0x0057F51C;
    constexpr uint32_t AFTER_SAVE = 0x0057D56F;
    if (call_target(TICK) == 0 || call_target(GET_SCRIPT) == 0 || call_target(AFTER_LOAD) == 0 || call_target(AFTER_SAVE) == 0 ||
        !code_is_known()) {
        log_line("unexpected code, nothing changed");
        return;
    }
    load_times();
    g_tick = reinterpret_cast<tick_t>(call_target(TICK));
    g_get_script = reinterpret_cast<get_script_t>(call_target(GET_SCRIPT));
    g_after_load = reinterpret_cast<method_t>(call_target(AFTER_LOAD));
    g_after_save = reinterpret_cast<method_t>(call_target(AFTER_SAVE));
    REDIRECT(TICK, tick);
    REDIRECT(GET_SCRIPT, get_script);
    REDIRECT(AFTER_LOAD, after_load);
    REDIRECT(AFTER_SAVE, after_save);
    hud_add_layer(draw);
    log_line("ready");
}

void storm_race_on_level_unload()
{
    if (g_tick == nullptr) {
        return;
    }
    put_away_now();
    g_times.erase(UNSAVED);
    g_slot = UNSAVED;
    g_loaded = g_saved = false;
    g_hero_known = g_marks_known = g_open = g_locked = false;
    g_near = -1;
    g_message = 0;
}

int storm_race_markers(float (&places)[4][2])
{
    static_assert(COURSES == 4);
    const auto &r = g_race;
    if (r.now == phase::racing && r.gates < GATES) {
        const auto &gate = COURSE[r.course].gates[r.gates];
        places[0][0] = gate.x;
        places[0][1] = gate.z;
        return 1;
    }
    if (r.now != phase::idle || !g_open) {
        return 0;
    }
    for (int i = 0; i < COURSES; ++i) {
        places[i][0] = g_marks[i].x;
        places[i][1] = g_marks[i].z;
    }
    return COURSES;
}

bool storm_race_rival(float &x, float &z)
{
    if (g_race.now != phase::racing) {
        return false;
    }
    x = g_race.johnny_at.x;
    z = g_race.johnny_at.z;
    return true;
}

bool storm_race_is_active()
{
    return g_race.now != phase::idle;
}

namespace storm_race {

int wins(int course)
{
    const int shown = suits::looked_at_slot();  // the arena in the main menu
    const auto it = g_times.find(shown >= 0 ? shown : g_slot);
    return it != g_times.end() && course >= 0 && course < COURSES ? it->second.wins[course] : 0;
}

int wins()
{
    int sum = 0;
    for (int i = 0; i < COURSES; ++i) {
        sum += wins(i);
    }
    return sum;
}

bool is_available()
{
    return g_tick != nullptr;
}

}  // namespace storm_race
