// Weight for heavy hits of the player.
//
// apply_damage (0x004FDBD0) is watched behind its last calculation: the health of the target has already changed, so
// nothing here can change the damage. What counts as heavy: the last blow of a combo, a counter after a dodge at the
// right moment, heavy single blows, and the blow that takes down the last opponent of a group.
//
// The stop slows the world down (world + 0x158) and is ended by the clock in the picture of the game, so it is equally
// long at every frame rate. Input goes on being read, several hits in one blow do not add up.

#include "hit_feel.h"

#include "arena.h"
#include "carnage_moves.h"
#include "comic_paint.h"
#include "controller.h"
#include "controller_ini.h"
#include "daytime.h"
#include "dodge.h"
#include "finisher.h"
#include "photo.h"
#include "settings_reload.h"
#include "test_copy.h"
#include "ui_canvas.h"

#include "string_hash.h"
#include "utility.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr const char *SECTION = "HitFeel";
constexpr float PI = 3.14159265f;
constexpr float FIGHT = 40;  // metres around the player

struct config_t {
    bool on;
    bool words;      // comic words, a switch of their own
    bool test_words; // at every heavy hit, for pictures
    int test_fight;  // plays by itself: 1 = blows, 2 = kicks, 3 = both in turn, 4 = after a stop only during it
    int test_hour = -1;
    int log;
};
config_t g_cfg{};

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [HitFeel] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double num(float value)
{
    return static_cast<double>(value);
}

double now_seconds()
{
    LARGE_INTEGER count{};
    LARGE_INTEGER rate{};
    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&rate);
    return static_cast<double>(count.QuadPart) / static_cast<double>(rate.QuadPart);
}

// Copies of the game for tests take values from the variable USM_HITFEEL as well: "Log=1;Words=2"
int read_value(const char *key, int fallback)
{
    if (test_copy_active()) {
        char text[256]{};
        GetEnvironmentVariableA("USM_HITFEEL", text, sizeof(text));
        const std::string all = std::string{";"} + text;
        const std::string find = std::string{";"} + key + "=";
        if (const auto pos = all.find(find); pos != std::string::npos) {
            return std::atoi(all.c_str() + pos + find.size());
        }
    }
    return modern_ini::get_int(SECTION, key, fallback);
}

void load_config()
{
    g_cfg.on = read_value("Enabled", 1) != 0;
    g_cfg.words = read_value("Words", 1) != 0;
    g_cfg.test_words = read_value("TestWords", 0) != 0;
    if (const int hour = test_copy_active() ? read_value("TestHour", -1) : -1; hour >= 0) {
        g_cfg.test_hour = hour;
    }
    g_cfg.test_fight = test_copy_active() ? read_value("TestFight", 0) : 0;
    g_cfg.log = read_value("Log", 0);
}

// ---------------------------------------------------------------------------------------------
// Access to the original objects

template <typename T>
T &at(void *object, uint32_t offset)
{
    return *reinterpret_cast<T *>(static_cast<char *>(object) + offset);
}

template <typename Result, typename... Args>
Result call_virtual(void *object, uint32_t slot, Args... args)
{
    using function_t = Result(__fastcall *)(void *, void *, Args...);
    return at<function_t>(at<void *>(object, 0), slot)(object, nullptr, args...);
}

template <typename Result, typename... Args>
Result call_this(uint32_t address, void *object, Args... args)
{
    using function_t = Result(__fastcall *)(void *, void *, Args...);
    return reinterpret_cast<function_t>(address)(object, nullptr, args...);
}

struct vec3 {
    float x = 0, y = 0, z = 0;
};

void *world()
{
    return *reinterpret_cast<void **>(0x0095C770);
}

void *hero()
{
    void *w = world();
    return w != nullptr ? at<void *>(w, 0x230) : nullptr;
}

vec3 position_of(void *entity)
{
    if ((at<uint32_t>(entity, 0x8) & 0x10000000) != 0) {
        call_this<void>(0x004DB590, entity, 1);
    }
    const float *m = at<const float *>(entity, 0x14);
    return m != nullptr ? vec3{m[12], m[13], m[14]} : vec3{};
}

void *combat_of(void *actor)
{
    void *core = actor != nullptr ? call_virtual<void *>(actor, 0x48) : nullptr;
    return core != nullptr ? call_this<void *>(0x006A3390, core, uint32_t{to_hash("combat_inode")}, 0) : nullptr;
}

// combat_inode and damage_interface
constexpr uint32_t COMBAT_TARGET = 0x20;
constexpr uint32_t COMBAT_MOVE = 0x40;
constexpr uint32_t DAMAGE_OWNER = 0x04;
constexpr uint32_t DAMAGE_LAST = 0x134;
constexpr uint32_t DAMAGE_HEALTH = 0x1FC;
constexpr uint32_t DAMAGE_LOWEST = 0x200;
constexpr uint32_t DAMAGE_HIGHEST = 0x204;

// Name of the attack that is under way, 0 = none
uint32_t move_of(void *combat)
{
    if (combat == nullptr) {
        return 0;
    }
    const auto index = at<int32_t>(combat, COMBAT_MOVE);
    void *core = at<void *>(combat, 0x08);
    void *resource = core != nullptr ? at<void *>(core, 0x6C) : nullptr;
    void *combos = resource != nullptr ? at<void *>(resource, 0x10) : nullptr;
    if (index < 0 || combos == nullptr || static_cast<uint32_t>(index) >= at<uint32_t>(combos, 0x04)) {
        return 0;
    }
    void **moves = at<void **>(combos, 0x08);
    return moves != nullptr && moves[index] != nullptr ? at<uint32_t>(moves[index], 0x08) : 0;
}

// A living one that can fight and has not chosen somebody else (as the police does with a boss). Passers-by have no combat_inode
bool is_opponent(void *damage_ifc, void *player)
{
    void *owner = damage_ifc != nullptr ? at<void *>(damage_ifc, DAMAGE_OWNER) : nullptr;
    if (owner == nullptr || owner == player || at<float>(damage_ifc, DAMAGE_HEALTH) <= at<float>(damage_ifc, DAMAGE_LOWEST)) {
        return false;
    }
    void *combat = combat_of(owner);
    if (combat == nullptr) {
        return false;
    }
    auto target = at<uint32_t>(combat, COMBAT_TARGET);
    void *chosen = target != 0 ? call_this<void *>(0x00601660, &target) : nullptr;
    return chosen == nullptr || chosen == player;
}

// Opponents around the player and the nearest of them
int opponents(void *player, float radius, vec3 *nearest = nullptr)
{
    void *list = *reinterpret_cast<void **>(0x0095A660);
    if (list == nullptr || player == nullptr) {
        return 0;
    }
    int count = 0;
    const auto home = position_of(player);
    for (auto **i = at<void **>(list, 0x04); i != at<void **>(list, 0x08); ++i) {
        if (!is_opponent(*i, player)) {
            continue;
        }
        const auto p = position_of(at<void *>(*i, DAMAGE_OWNER));
        const float distance = std::hypot(p.x - home.x, p.y - home.y, p.z - home.z);
        if (distance < radius) {
            ++count;
            if (nearest != nullptr) {
                *nearest = p;
                radius = distance;
            }
        }
    }
    return count;
}

// ---------------------------------------------------------------------------------------------
// Which blows are heavy

enum class weight { none, last_of_combo, heavy, counter, last_enemy };
constexpr const char *WEIGHTS[]{"", "end of a combo", "heavy blow", "counter", "last enemy"};

struct move_t {
    const char *name;
    uint32_t hash;
    int step;  // of a combo that grows with the upgrades, 0 = always heavy
};

#define MOVE(name, step) {name, to_hash(name), step}
constexpr move_t MOVES[]{
    // Spider-Man and Peter
    MOVE("Punch3", 3), MOVE("Punch4", 4), MOVE("Punch5", 5), MOVE("Kick3", 3), MOVE("Kick4", 4), MOVE("Kick5", 5),
    MOVE("Bounce_Punch1_Punch", 0), MOVE("Bounce_Punch1_Kick", 0), MOVE("Bounce_Punch1_Grab", 0),
    MOVE("Bounce_Kick1_Punch", 0), MOVE("Bounce_Kick1_Kick", 0), MOVE("Bounce_Kick1_Grab", 0),
    // Venom and Carnage
    MOVE("Claw_3", 0), MOVE("Tentacle_5", 0), MOVE("Tentacle_5_AI", 0), MOVE("Jump_Punch", 0), MOVE("Jump_Tentacle", 0),
    MOVE("Grab1", 0), MOVE("Grab_Out_of_Range", 0), MOVE("Grab3_Punch", 0),
};
#undef MOVE

struct state_t {
    void *world = nullptr;
    int best_step = 3;     // longest combo seen so far, its last step is the heavy one
    int most = 0;          // opponents at once since the last group was beaten
    int largest = 0;       // the same for the whole fight, for the log
    bool word_used = false;
    double seen = -100;    // opponents or blows for the last time
    double next_count = 0;
    double next_word = 0;
    double next_stop = 0;
    void *dead = nullptr;
    double dead_time = -100;

    int blows = 0, stops = 0, words = 0;  // for the log
    float damage = 0;
};
state_t g{};

const move_t *known_move(uint32_t hash)
{
    const auto *found = std::find_if(std::begin(MOVES), std::end(MOVES), [&](const move_t &m) { return m.hash == hash; });
    return found != std::end(MOVES) ? found : nullptr;
}

// ---------------------------------------------------------------------------------------------
// The stop

struct stop_t {
    bool on = false;
    void *world = nullptr;
    double end = 0;
    double start = 0;
};
stop_t g_stop{};
constexpr float STOPPED = 0.05f;

double world_speed()
{
    void *w = world();
    return w != nullptr ? num(at<float>(w, 0x158)) : 0;
}

void end_stop()
{
    if (!g_stop.on) {
        return;
    }
    g_stop.on = false;
    // Only if nobody else has changed the speed in the meantime
    if (void *w = world(); w != nullptr && w == g_stop.world && std::abs(at<float>(w, 0x158) - STOPPED) < 0.0001f) {
        at<float>(w, 0x158) = dodge_world_speed();
    }
    if (g_cfg.log != 0) {
        log_line("stop lasted %.3f s, speed now %.2f", now_seconds() - g_stop.start, world_speed());
    }
}

bool start_stop(double seconds)
{
    void *w = world();
    const double now = now_seconds();
    if (g_stop.on) {
        g_stop.end = std::max(g_stop.end, std::min(now + seconds, g_stop.end + 0.03));
        return false;
    }
    if (now < g.next_stop || std::abs(at<float>(w, 0x158) - dodge_world_speed()) > 0.0001f) {
        return false;
    }
    g_stop = {true, w, now + seconds, now};
    g.next_stop = now + seconds + 0.45;
    at<float>(w, 0x158) = STOPPED;
    return true;
}

// ---------------------------------------------------------------------------------------------
// Pictures of the words. One is always painted in advance in a thread of its own.

enum figure { SPIDER, VENOM, CARNAGE };

struct look_t {
    comic_paint::palette colors;
    const char *words[4];
};
constexpr look_t LOOKS[]{
    {{0xFFD21F, 0xE9213B, 0x22D3EE, 0xFF2E93}, {"THWACK!", "KRAK!", "WHAM!", "POW!"}},
    {{0xF7F1E3, 0x7A5CFF, 0x22D3EE, 0xFF2E93}, {"KRUNCH!", "THOOM!", "KROOM!", "CHOMP!"}},
    {{0xFF3B30, 0x7A0616, 0x22D3EE, 0xFFD21F}, {"SLASH!", "SHRAK!", "SKRAK!", "SLICE!"}},
};

figure figure_now()
{
    constexpr uint32_t VENOM_COMBAT = 0x0087BD00;
    if (carnage_is_active()) {
        return CARNAGE;
    }
    void *combat = combat_of(hero());
    return combat != nullptr && at<uint32_t>(combat, 0) == VENOM_COMBAT ? VENOM : SPIDER;
}

enum { PAINT_NONE, PAINT_BUSY, PAINT_DONE };
struct picture_t {
    std::atomic<int> state{PAINT_NONE};
    figure who = SPIDER;
    int word = -1;
    std::vector<uint32_t> pixels;
    IDirect3DTexture9 *texture = nullptr;
    bool in_texture = false;
};
picture_t g_picture;

DWORD WINAPI paint_thread(void *)
{
    auto &p = g_picture;
    const auto &look = LOOKS[p.who];
    p.pixels = comic_paint::paint(look.words[p.word], look.colors, static_cast<uint32_t>(p.word) + 3);
    p.state = PAINT_DONE;
    return 0;
}

void upload(IDirect3DDevice9 *dev)
{
    auto &p = g_picture;
    if (p.pixels.empty()) {
        g_cfg.words = false;
        log_line("the words could not be painted");
        return;
    }
    if (p.texture == nullptr && FAILED(IDirect3DDevice9_CreateTexture(dev, comic_paint::WIDTH, comic_paint::HEIGHT, 1, 0, D3DFMT_A8R8G8B8,
                                                                      D3DPOOL_MANAGED, &p.texture, nullptr))) {
        p.texture = nullptr;
        g_cfg.words = false;
        return;
    }
    D3DLOCKED_RECT locked{};
    if (SUCCEEDED(IDirect3DTexture9_LockRect(p.texture, 0, &locked, nullptr, 0))) {
        for (int y = 0; y < comic_paint::HEIGHT; ++y) {
            std::memcpy(static_cast<char *>(locked.pBits) + y * locked.Pitch, &p.pixels[static_cast<size_t>(y) * comic_paint::WIDTH],
                        comic_paint::WIDTH * 4);
        }
        IDirect3DTexture9_UnlockRect(p.texture, 0);
        p.in_texture = true;
    }
    std::vector<uint32_t>{}.swap(p.pixels);
}

// The next picture is there when it is needed
void prepare_picture(IDirect3DDevice9 *dev)
{
    auto &p = g_picture;
    if (!g_cfg.words || p.state == PAINT_BUSY) {
        return;
    }
    if (p.state == PAINT_DONE && !p.in_texture && !p.pixels.empty()) {
        upload(dev);
        return;
    }
    static double s_next = 0;
    const double now = now_seconds();
    if (now < s_next || !photo_in_normal_play()) {
        return;
    }
    s_next = now + 0.5;
    const auto who = figure_now();
    if (p.state == PAINT_NONE || p.who != who) {
        p.in_texture = false;
        p.word = p.word >= 0 && p.who == who ? (p.word + 1) % 4 : static_cast<int>(GetTickCount() / 16 % 4);
        p.who = who;
        p.state = PAINT_BUSY;
        const HANDLE thread = CreateThread(nullptr, 0, paint_thread, nullptr, 0, nullptr);
        if (thread == nullptr) {
            p.state = PAINT_NONE;
            return;
        }
        SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
        CloseHandle(thread);
    }
}

// ---------------------------------------------------------------------------------------------
// What is on the screen

struct effect_t {
    double start = -100;
    vec3 place;
    uint32_t seed = 0;
    weight kind = weight::none;
};
effect_t g_strokes{};  // ink strokes of a heavy hit
effect_t g_word{};

bool word_is_shown()
{
    return now_seconds() - g_word.start < 0.8;
}

bool start_word(const vec3 &place)
{
    auto &p = g_picture;
    if (!g_cfg.words || p.state != PAINT_DONE || !p.in_texture || word_is_shown()) {
        return false;
    }
    g_word = {now_seconds(), place, 0, weight::none};
    return true;
}

// ---------------------------------------------------------------------------------------------
// Blows

void new_world()
{
    end_stop();
    const int step = g.best_step;
    g = {};
    g.world = world();
    g.best_step = step;
    g_strokes.start = -100;
    g_word.start = -100;
}

void count_opponents(double now)
{
    if (now < g.next_count) {
        return;
    }
    g.next_count = now + 0.5;
    const int count = opponents(hero(), FIGHT);
    if (count > 0) {
        g.seen = now;
        g.most = std::max(g.most, count);
    } else if (now - g.seen > 6 && (g.most > 0 || g.blows > 0)) {
        if (g_cfg.log != 0) {
            log_line("fight over: %d opponents at once, %d blows, damage %.1f, %d stops, %d words", std::max(g.most, g.largest), g.blows, num(g.damage), g.stops, g.words);
        }
        g.most = g.largest = 0;
        g.word_used = false;
        g.blows = g.stops = g.words = 0;
        g.damage = 0;
    }
}

extern "C" [[gnu::used]] void __cdecl hit_feel_damage(void *target, void *attacker)
{
    constexpr float INSTANT_KILL = 1000;
    void *player = hero();
    void *owner = at<void *>(target, DAMAGE_OWNER);
    const float damage = at<float>(target, DAMAGE_LAST);
    if (player == nullptr || attacker != player || owner == nullptr || owner == player || !(damage > 0) || damage >= INSTANT_KILL ||
        !photo_in_normal_play() || call_virtual<void *>(owner, 0x48) == nullptr) {
        return;
    }
    if (g.world != world()) {
        new_world();
    }

    const double now = now_seconds();
    void *combat = combat_of(player);
    const auto hash = move_of(combat);
    const auto *move = known_move(hash);
    const float health = at<float>(target, DAMAGE_HEALTH);
    const bool dead = health <= at<float>(target, DAMAGE_LOWEST);
    const bool again = dead && g.dead == owner && now - g.dead_time < 10;  // still flying through the air
    g.seen = now;
    ++g.blows;
    g.damage += damage;

    auto heavy = weight::none;
    if (move != nullptr) {
        g.best_step = std::max(g.best_step, move->step);
        if (move->step == 0) {
            heavy = weight::heavy;
        } else if (move->step == g.best_step) {
            heavy = weight::last_of_combo;
        }
    }
    const bool counter = dodge_counter_hit();
    if (counter) {
        heavy = weight::counter;
    }
    if (dead && !again) {
        g.dead = owner;
        g.dead_time = now;
        const bool boss = at<float>(target, DAMAGE_HIGHEST) >= 120;  // ordinary ones have up to 50
        if (opponents(player, FIGHT) == 0 && (g.most >= 2 || boss)) {
            heavy = weight::last_enemy;
            g.largest = std::max(g.largest, g.most);
            g.most = 0;  // the next one needs a new group
        }
    }
    if (g_cfg.log != 0) {
        log_line("blow: %s (%08X), damage %.2f, health %.1f of %.1f%s%s", move != nullptr ? move->name : "-", static_cast<unsigned>(hash), num(damage),
                 num(health), num(at<float>(target, DAMAGE_HIGHEST)), heavy != weight::none ? ", " : "", WEIGHTS[static_cast<int>(heavy)]);
    }
    if (heavy == weight::none || again) {
        return;
    }

    auto place = position_of(owner);
    // A finishing attack has a slow motion of its own
    if (g_cfg.on && !finisher::is_running() && start_stop(heavy == weight::last_enemy ? 0.085 : heavy == weight::counter ? 0.070 : 0.055)) {
        ++g.stops;
        g_strokes = {now, place, GetTickCount(), heavy};
        gamepad_pulse(heavy == weight::last_enemy ? 1.0f : 0.8f, 0.6f, 0.13);
        if (g_cfg.log != 0) {
            log_line("stop %d for %s", g.stops, WEIGHTS[static_cast<int>(heavy)]);
        }
    }
    // At a real highlight only, once in a fight and never soon after the last one
    const bool highlight = heavy == weight::last_enemy || (heavy == weight::counter && dead);
    if (((highlight && !g.word_used && now >= g.next_word) || g_cfg.test_words) && start_word(place)) {
        g.word_used = true;
        g.next_word = now + 60;
        ++g.words;
        if (g_cfg.log != 0) {
            log_line("word %d: %s", g.words, LOOKS[g_picture.who].words[g_picture.word]);
        }
    }
}

// Instead of fld dword ptr [esi + 0x134] at 0x004FE316, esi = damage_interface of the target
[[gnu::naked]] void after_damage()
{
    asm("pushad\n\t"
        "mov eax, dword ptr [esp + 0x48]\n\t"  // 0x20 pushad, 4 return address, 0x24 first argument
        "push eax\n\t"
        "push esi\n\t"
        "call _hit_feel_damage\n\t"
        "add esp, 8\n\t"
        "popad\n\t"
        "fld dword ptr [esi + 0x134]\n\t"
        "ret");
}

// ---------------------------------------------------------------------------------------------
// Picture

struct camera_t {
    bool valid = false;
    float clip[16]{};
};
camera_t g_camera;
uint32_t g_world_end = 0;
uint32_t g_original_picture = 0;

// End of the world scene, its camera is still the current one
void __cdecl world_end()
{
    if (const auto scene = *reinterpret_cast<const uint32_t *>(0x00971F00); scene != 0) {
        std::memcpy(g_camera.clip, reinterpret_cast<const void *>(scene + 0x18C), sizeof(g_camera.clip));
        g_camera.valid = true;
    }
    reinterpret_cast<void(__cdecl *)()>(g_world_end)();
}

struct spot_t {
    ui::vec2 at;
    float metre;  // pixels
};

bool project(const ui::canvas &c, const vec3 &p, spot_t &out)
{
    const auto &m = g_camera.clip;
    float q[4];
    for (int i = 0; i < 4; ++i) {
        q[i] = p.x * m[i] + p.y * m[4 + i] + p.z * m[8 + i] + m[12 + i];
    }
    if (!g_camera.valid || !(q[3] > 0.5f)) {
        return false;
    }
    out.at = {(q[0] / q[3] * 0.5f + 0.5f) * c.width, (0.5f - q[1] / q[3] * 0.5f) * c.height};
    out.metre = std::sqrt(m[1] * m[1] + m[5] * m[5] + m[9] * m[9]) / q[3] * c.height * 0.5f;
    return true;
}

constexpr double STROKES = 0.15;

// A few brush strokes that jump away from the hit. Ink with a paper core, nothing covers the whole picture
void draw_strokes(ui::canvas &c)
{
    const float t = static_cast<float>((now_seconds() - g_strokes.start) / STROKES);
    spot_t spot{};
    if (t >= 1 || !project(c, g_strokes.place, spot)) {
        return;
    }
    const float unit = std::clamp(spot.metre, 45 * c.u, 260 * c.u) * (g_strokes.kind == weight::last_enemy ? 1.25f : 1.0f);
    const float out = 1 - (1 - t) * (1 - t);
    uint32_t seed = g_strokes.seed;
    const auto random = [&] {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>(seed >> 12) / 1048575.0f;
    };
    constexpr int COUNT = 9;
    c.alpha = std::min(1.0f, (1 - t) * 2.0f);
    for (int i = 0; i < COUNT; ++i) {
        const float a = (static_cast<float>(i) + 0.6f * random()) * 2 * PI / COUNT;
        const float r0 = unit * (0.42f + 0.55f * out);
        const float r1 = r0 + unit * (0.25f + 0.40f * random()) * (1 - 0.6f * t);
        const ui::vec2 dir{std::cos(a), std::sin(a)};
        const auto place = [&](float s) {
            const float r = r0 + (r1 - r0) * s;
            return ui::vec2{spot.at.x + dir.x * r, spot.at.y + dir.y * r};
        };
        const float thick = unit * 0.075f;
        constexpr float PARTS[]{0.0f, 0.3f, 0.6f, 1.0f};
        for (const auto &[color, share] : {std::pair{ui::INK, 1.0f}, std::pair{ui::PAPER, 0.45f}}) {
            for (int k = 0; k < 3; ++k) {
                c.line(place(PARTS[k]), place(PARTS[k + 1]), thick * share * (1.0f - 0.33f * static_cast<float>(k)), color);
            }
        }
    }
    c.alpha = 1;
}

struct step_t {
    float until;  // seconds
    int pose;
    float size;
    float turn;
    float alpha;
};
// Few pictures, each held for a moment as in a drawn film
constexpr step_t WORD_STEPS[]{{0.05f, 0, 1.28f, -0.05f, 1}, {0.10f, 0, 0.98f, 0.03f, 1}, {0.20f, 1, 0.95f, -0.02f, 1}, {0.32f, 2, 1.0f, 0.0f, 1},
                              {0.45f, 1, 1.01f, 0.015f, 1}, {0.58f, 2, 1.03f, 0.0f, 1},  {0.66f, 3, 1.05f, 0.01f, 1},  {0.72f, 3, 1.10f, 0.02f, 0.55f}};

void draw_word(ui::canvas &c)
{
    const auto &p = g_picture;
    const auto t = static_cast<float>(now_seconds() - g_word.start);
    const step_t *step = std::find_if(std::begin(WORD_STEPS), std::end(WORD_STEPS), [&](const step_t &s) { return t < s.until; });
    spot_t spot{};
    if (step == std::end(WORD_STEPS) || !p.in_texture || p.texture == nullptr || !project(c, g_word.place, spot)) {
        return;
    }

    constexpr float RATIO = static_cast<float>(comic_paint::POSE_WIDTH) / comic_paint::POSE_HEIGHT;
    const float height = std::clamp(spot.metre * 2.4f, 0.27f * c.height, 0.40f * c.height);
    // What the letters fill of it at their largest, with the misplaced colours
    const float wide = 0.57f * height * RATIO;
    const float high = 0.45f * height;
    // Beside the head of the one who was hit, on the side away from the player
    ui::vec2 middle = spot.at;
    spot_t own{};
    const bool right = !project(c, position_of(hero()), own) || spot.at.x >= own.at.x;
    middle.x += (right ? 0.34f : -0.34f) * height * RATIO;
    middle.y -= 0.42f * height + 0.4f * spot.metre;
    middle.x = std::clamp(middle.x, wide + 0.01f * c.width, c.width * 0.99f - wide);
    // Below the health and, in the arena, below the announcement of the next wave
    const bool banner = arena::is_session() && std::abs(middle.x - 0.5f * c.width) < 0.24f * c.height + wide;
    // Above the map in the corner
    const bool map = middle.x + wide > c.width - ui::standard_margin(c.width, c.height) - 0.34f * c.height;
    middle.y = std::max(middle.y, (banner ? 0.38f : 0.10f) * c.height + 0.34f * height);
    middle.y = std::min(middle.y, (map ? 0.66f : 0.95f) * c.height - high);

    const float half_h = height * 0.5f * step->size;
    const float half_w = half_h * RATIO;
    const float cs = std::cos(step->turn);
    const float sn = std::sin(step->turn);
    const auto corner = [&](float x, float y) { return ui::vec2{middle.x + x * cs - y * sn, middle.y + x * sn + y * cs}; };
    const ui::vec2 corners[4]{corner(-half_w, -half_h), corner(half_w, -half_h), corner(-half_w, half_h), corner(half_w, half_h)};
    const float u = static_cast<float>(step->pose % 2) * 0.5f;
    const float v = static_cast<float>(step->pose / 2) * 0.5f;
    constexpr float E = 1.0f / comic_paint::WIDTH;
    const ui::vec2 uv[4]{{u + E, v + E}, {u + 0.5f - E, v + E}, {u + E, v + 0.5f - E}, {u + 0.5f - E, v + 0.5f - E}};
    c.alpha = step->alpha;
    c.image(p.texture, corners, uv);
    c.alpha = 1;
}

void draw(IDirect3DDevice9 *dev)
{
    const double now = now_seconds();
    const bool word = word_is_shown();
    if ((now - g_strokes.start >= STROKES && !word) || !photo_in_normal_play() || !ui::ready(dev)) {
        return;
    }
    static ui::canvas canvas;
    canvas.begin();
    draw_strokes(canvas);
    if (word) {
        draw_word(canvas);
    }

    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }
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
    for (auto *surface : {old_target, old_depth, back}) {
        if (surface != nullptr) {
            IDirect3DSurface9_Release(surface);
        }
    }
}

// Runs to the nearest opponent and uses the attack buttons, so that fights can be compared without a player
void test_fight()
{
    static bool s_on = false;
    void *player = hero();
    if (g_cfg.test_fight == 0 || !photo_in_normal_play() || !g_camera.valid) {
        if (s_on) {
            s_on = false;
            gamepad_test_input(false);
        }
        return;
    }
    s_on = true;
    if (g_cfg.test_hour >= 0) {
        daytime::clear_rain();
        daytime::set_hour(static_cast<float>(g_cfg.test_hour));
        g_cfg.test_hour = -1;
    }
    const auto home = position_of(player);
    vec3 to{};
    float best = 200;
    if (opponents(player, best, &to) != 0) {
        to = {to.x - home.x, to.y - home.y, to.z - home.z};
        best = std::hypot(to.x, to.y, to.z);
    }
    if (best >= 200) {
        gamepad_test_input(true);
        return;
    }
    const auto &m = g_camera.clip;
    const float right = std::max(std::hypot(m[0], m[8]), 0.0001f);
    const float front = std::max(std::hypot(m[3], m[11]), 0.0001f);
    const float flat = std::max(std::hypot(to.x, to.z), 0.01f);
    const float lx = (to.x * m[0] + to.z * m[8]) / right / flat;
    const float ly = (to.x * m[3] + to.z * m[11]) / front / flat;
    const double t = std::fmod(now_seconds(), 7.6);
    const double part = std::fmod(t, 1.9);
    const char *button = nullptr;
    if (best < 3.2f && part < 1.4 && std::fmod(part, 0.28) < 0.12) {
        const bool kick = g_cfg.test_fight == 2 || (g_cfg.test_fight == 3 && t >= 3.8);
        button = kick ? "triangle" : "square";
    }
    if (g_cfg.test_fight == 4 && now_seconds() - g_stop.start < 1.4) {
        button = g_stop.on ? "square" : nullptr;  // is a press during the stop taken?
    }
    if (best > 12 && to.y > 3 && std::fmod(t, 1.0) < 0.3) {
        button = "cross";
    }
    const float push = best < 1.6f ? 0.0f : 1.0f;
    gamepad_test_input(true, lx * push, ly * push, button);
}

// Pictures for a comparison: one of every step of a word
void test_shots()
{
    static int s_taken = 0;
    static double s_word = 0;
    static size_t s_step = 0;
    if (!g_cfg.test_words || s_taken >= 60) {
        return;
    }
    if (g_word.start > s_word + 0.01) {
        s_word = g_word.start;
        s_step = 0;
    }
    constexpr double TIMES[]{0.0, 0.06, 0.12, 0.25, 0.5, 0.60, 0.76};
    if (s_word > 0 && s_step < std::size(TIMES) && now_seconds() - s_word >= TIMES[s_step]) {
        char name[48];
        std::snprintf(name, sizeof(name), "w%02d_%u", s_taken / static_cast<int>(std::size(TIMES)), static_cast<unsigned>(s_step));
        test_copy_shot(name);
        ++s_step;
        ++s_taken;
    }
}

// Between BeginScene and EndScene, the picture is complete. Also runs in menus, so the stop always ends.
void __cdecl finish_picture()
{
    reinterpret_cast<void(__cdecl *)()>(g_original_picture)();
    const double now = now_seconds();
    if (g_stop.on && (now >= g_stop.end || !photo_in_normal_play())) {
        end_stop();
    }
    void *w = world();
    if (w == nullptr || hero() == nullptr) {
        return;
    }
    if (g.world != w) {
        new_world();
    }
    if (photo_in_normal_play()) {
        count_opponents(now);
    }
    auto *dev = ui::device();
    if (dev == nullptr || photo_is_active()) {
        return;
    }
    if (g_cfg.on || g_cfg.words) {
        if (now - g_word.start > 1) {
            if (g_word.start > 0) {
                g_word.start = -100;
                g_picture.state = PAINT_NONE;  // another word next time
            }
            prepare_picture(dev);
        }
        draw(dev);
    }
    test_fight();
    test_shots();
}

uint32_t call_target(uint32_t address)
{
    int32_t distance = 0;
    std::memcpy(&distance, reinterpret_cast<const void *>(address + 1), 4);
    return address + 5 + static_cast<uint32_t>(distance);
}

}  // namespace

void hit_feel_end_stop()
{
    end_stop();
}

void hit_feel_patch()
{
    load_config();
    static constexpr uint8_t LAST[]{0xD9, 0x86, 0x34, 0x01, 0x00, 0x00, 0xE8};  // fld [esi + 0x134]; call
    if (!modern_ini::bytes_match(0x004FE316, LAST, sizeof(LAST)) || *reinterpret_cast<const uint8_t *>(0x0054E56D) != 0xE8 ||
        *reinterpret_cast<const uint8_t *>(0x0076E999) != 0xE8) {
        log_line("unknown USM.exe, nothing changed");
        return;
    }
    ui::prepare();
    g_world_end = call_target(0x0054E56D);
    g_original_picture = call_target(0x0076E999);
    REDIRECT(0x0054E56D, world_end);
    REDIRECT(0x0076E999, finish_picture);
    *reinterpret_cast<uint8_t *>(0x004FE31B) = 0x90;
    REDIRECT(0x004FE316, after_damage);
    log_line("ready: effects %d, words %d", g_cfg.on ? 1 : 0, g_cfg.words ? 1 : 0);
}

void reload::hit_feel()
{
    load_config();
}
