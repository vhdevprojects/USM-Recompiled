// Course of the original (script v09_great_escape, start_from_beginning): the pack v09_extra_pack is loaded, Sable is
// created and gets the behaviour silver_sable_v09, her health bar is turned on. watch_for_round_two waits until her
// health is at most 1, then the scene of the rescue and the chase through the city begin.
//
// Here her health cannot fall below LEAST_HEALTH while the script watches her, so that this file decides about the end.
// The pack also contains her soldiers, which the original only uses later: they come to help in two groups.
// They are created by the function of the scripts on behalf of the script of the mission. It keeps a list of
// everything it created and destroys it at its end, before the pack goes.
//
// Light: the mission itself sets the day, here it is evening and rains, darker with every group of soldiers.
// Music: the mission plays the same track as the one against Carnage. The only name of a piece of music that nothing in
// the game asks for is V10_01GP01_MUS_BeetleBatt. It gets the place of the track in the table of the sounds, so that the
// script of the mission starts, pauses and ends it.

#include "arena_sable.h"

#include "controller_ini.h"
#include "daytime.h"

#include "../resource_key.h"
#include "../resource_manager.h"
#include "../resource_pack_slot.h"
#include "../resource_partition.h"
#include "../string_hash.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>

namespace {

constexpr const char *SECTION = "Arena";

bool g_log = true;
int g_helpers = 4;
bool g_evening = true;
bool g_music = true;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_log) {
        return;
    }
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Arena] Sable: ", GetTickCount());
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
R vcall(uint32_t object, uint32_t offset, Args... args)
{
    return tcall<R>(mem<uint32_t>(mem<uint32_t>(object) + offset), object, args...);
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

float flat(vec3 a, vec3 b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

uint32_t hero()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 && mem<int>(world + 0x238) > 0 ? mem<uint32_t>(world + 0x230) : 0;
}

uint32_t handle_of(uint32_t entity)
{
    return mem<uint32_t>(entity + 0x1C);
}

uint32_t find(uint32_t handle)
{
    return handle != 0 ? tcall<uint32_t>(0x00601660, reinterpret_cast<uint32_t>(&handle)) : 0;
}

vec3 position_of(uint32_t entity)
{
    if ((mem<uint32_t>(entity + 8) & 0x10000000) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    const auto matrix = mem<uint32_t>(entity + 0x14);
    return matrix != 0 ? mem<vec3>(matrix + 0x30) : vec3{};
}

// Current, lowest and highest health, null = none
float *health_of(uint32_t entity)
{
    if (entity == 0 || (vcall<int>(entity, 0x114) & 0xFF) == 0) {
        return nullptr;
    }
    const auto damage = vcall<uint32_t>(entity, 0x118);
    return damage != 0 ? &mem<float>(damage + 0x1FC) : nullptr;
}

bool boss_bar_is_shown()
{
    const auto widgets = var<uint32_t>(0x00937B18);
    const auto bar = widgets != 0 ? mem<uint32_t>(widgets + 8) : 0;
    return bar != 0 && mem<bool>(bar + 0x54);
}

// ---------------------------------------------------------------------------------------------
// Script of the mission

constexpr uint32_t DATA_SIZE = 688;
constexpr uint32_t DATA_SABLE = 16;

// Object with the data of the script, 0 = it is not loaded
uint32_t script_object_of_mission()
{
    if (var<uint32_t>(0x00965EE4) == 0) {
        return 0;
    }
    const uint32_t hash = to_hash((std::string{"_"} + arena_sable::MISSION).c_str());
    const auto object = ccall<uint32_t>(0x0059ED20, &hash);
    return object != 0 && mem<uint32_t>(object + 0x10) == DATA_SIZE && mem<uint32_t>(object + 0x14) != 0 ? object : 0;
}

// Handle of Sable in the data of the script
uint32_t *watched_entity()
{
    const auto object = script_object_of_mission();
    return object != 0 ? &mem<uint32_t>(mem<uint32_t>(object + 0x14) + DATA_SABLE) : nullptr;
}

// A function of the script library, called without a script. owner: script object in whose name it runs
class script_call {
public:
    script_call &entity(uint32_t handle) { return put(handle); }
    script_call &text(const char *value) { return put(value); }
    script_call &number(float value) { return put(value); }
    script_call &vector(vec3 value) { return put(value.x).put(value.y).put(value.z); }

    // The value left on the stack
    uint32_t run(uint32_t function, uint32_t owner = 0)
    {
        alignas(16) uint8_t thread[0x800]{};
        alignas(16) uint8_t stack[0x200]{};
        // vm_thread::ex (0x10) -> vm_executable, whose first field is the script object
        const uint32_t executable[4]{owner};
        const auto executable_address = reinterpret_cast<uint32_t>(executable);
        std::memcpy(thread + 0x10, &executable_address, 4);
        std::memcpy(stack + 0x40, data_, used_);
        const auto begin = reinterpret_cast<uint32_t>(stack) + 0x40;
        const auto end = begin + used_;
        const auto thread_address = reinterpret_cast<uint32_t>(thread);
        std::memcpy(stack + 0x184, &end, 4);
        std::memcpy(stack + 0x188, &thread_address, 4);
        using func_t = bool(__fastcall *)(void *, void *, void *, int);
        reinterpret_cast<func_t>(function)(nullptr, nullptr, stack, 0);
        uint32_t top = 0;
        std::memcpy(&top, stack + 0x184, 4);
        uint32_t result = 0;
        if (top > begin && top <= begin + sizeof(data_)) {
            std::memcpy(&result, reinterpret_cast<const void *>(top - 4), 4);
        }
        return result;
    }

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

constexpr uint32_t CREATE_ENTITY = 0x0067BD40;       // create_entity(str,str)
constexpr uint32_t SET_POSITION = 0x0067AFF0;        // entity.set_rel_position(vector3d)
constexpr uint32_t SET_FACING = 0x006830E0;          // entity.set_abs_xz_facing(vector3d), a place to look at
constexpr uint32_t SET_INVULNERABLE = 0x006666C0;    // entity.set_invulnerable(num)
constexpr uint32_t APPLY_DAMAGE = 0x00666E20;        // entity.apply_damage(num)
constexpr uint32_t REMOVE_GLASS_HOUSE = 0x006623A0;  // remove_glass_house(str)
constexpr uint32_t TURN_OFF_BAR = 0x00672B00;        // turn_off_boss_health()
constexpr uint32_t SET_TIME_OF_DAY = 0x006640E0;     // set_time_of_day(num)
constexpr uint32_t CREATE_SOUND = 0x0067E920;        // create_sound_inst(str)
constexpr uint32_t PLAY_SOUND = 0x0067F390;          // sound_inst.play(num)
constexpr uint32_t STOP_SOUND = 0x0067F750;          // sound_inst.stop(num)

// ---------------------------------------------------------------------------------------------

constexpr float LEAST_HEALTH = 2;

struct fight_t {
    uint32_t sable = 0;  // handle
    bool begun = false;
    bool down = false;
    float gone = 0;      // seconds without her
    float health = 0;    // her last one
    float played = 0;    // seconds since the beginning
    bool lit = false;    // the evening has come
    int look_before = -1;  // without the module of the time of day
    uint32_t rain = 0;   // sound
    int groups = 0;      // of helpers that were called
    int waiting = 0;     // helpers still to come
    int sent = 0;
    float pause = 0;     // until the next one
};
fight_t g;

// ---------------------------------------------------------------------------------------------
// Light, rain and music

struct light_t {
    float weights[4];  // day, night, rain, sunset
    float rain;
};
// At the beginning and after each group. More night or rain, and Venom can no longer be told from the street
constexpr light_t LIGHTS[] = {{{0, 0, 0.25f, 0.75f}, 0.45f}, {{0, 0.06f, 0.3f, 0.64f}, 0.75f}, {{0, 0.14f, 0.3f, 0.56f}, 1}};
constexpr float DUSK_SECONDS = 12;

void set_light(int step, float seconds)
{
    const auto &light = LIGHTS[step];
    if (daytime::stage(light.weights, light.rain, seconds) || g.look_before >= 0) {
        return;
    }
    // Only the four fixed looks. Without rain, the original has none that falls here
    g.look_before = var<int>(0x0091E000);
    script_call{}.number(3).run(SET_TIME_OF_DAY);
}

void begin_evening()
{
    g.lit = true;
    if (!g_evening || modern_ini::get_int("Look", "TimeOfDay", -1) >= 0) {
        return;
    }
    set_light(0, 0);
    log_line(g.look_before < 0 ? "evening with rain" : "evening");
}

void begin_rain_sound()
{
    const auto owner = script_object_of_mission();
    if (!g_evening || g.look_before >= 0 || owner == 0) {
        return;
    }
    g.rain = script_call{}.text("sfx_rain_1").run(CREATE_SOUND, owner);
    if (g.rain != 0) {
        script_call{}.entity(g.rain).number(0).run(PLAY_SOUND, owner);
    }
}

// Also when the game has already gone on: the sound is looked up by its number, the light knows whether it still counts
void end_evening()
{
    if (g.rain != 0) {
        script_call{}.entity(g.rain).number(0.5f).run(STOP_SOUND);
        g.rain = 0;
    }
    daytime::end_stage();
    if (g.look_before >= 0) {
        script_call{}.number(static_cast<float>(g.look_before)).run(SET_TIME_OF_DAY);
        g.look_before = -1;
    }
}

// Entry of the table in which the names of the scripts lead to a recording. The volume is multiplied with the one of the
// recording: 0.4 comes from here for the original track (which has 1 of its own), the new one brings its 0.4 along.
// A sound that plays keeps looking here, so it stays changed until the end of the fight.
struct alias_t {
    uint32_t name;
    uint32_t target;
    float volume;
};
alias_t *g_alias = nullptr;
alias_t g_alias_before{};

void change_music()
{
    const auto table = var<uint32_t>(0x0095C854);
    if (!g_music || g_alias != nullptr || table == 0) {
        return;
    }
    const auto name = static_cast<uint32_t>(to_hash("v09_01gp01_mus_greatescap"));
    auto *entry = tcall<alias_t *>(0x005C9E50, table, name);
    if (entry == nullptr || entry->name != name) {
        return;
    }
    g_alias = entry;
    g_alias_before = *entry;
    entry->target = static_cast<uint32_t>(to_hash("v10_01gp01_mus_beetlebatt"));
    entry->volume = 1;
    log_line("music changed");
}

void restore_music()
{
    if (g_alias != nullptr && g_alias->name == g_alias_before.name) {
        g_alias->target = g_alias_before.target;
        g_alias->volume = g_alias_before.volume;
    }
    g_alias = nullptr;
}

// ---------------------------------------------------------------------------------------------
// Helpers

constexpr const char *PACK = "v09_extra_pack";
constexpr int GROUPS = 2;
constexpr float GROUP_AT[GROUPS] = {0.8f, 0.45f};  // part of Sable's health
constexpr float ORIGIN_HEIGHT = 1.1f;             // of a figure above the ground, estimated

struct soldier_t {
    const char *path;  // as in the script
    const char *entity;
};
constexpr soldier_t RIFLE = {"characters\\gmu_sable_merc\\gmu_sable_merc", "gmu_sable_merc"};
constexpr soldier_t GRENADES = {"characters\\gmu_sable_merc\\gmu_sable_merc_grenade", "gmu_sable_merc_grenade"};

resource_pack_slot *pack_slot()
{
    auto *partition = resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION);
    if (partition == nullptr) {
        return nullptr;
    }
    const string_hash wanted{PACK};
    for (auto *slot : partition->get_pack_slots()) {
        if (slot != nullptr && slot->get_name_key().m_hash == wanted) {
            return slot->is_pack_ready() ? slot : nullptr;
        }
    }
    return nullptr;
}

bool ray(vec3 from, vec3 to, vec3 &point, vec3 &normal)
{
    if (var<uint32_t>(0x00960070) == 0 || var<uint32_t>(0x00960064) == 0) {
        return false;
    }
    uint32_t region = 0;
    uint32_t entity = 0;
    uint32_t box = 0;
    return ccall<bool>(0x005C4DD0, &from, &to, var<uint32_t>(0x00960070), var<uint32_t>(0x00960064), &point, &normal, &region, &entity, &box, false);
}

// The invisible walls (v09_sable_gh) stand around a crossing: middle, half of the width in both directions
constexpr vec3 CROSSING = {-500.7f, 1, 1034.4f};

// A place on the street, 20 to 42 m from the middle of the crossing, not next to the hero
bool find_place(vec3 player, vec3 &result)
{
    for (int i = 0; i < 6; ++i) {
        const auto along = static_cast<float>(20 + std::rand() % 23) * (std::rand() % 2 == 0 ? 1.0f : -1.0f);
        const auto across = static_cast<float>(std::rand() % 13 - 6);
        const bool east = std::rand() % 2 == 0;
        const vec3 at{CROSSING.x + (east ? along : across), CROSSING.y, CROSSING.z + (east ? across : along)};
        vec3 ground;
        vec3 normal;
        vec3 wall;
        if (flat(at, player) < 14 || !ray({at.x, 12, at.z}, {at.x, -4, at.z}, ground, normal) || normal.y < 0.95f || std::abs(ground.y) > 2 ||
            ray({CROSSING.x, ground.y + 2.5f, CROSSING.z}, {at.x, ground.y + 1.5f, at.z}, wall, normal)) {
            continue;
        }
        result = {at.x, ground.y + ORIGIN_HEIGHT, at.z};
        return true;
    }
    return false;
}

bool send_helper(const soldier_t &kind, vec3 place, vec3 player)
{
    auto *slot = pack_slot();
    const auto owner = script_object_of_mission();
    if (slot == nullptr || owner == 0) {
        log_line("the pack with the soldiers is not there");
        return false;
    }
    uint32_t handle = 0;
    resource_manager::push_resource_context(slot);
    const resource_key key{string_hash{kind.entity}, RESOURCE_KEY_TYPE_ENTITY};
    if (resource_manager::get_resource(key, nullptr, nullptr) != nullptr) {
        char name[24];
        std::snprintf(name, sizeof(name), "ARENA_MERC_%d", g.sent);
        handle = script_call{}.text(kind.path).text(name).run(CREATE_ENTITY, owner);
    }
    resource_manager::pop_resource_context();
    if (find(handle) == 0) {
        log_line("%s cannot be created", kind.entity);
        return false;
    }
    script_call{}.entity(handle).vector(place).run(SET_POSITION);
    script_call{}.entity(handle).vector(player).run(SET_FACING);
    ++g.sent;
    log_line("%s comes at %.0f %.1f %.0f", kind.entity, static_cast<double>(place.x), static_cast<double>(place.y), static_cast<double>(place.z));
    return true;
}

void advance_helpers(float dt, float part)
{
    if (g.groups < GROUPS && part <= GROUP_AT[g.groups]) {
        const int all = std::min(g_helpers, 6);
        g.waiting += g.groups == 0 ? (all + 1) / 2 : all / 2;
        ++g.groups;
        log_line("group %d of the Wild Pack is called", g.groups);
        if (g.lit && g_evening) {
            set_light(g.groups, DUSK_SECONDS);
        }
    }
    g.pause -= dt;
    if (g.waiting <= 0 || g.pause > 0 || hero() == 0) {
        return;
    }
    const auto player = position_of(hero());
    vec3 place;
    if (!find_place(player, place)) {
        return;  // again in the next step
    }
    // The last one of the second group has the grenades
    const bool grenades = g.groups == GROUPS && g.waiting == 1;
    if (send_helper(grenades ? GRENADES : RIFLE, place, player)) {
        --g.waiting;
        g.pause = 1.2f;
    } else {
        g.waiting = 0;
        g.groups = GROUPS;
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------

namespace arena_sable {

void configure()
{
    g_log = modern_ini::get_int(SECTION, "Log", 1) != 0;
    g_helpers = std::clamp(modern_ini::get_int(SECTION, "SableHelpers", 4), 0, 6);
    g_evening = modern_ini::get_int(SECTION, "SableEvening", 1) != 0;
    g_music = modern_ini::get_int(SECTION, "SableMusic", 1) != 0;
}

void reset()
{
    end_evening();
    restore_music();
    g = {};
}

progress advance(float dt, bool playing)
{
    if (g.down) {
        return progress::beaten;
    }
    if (!g.begun) {
        change_music();
    }
    if (g.sable == 0) {
        const auto *watched = watched_entity();
        if (watched == nullptr || find(*watched) == 0 || health_of(find(*watched)) == nullptr) {
            return progress::running;
        }
        g.sable = *watched;
        begin_evening();  // the screen is still black
    }

    auto *health = health_of(find(g.sable));
    if (health == nullptr) {
        // Nobody can defeat her without her health going down to the least. The usual way here is "exit mission" in
        // the pause menu: the script ends and takes her along.
        g.gone += dt;
        if (g.gone > 1 && g.begun) {
            log_line("she is gone with health %.0f, %s", static_cast<double>(g.health),
                     script_object_of_mission() == 0 ? "the mission was ended" : "the mission still runs");
            return progress::gone;
        }
        return progress::running;
    }
    g.gone = 0;
    g.health = health[0];
    if (health[2] <= LEAST_HEALTH * 2) {
        return progress::running;
    }
    health[1] = LEAST_HEALTH;
    if (!g.begun) {
        // The script fills her health up and shows the bar in the same step
        if (!boss_bar_is_shown()) {
            return progress::running;
        }
        g.begun = true;
        begin_rain_sound();
        log_line("fight begins, health %.0f of %.0f", static_cast<double>(health[0]), static_cast<double>(health[2]));
    }
    g.played += dt;
    if (health[0] <= LEAST_HEALTH + 0.01f) {
        return progress::beaten;
    }
    if (playing) {
        advance_helpers(dt, health[0] / health[2]);
    }
    return progress::running;
}

bool has_begun()
{
    return g.begun;
}

void knock_out()
{
    if (g.down) {
        return;
    }
    g.down = true;
    const auto player = hero();
    auto *own = health_of(player);
    auto *watched = watched_entity();
    if (player == 0 || own == nullptr || watched == nullptr) {
        log_line("knock out is not possible");
        return;
    }
    // The original protects him here as well. The script goes on as soon as the health it watches is at most 1: from now
    // on it is his.
    if (own[0] > 0) {
        own[0] = std::max(own[0], std::min(5.0f, own[2]));
    }
    script_call{}.entity(handle_of(player)).number(1).run(SET_INVULNERABLE);
    *watched = handle_of(player);

    if (auto *health = health_of(find(g.sable)); health != nullptr) {
        health[1] = 0;
        script_call{}.entity(g.sable).number(health[0] + 10).run(APPLY_DAMAGE);
    }
    log_line("knocked out, %d helpers came", g.sent);
}

void leave()
{
    if (g.down) {
        if (const auto player = hero(); player != 0) {
            script_call{}.entity(handle_of(player)).number(0).run(SET_INVULNERABLE);
        }
        // Both as in the original at the end of this part
        script_call{}.text("v09_sable_gh").run(REMOVE_GLASS_HOUSE);
        script_call{}.run(TURN_OFF_BAR);
    }
    end_evening();
    restore_music();
    g = {};
}

}  // namespace arena_sable
