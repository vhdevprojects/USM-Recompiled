#include "face_expression.h"

#include "modapi/mod_loader.h"
#include "finisher.h"

#include "city_people.h"
#include "controller_ini.h"
#include "photo.h"
#include "string_hash.h"
#include "wardrobe.h"

// Battle damage, once it is part of the sources: then its levels decide about the marks, else the health
#if __has_include("battle_damage.h")
#include "battle_damage.h"
#define FACE_HAS_DAMAGE
#endif

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

namespace face_expression {
namespace {

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

struct {
    bool read = false;
    bool expressions = true;
    bool marks = true;
    int fixed = AUTO;
    int fixed_marks = -1;
    float test_health = -1;
    bool test = false;
    bool log = false;
} g_cfg;

constexpr const char *NAMES[EXPRESSION_COUNT] = {"calm", "focused", "fighting", "striking", "hurt", "smiling", "laughing", "exhausted", "closed"};

void log_line(const char *format, ...)
{
    if (!g_cfg.log) {
        return;
    }
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "%10lu [Face] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double precise(float value) { return static_cast<double>(value); }

// ---------------------------------------------------------------------------------------------
// Files

// Order in face.shapes
enum shape_t { S_CALM, S_FOCUS, S_FIGHT, S_STRIKE, S_HIT, S_HIT_2, S_SMILE, S_GRIN, S_TIRED, S_BREATH, S_BLINK, S_LEFT, S_RIGHT, S_DOWN, SHAPE_COUNT };
// How far each of them closes the eyes: only the rest is left for blinking, the lids must not go through each other
constexpr float LIDS[SHAPE_COUNT] = {0, 0.40f, 0.50f, 0.60f, 0.76f, 0.76f, 0.28f, 0.22f, 0.50f, 0, 1, 0, 0, 0};

constexpr uint32_t STRIDE = 64;

struct table_t {
    uint32_t vertex_count = 0;
    uint32_t hash = 0;
    uint32_t moving = 0;
    bool strained = false;  // one more shape: from the face as it is in the file to the neutral one
    const uint16_t *numbers = nullptr;
    const int16_t *shapes = nullptr;
};

struct {
    bool tried = false;
    std::vector<uint8_t> shapes;
    std::vector<table_t> tables;
    std::vector<uint8_t> marks;
    uint32_t steps = 0;
    uint32_t blocks = 0;
} g_files;

std::vector<uint8_t> read_file(const std::string &path)
{
    std::vector<uint8_t> data;
    if (FILE *file = std::fopen(path.c_str(), "rb")) {
        std::fseek(file, 0, SEEK_END);
        const long size = std::ftell(file);
        std::fseek(file, 0, SEEK_SET);
        if (size > 16 && size < 16 * 1024 * 1024) {
            data.resize(static_cast<size_t>(size));
            if (std::fread(data.data(), 1, data.size(), file) != data.size()) {
                data.clear();
            }
        }
        std::fclose(file);
    }
    return data;
}

uint32_t u32(const std::vector<uint8_t> &data, size_t at)
{
    uint32_t value = 0;
    std::memcpy(&value, data.data() + at, 4);
    return value;
}

bool parse_shapes()
{
    auto &d = g_files.shapes;
    if (d.size() < 16 || std::memcmp(d.data(), "UFS1", 4) != 0 || u32(d, 4) != SHAPE_COUNT || u32(d, 12) != d.size()) {
        return false;
    }
    size_t at = 16;
    for (uint32_t i = 0; i < u32(d, 8); ++i) {
        if (at + 16 > d.size()) {
            return false;
        }
        table_t t;
        t.vertex_count = u32(d, at);
        t.hash = u32(d, at + 4);
        t.moving = u32(d, at + 8);
        t.strained = (u32(d, at + 12) & 1) != 0;
        at += 16;
        const size_t numbers = (t.moving * size_t{2} + 3) & ~size_t{3};
        const size_t shapes = (SHAPE_COUNT + (t.strained ? 1u : 0u)) * size_t{t.moving} * 12;
        if (t.vertex_count > 65535 || t.moving > t.vertex_count || at + numbers + shapes > d.size()) {
            return false;
        }
        t.numbers = reinterpret_cast<const uint16_t *>(d.data() + at);
        t.shapes = reinterpret_cast<const int16_t *>(d.data() + at + numbers);
        if (std::any_of(t.numbers, t.numbers + t.moving, [&](uint16_t n) { return n >= t.vertex_count; })) {
            return false;
        }
        at += numbers + shapes;
        g_files.tables.push_back(t);
    }
    return true;
}

void read_settings()
{
    using namespace modern_ini;
    g_cfg.read = true;
    g_cfg.expressions = get_int("Face", "Expressions", 1) != 0;
    g_cfg.marks = get_int("Face", "Marks", 1) != 0;
    g_cfg.test_health = get_float("Face", "TestHealth", -1);
    g_cfg.test = get_int("Face", "Test", 0) != 0;
    g_cfg.fixed_marks = get_int("Face", "TestMarks", -1);
    g_cfg.log = get_int("Face", "Log", 0) != 0;
    const auto name = get_string("Face", "Expression", "auto");
    for (int i = 0; i < EXPRESSION_COUNT; ++i) {
        if (_stricmp(name.c_str(), NAMES[i]) == 0) {
            g_cfg.fixed = i;
        }
    }
}

// Two small files, once, when the first head is loaded
void prepare()
{
    if (!g_cfg.read) {
        read_settings();
    }
    if (g_files.tried) {
        return;
    }
    g_files.tried = true;
    const auto root = mod_loader::find_file("suits\\_base") + "\\";
    if (g_cfg.expressions) {
        g_files.shapes = read_file(root + "face.shapes");
        if (!parse_shapes()) {
            g_files.tables.clear();
            g_files.shapes = {};
        }
        log_line("face.shapes: %u heads", static_cast<unsigned>(g_files.tables.size()));
    }
    if (g_cfg.marks) {
        auto &d = g_files.marks;
        d = read_file(root + "face.marks");
        if (d.size() >= 16 && std::memcmp(d.data(), "UFM1", 4) == 0 && u32(d, 12) == d.size() && u32(d, 4) >= 2 && u32(d, 4) <= 32 &&
            size_t{u32(d, 8)} * (8 + size_t{u32(d, 4)} * 8) + 16 == d.size()) {
            g_files.steps = u32(d, 4);
            g_files.blocks = u32(d, 8);
        } else {
            d = {};
        }
        log_line("face.marks: %u blocks, %u steps", static_cast<unsigned>(g_files.blocks), static_cast<unsigned>(g_files.steps));
    }
}

// Places and normals of all corners. They are the same bits in the file of the game, in ours and in the buffer.
const table_t *find_table(const uint8_t *vertices, uint32_t count)
{
    prepare();
    if (std::none_of(g_files.tables.begin(), g_files.tables.end(), [&](const table_t &t) { return t.vertex_count == count; })) {
        return nullptr;
    }
    uint32_t hash = 0x811C9DC5u;
    for (uint32_t v = 0; v < count; ++v) {
        for (uint32_t i = 0; i < 24; ++i) {
            hash = (hash ^ vertices[v * STRIDE + i]) * 0x01000193u;
        }
    }
    for (const auto &t : g_files.tables) {
        if (t.vertex_count == count && t.hash == hash) {
            return &t;
        }
    }
    log_line("a piece with %u corners is not in face.shapes, it stays rigid (%08x)", static_cast<unsigned>(count), static_cast<unsigned>(hash));
    return nullptr;
}

// ---------------------------------------------------------------------------------------------
// What he does

enum loco_mode { LOCO_SWINGING = 3, LOCO_FALLING = 5, LOCO_JUMP = 6, LOCO_ZIP = 9 };  // eHeroLocoMode

struct weights_t {
    float v[SHAPE_COUNT]{};
};

struct enemy_t {
    uint32_t damage;
    float health;
    bool struck;
};

struct {
    uint32_t hero = 0;
    uint32_t frame = 0;    // of the world
    int64_t time = 0;
    float clock = 0;       // seconds of the running game
    bool frozen = false;
    bool near_camera = true;
    bool scene = false;

    float health = -1;
    float speed = 0;
    float place[3]{};
    int mode = 0;
    int move = -1;         // of the combat, -1 = none
    float fight_until = -1;
    float fight_began = 0;
    bool fight = false;
    int beaten = 0;        // in this fight
    int dealt = 0;
    float last_beaten = -100;
    bool finished = false;  // the last one by a finishing attack
    float smile_until = -1;
    float grin_from = -1;
    float grin_until = -1;
    std::vector<enemy_t> enemies;
    std::vector<enemy_t> before;

    // Moments: 0..1 now, and until when they are held
    float strike = 0, strike_until = -1, strike_force = 1;
    float hit = 0, hit_until = -1, hit_force = 1;
    bool hit_side = false;

    float base[SHAPE_COUNT]{};  // of the lasting ones, sum 1
    float next_blink = 2, blink_at = -10, blink_length = 0.2f;
    float next_look = 3, look_end = 0;
    int look_to = 0;
    float look[3]{};
    float breath = 0;
    int marks = 0;           // step
    float marks_moved = 0;
    int damage_level = 0;

    weights_t now;
    uint32_t version = 1;
    weights_t sent;
} g_now;

int g_photo = AUTO;
uint32_t g_random = 0x1234567;

float random01()
{
    g_random = g_random * 1664525u + 1013904223u;
    return static_cast<float>(g_random >> 8) / 16777216.0f;
}

float ramp(float x, float low, float high) { return std::clamp((x - low) / (high - low), 0.0f, 1.0f); }
float smooth(float t) { return t * t * (3 - 2 * t); }

// Moves towards the target, the shorter "seconds" the faster
void follow_value(float &value, float target, float seconds, float dt) { value += (target - value) * (1 - std::exp(-dt / seconds)); }

using get_t = uint32_t(__fastcall *)(uint32_t);

float relative_health(uint32_t damage)
{
    const auto *f = &mem<float>(damage + 0x1FC);  // now, lowest, highest
    return f[2] - f[1] > 0.001f ? std::clamp((f[0] - f[1]) / (f[2] - f[1]), 0.0f, 1.0f) : -1;
}

const float *place_of(uint32_t entity)
{
    const auto matrix = mem<uint32_t>(entity + 0x14);
    return matrix != 0 ? &mem<float>(matrix + 0x30) : nullptr;
}

float distance(const float *a, const float *b) { return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]); }

uint32_t combat_of(uint32_t hero)
{
    using node_t = uint32_t(__fastcall *)(uint32_t, void *, uint32_t, int);
    const auto core = reinterpret_cast<get_t>(mem<uint32_t>(mem<uint32_t>(hero) + 0x48))(hero);
    return core != 0 ? reinterpret_cast<node_t>(0x006A3390)(core, nullptr, to_hash("combat_inode"), 0) : 0;
}

// An enemy has announced a blow, see dodge.cpp
bool blow_comes(uint32_t combat)
{
    const auto world = mem<uint32_t>(0x0095C770);
    for (uint32_t i = 0; i < 4; ++i) {
        const auto entry = combat + 0xD8 + i * 0x94;
        if (mem<int32_t>(entry + 0x10) == 1 && mem<uint32_t>(world + 0x164) - mem<uint32_t>(entry + 0x08) <= 3) {
            return true;
        }
    }
    return false;
}

void in_fight(float seconds)
{
    auto &n = g_now;
    if (!n.fight) {
        n.fight = true;
        n.fight_began = n.clock;
        n.beaten = n.dealt = 0;
    }
    n.fight_until = std::max(n.fight_until, n.clock + seconds);
    n.grin_from = n.grin_until = n.smile_until = -1;
}

// Health of everybody near him. own = he strikes at the moment
void scan(uint32_t hero, const float *at, bool own)
{
    auto &n = g_now;
    std::swap(n.enemies, n.before);
    n.enemies.clear();
    const auto list = mem<uint32_t>(0x0095A660);  // damage_interface::all_damage_interfaces
    const auto begin = list != 0 ? mem<uint32_t>(list + 4) : 0;
    const auto end = list != 0 ? mem<uint32_t>(list + 8) : 0;
    if (begin == 0 || end < begin || end - begin > 4 * 4096) {
        return;
    }
    for (uint32_t p = begin; p != end; p += 4) {
        const auto damage = mem<uint32_t>(p);
        const auto owner = damage != 0 ? mem<uint32_t>(damage + 4) : 0;
        if (owner == 0 || owner == hero) {
            continue;
        }
        const auto *other = place_of(owner);
        if (other == nullptr || distance(other, at) > 20) {
            continue;
        }
        enemy_t e{damage, relative_health(damage), false};
        const auto was = std::find_if(n.before.begin(), n.before.end(), [&](const enemy_t &b) { return b.damage == damage; });
        if (was != n.before.end()) {
            e.struck = was->struck;
            if (e.health >= 0 && was->health - e.health > 0.002f && own && distance(other, at) < (finisher::is_running() ? 12 : 6)) {
                e.struck = true;
                ++n.dealt;
                in_fight(5);
                // The blow has landed: held a moment longer, harder for the last one
                n.strike_until = std::max(n.strike_until, n.clock + 0.22f);
                n.strike_force = std::max(n.strike_force, e.health <= 0.01f ? 1.0f : 0.88f);
                if (e.health <= 0.01f && was->health > 0.01f) {
                    ++n.beaten;
                    n.last_beaten = n.clock;
                    n.finished = finisher::is_running();
                }
            }
        }
        n.enemies.push_back(e);
    }
}

void watch(uint32_t hero, float dt)
{
    auto &n = g_now;
    const auto *at = place_of(hero);
    if (at == nullptr) {
        return;
    }
    if (dt > 0.0001f) {
        const float speed = distance(at, n.place) / dt;
        if (speed < 120) {
            follow_value(n.speed, speed, 0.25f, dt);
        }
    }
    std::copy(at, at + 3, n.place);
    const auto controller = mem<uint32_t>(hero + 0x8C);
    n.mode = controller != 0 ? mem<int>(controller + 0x0C) : 0;

    const auto table = mem<uint32_t>(hero);
    const bool has_health = (reinterpret_cast<get_t>(mem<uint32_t>(table + 0x114))(hero) & 0xFF) != 0;
    const auto damage = has_health ? reinterpret_cast<get_t>(mem<uint32_t>(table + 0x118))(hero) : 0;
    if (damage != 0 && g_cfg.test_health > 0 && n.clock > 3) {
        auto *f = &mem<float>(damage + 0x1FC);
        f[0] = std::min(f[0], f[1] + (f[2] - f[1]) * g_cfg.test_health);
    }
    const float health = damage != 0 ? relative_health(damage) : -1;
    if (n.health >= 0 && health >= 0 && n.health - health > 0.004f && health > 0) {
        const float part = n.health - health;
        in_fight(5);
        n.hit_until = n.clock + 0.26f + std::min(part, 0.3f);
        n.hit_force = std::clamp(0.75f + 2.5f * part, 0.75f, 1.0f);
        n.hit_side = n.hit < 0.05f ? random01() < 0.5f : n.hit_side;  // no jump from one side to the other
        n.blink_at = -10;
    }
    n.health = health;

    const auto combat = combat_of(hero);
    const int move = combat != 0 ? mem<int32_t>(combat + 0x40) : -1;
    if (move != n.move) {
        if (g_cfg.log) {
            log_line("move %d -> %d, mode %d, speed %.0f, health %.2f, target %08x, fight %d", n.move, move, n.mode, precise(n.speed), precise(health),
                     static_cast<unsigned>(combat != 0 ? mem<uint32_t>(combat + 0x20) : 0), n.fight ? 1 : 0);
        }
        // A new blow of a series: each one a little different
        if (move >= 0) {
            n.strike_force = 0.72f + 0.2f * random01();
        }
        n.move = move;
    }
    // A blow into the air is no fight yet, but he tenses for it
    if (move >= 0) {
        n.strike_until = std::max(n.strike_until, n.clock + 0.05f);
        if (n.fight) {
            in_fight(3);
        }
    }
    if (combat != 0 && blow_comes(combat)) {
        in_fight(3);
    }
    scan(hero, at, move >= 0 || n.strike_until > n.clock - 0.5f || finisher::is_running());

    // After a finishing attack a short moment without blows is enough, so that he is pleased while the beaten one is still seen
    if (n.fight && n.finished && !finisher::is_running()) {
        n.fight_until = std::min(n.fight_until, n.clock + 0.9f);
        n.finished = false;
    }
    if (n.fight && n.clock > n.fight_until) {
        n.fight = false;
        const bool alive = std::any_of(n.enemies.begin(), n.enemies.end(), [](const enemy_t &e) { return e.struck && e.health > 0.01f; });
        const bool won = n.beaten > 0 && !alive && n.health > 0.2f && n.clock - n.last_beaten < 9;
        log_line("fight over after %.1f s, %d blows, %d beaten, %s", precise(n.clock - n.fight_began), n.dealt, n.beaten, won ? "won" : "no smile");
        if (won) {
            n.grin_from = n.clock + 0.5f;
            n.grin_until = n.grin_from + 3.2f;
        }
    }
    if (city_people::hero_greets()) {
        n.smile_until = n.clock + 0.9f;
    }
}

void lasting(float dt)
{
    auto &n = g_now;
    float want[SHAPE_COUNT]{};
    const float low = n.health >= 0 ? 1 - ramp(n.health, 0.18f, 0.38f) : 0;
    float rest = 1;
    const auto take = [&](shape_t shape, float share) {
        want[shape] = rest * std::clamp(share, 0.0f, 1.0f);
        rest -= want[shape];
    };
    const bool in_air = n.mode == LOCO_SWINGING || n.mode == LOCO_ZIP || n.mode == LOCO_FALLING || n.mode == LOCO_JUMP;
    if (n.fight) {
        take(S_TIRED, low * 0.45f);
        take(S_FIGHT, 1);
    } else {
        if (n.clock < n.smile_until) {
            take(S_SMILE, 1);
        } else if (n.clock > n.grin_from && n.clock < n.grin_until) {
            take(S_GRIN, 1 - 0.7f * low);
        }
        take(S_FOCUS, in_air ? ramp(n.speed, 9, 24) : 0);
        take(S_TIRED, low);
        take(S_CALM, 1);
    }
    const float seconds = n.fight ? 0.10f : 0.32f;
    for (int i = 0; i < SHAPE_COUNT; ++i) {
        follow_value(n.base[i], want[i], seconds, dt);
    }

    // He breathes hard, a breath takes 1.3 s
    n.breath = low > 0.01f && n.clock > n.hit_until ? 0.5f + 0.5f * std::sin(n.clock * 4.8f) : 0;
}

void moments(float dt)
{
    auto &n = g_now;
    follow_value(n.strike, n.clock < n.strike_until ? n.strike_force : 0, n.clock < n.strike_until ? 0.045f : 0.16f, dt);
    follow_value(n.hit, n.clock < n.hit_until ? n.hit_force : 0, n.clock < n.hit_until ? 0.03f : 0.18f, dt);
    if (n.clock > n.strike_until + 0.4f) {
        n.strike_force = 0;
    }
}

// Closes in 70 ms, opens in 130 ms
float blink_now()
{
    const auto &n = g_now;
    const float t = n.clock - n.blink_at;
    return t < 0 || t > n.blink_length ? 0 : t < 0.07f ? smooth(t / 0.07f) : 1 - smooth((t - 0.07f) / (n.blink_length - 0.07f));
}

void eyes(float dt)
{
    auto &n = g_now;
    if (n.clock > n.next_blink) {
        n.blink_at = n.clock;
        n.blink_length = 0.18f + 0.05f * random01() + 0.12f * n.base[S_TIRED];
        n.next_blink = n.clock + (random01() < 0.14f ? 0.32f : 2.2f + 3.4f * random01() + (n.fight ? 1.5f : 0));
    }
    // Looks to the side now and then, only while nothing happens
    const bool calm = n.base[S_CALM] + n.base[S_TIRED] > 0.85f && n.strike < 0.05f && n.hit < 0.05f;
    if (n.clock > n.next_look) {
        n.look_to = static_cast<int>(random01() * 2.7f);
        n.look_end = n.clock + 0.5f + 1.3f * random01();
        n.next_look = n.look_end + 1.5f + 4 * random01();
        if (calm && random01() < 0.5f) {
            n.blink_at = n.clock;  // most people blink with it
            n.blink_length = 0.2f;
        }
    }
    for (int i = 0; i < 3; ++i) {
        follow_value(n.look[i], calm && i == n.look_to && n.clock < n.look_end ? (i == 2 ? 0.5f : 0.8f) : 0, 0.035f, dt);
    }
}

weights_t mix()
{
    const auto &n = g_now;
    weights_t w;
    std::copy(std::begin(n.base), std::end(n.base), w.v);
    w.v[S_BREATH] = n.breath * (n.base[S_TIRED] + (n.fight ? 0.0f : 0.15f * n.base[S_CALM] * (n.base[S_TIRED] > 0.02f ? 1.0f : 0.0f)));
    const auto over = [&](shape_t shape, float share) {
        for (auto &v : w.v) {
            v *= 1 - share;
        }
        w.v[shape] += share;
    };
    over(S_STRIKE, std::clamp(n.strike, 0.0f, 1.0f));
    over(n.hit_side ? S_HIT_2 : S_HIT, std::clamp(n.hit, 0.0f, 1.0f));
    for (int i = 0; i < 3; ++i) {
        w.v[S_LEFT + i] = n.look[i];
    }
    float lids = 0;
    for (int i = 0; i < SHAPE_COUNT; ++i) {
        lids += i == S_BLINK ? 0 : w.v[i] * LIDS[i];
    }
    w.v[S_BLINK] = blink_now() * std::max(0.0f, 1 - lids);
    return w;
}

weights_t fixed_mix(int expression)
{
    constexpr shape_t SHAPES[EXPRESSION_COUNT] = {S_CALM, S_FOCUS, S_FIGHT, S_STRIKE, S_HIT, S_SMILE, S_GRIN, S_TIRED, S_CALM};
    weights_t w;
    w.v[SHAPES[expression]] = 1;
    w.v[S_BREATH] = expression == EXHAUSTED ? 0.6f : 0;
    w.v[S_BLINK] = expression == EYES_CLOSED ? 1 : 0;
    return w;
}

// Level of the damage 0..3 -> step of the marks, two for each level
void follow_marks(bool jump, float dt)
{
    auto &n = g_now;
    bool by_health = true;
    float level = 0;
#ifdef FACE_HAS_DAMAGE
    // A costume that tears: the face goes with it, also in photo mode. The others have only the marks
    by_health = battle_damage::enabled() && !battle_damage::can_change();
    if (!by_health && battle_damage::enabled()) {
        level = battle_damage::level(true);
        jump = jump || photo_is_active();
    }
#endif
    if (by_health && (n.scene || wardrobe_is_open())) {
        jump = true;
    } else if (by_health) {
        int whole = 0;
        for (int i = 1; i <= 3; ++i) {
            whole += n.health >= 0 && n.health < 1 - 0.25f * static_cast<float>(i) + (n.damage_level >= i ? 0.05f : 0) ? 1 : 0;
        }
        n.damage_level = whole;
        level = static_cast<float>(whole);
    }
    if (g_cfg.fixed_marks >= 0) {
        level = static_cast<float>(g_cfg.fixed_marks);
    }
    const int target = std::min(static_cast<int>(level * 2 + 0.4f), static_cast<int>(g_files.steps) - 1);
    if (jump) {
        n.marks = target;
    }
    // One mark after the other: fast after a hit, slowly when he is healed
    n.marks_moved += dt;
    if (n.marks != target && n.marks_moved > (target > n.marks ? 0.08f : 0.28f)) {
        n.marks += target > n.marks ? 1 : -1;
        n.marks_moved = 0;
    }
}

// ---------------------------------------------------------------------------------------------
// Buffers

struct piece_t {
    const table_t *table = nullptr;
    std::vector<uint8_t> vertices;  // as in the file
    std::vector<uint8_t> moved;     // the corners from the first to the last that moves
    uint32_t first = 0;
    uint32_t last = 0;
    uint32_t version = 0;
};
std::unordered_map<const IDirect3DVertexBuffer9 *, piece_t> g_pieces;
uint32_t g_seen = 0;  // time a face that can move was drawn last

void deform(piece_t &p, const weights_t &w)
{
    const auto &t = *p.table;
    struct part_t {
        const int16_t *shape;
        float place;
        float normal;
    };
    part_t parts[SHAPE_COUNT + 1];
    int count = 0;
    for (int i = 0; i < SHAPE_COUNT; ++i) {
        if (std::abs(w.v[i]) > 0.002f) {
            parts[count++] = {t.shapes + size_t{t.moving} * 6 * static_cast<size_t>(i), w.v[i] / 600000, w.v[i] / 16000};
        }
    }
    if (t.strained) {
        parts[count++] = {t.shapes + size_t{t.moving} * 6 * SHAPE_COUNT, 1.0f / 600000, 1.0f / 16000};
    }
    for (uint32_t k = 0; k < t.moving; ++k) {
        float f[6];
        const auto number = t.numbers[k];
        std::memcpy(f, p.vertices.data() + number * size_t{STRIDE}, sizeof(f));
        for (int i = 0; i < count; ++i) {
            const auto *s = parts[i].shape + k * size_t{6};
            for (int c = 0; c < 3; ++c) {
                f[c] += static_cast<float>(s[c]) * parts[i].place;
                f[3 + c] += static_cast<float>(s[3 + c]) * parts[i].normal;
            }
        }
        const float length = std::sqrt(f[3] * f[3] + f[4] * f[4] + f[5] * f[5]);
        if (length > 0.05f) {
            for (int c = 3; c < 6; ++c) {
                f[c] /= length;
            }
        }
        std::memcpy(p.moved.data() + (number - p.first) * size_t{STRIDE}, f, sizeof(f));
    }
}

}  // namespace

bool knows(const uint8_t *vertices, uint32_t count) { return find_table(vertices, count) != nullptr; }

void add_piece(IDirect3DVertexBuffer9 *buffer, const uint8_t *vertices, uint32_t count)
{
    const auto *table = buffer != nullptr ? find_table(vertices, count) : nullptr;
    if (table == nullptr || table->moving == 0) {
        return;
    }
    auto &p = g_pieces[buffer];
    p = {};
    p.table = table;
    p.vertices.assign(vertices, vertices + count * size_t{STRIDE});
    const auto [low, high] = std::minmax_element(table->numbers, table->numbers + table->moving);
    p.first = *low;
    p.last = *high;
    p.moved.assign(vertices + p.first * size_t{STRIDE}, vertices + (p.last + size_t{1}) * STRIDE);
}

void remove_piece(const IDirect3DVertexBuffer9 *buffer) { g_pieces.erase(buffer); }

void follow(uint32_t hero, bool in_cutscene)
{
    prepare();
    auto &n = g_now;
    if (g_files.tables.empty() && g_files.marks.empty()) {
        return;
    }
    const auto world = mem<uint32_t>(0x0095C770);
    LARGE_INTEGER count, frequency;
    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&frequency);
    const float passed = static_cast<float>(static_cast<double>(count.QuadPart - n.time) / static_cast<double>(frequency.QuadPart));
    if (passed < 0.0005f) {
        return;  // the same picture
    }
    n.time = count.QuadPart;
    const auto frame = mem<uint32_t>(world + 0x164);
    // The figure of the main menu and the page with the costumes stand still for the game, he shall blink there as well
    n.frozen = photo_is_active() || (frame == n.frame && !wardrobe_is_open());
    n.frame = frame;
    const bool jump = n.hero != hero || passed > 1 || n.scene != in_cutscene;
    if (jump) {
        n.fight = false;
        n.fight_until = n.smile_until = n.grin_until = n.strike_until = n.hit_until = -1;
        n.strike = n.hit = 0;
        n.health = -1;
        n.enemies.clear();
        if (const auto *at = place_of(hero)) {
            std::copy(at, at + 3, n.place);
        }
        n.speed = 0;
        std::fill(std::begin(n.base), std::end(n.base), 0.0f);
        n.base[S_CALM] = 1;
    }
    n.hero = hero;
    n.scene = in_cutscene;
    const float dt = n.frozen ? 0 : std::min(passed, 0.1f);
    n.clock += dt;
    if (dt > 0) {
        watch(hero, dt);
        if (n.scene || wardrobe_is_open()) {
            n.fight = false;
            n.health = -1;
        }
        lasting(dt);
        moments(dt);
        eyes(dt);
    }
    follow_marks(jump, passed);

    int fixed = photo_is_active() && g_photo != AUTO ? g_photo : g_cfg.fixed;
    if (g_cfg.test) {
        fixed = static_cast<int>(n.clock / 1.5f) % EXPRESSION_COUNT;
    }
    const auto want = fixed != AUTO ? fixed_mix(fixed) : mix();
    if (fixed != AUTO || photo_is_active()) {
        for (int i = 0; i < SHAPE_COUNT; ++i) {
            follow_value(n.now.v[i], want.v[i], 0.07f, std::min(passed, 0.1f));
        }
    } else {
        n.now = want;
    }
    float change = 0;
    for (int i = 0; i < SHAPE_COUNT; ++i) {
        change = std::max(change, std::abs(n.now.v[i] - n.sent.v[i]));
    }
    // Far away the face is a few points large
    const auto camera = mem<uint32_t>(0x00959A70);
    const auto *eye = camera != 0 ? place_of(camera) : nullptr;
    n.near_camera = eye == nullptr || photo_is_active() || distance(eye, n.place) < 30;
    if (change > 0.004f && n.near_camera) {
        n.sent = n.now;
        ++n.version;
    }
}

void copy_moods(float *to, int count)
{
    for (int i = 0; i < count; ++i) {
        to[i] = i < SHAPE_COUNT ? g_now.now.v[i] : 0;
    }
}

int marks_step() { return std::max(g_now.marks, 0); }

void shape(IDirect3DVertexBuffer9 *buffer)
{
    const auto it = g_pieces.find(buffer);
    if (it == g_pieces.end()) {
        return;
    }
    g_seen = GetTickCount();
    auto &p = it->second;
    if (p.version == g_now.version) {
        return;
    }
    p.version = g_now.version;
    deform(p, g_now.sent);
    void *to = nullptr;
    const UINT size = static_cast<UINT>(p.moved.size());
    if (SUCCEEDED(IDirect3DVertexBuffer9_Lock(buffer, p.first * STRIDE, size, &to, 0)) && to != nullptr) {
        std::memcpy(to, p.moved.data(), size);
        IDirect3DVertexBuffer9_Unlock(buffer);
    }
}

namespace {
struct {
    const IDirect3DTexture9 *texture = nullptr;
    int step = 0;
    bool usable = false;
    uint32_t skipped = 0;  // the largest sizes were left out
} g_marked;

struct {
    const IDirect3DTexture9 *texture = nullptr;
    uint32_t color = 0;
    bool done = false;
} g_hem;
}  // namespace

void new_texture(const IDirect3DTexture9 *texture)
{
    if (g_marked.texture == texture) {
        g_marked.texture = nullptr;
    }
    if (g_hem.texture == texture) {
        g_hem.texture = nullptr;
    }
}

bool paint_hem(IDirect3DTexture9 *texture, uint32_t color)
{
    auto &h = g_hem;
    if (texture == nullptr || (h.texture == texture && h.color == color)) {
        return texture != nullptr && h.done;
    }
    h = {texture, color, false};
    D3DSURFACE_DESC desc{};
    if (FAILED(IDirect3DTexture9_GetLevelDesc(texture, 0, &desc)) || desc.Format != D3DFMT_DXT1 || desc.Pool != D3DPOOL_MANAGED ||
        desc.Width != desc.Height || (desc.Width != 2048 && desc.Width != 1024)) {
        return false;
    }
    // The whole hem looks at one spot, so only the largest size counts
    const auto part = [&](int shift, float most) {
        const float value = static_cast<float>(color >> shift & 0xFF) / 255.0f / HEM_TINT;
        return static_cast<uint32_t>(std::min(value, 1.0f) * most + 0.5f);
    };
    const uint32_t packed = part(16, 31) << 11 | part(8, 63) << 5 | part(0, 31);
    const uint32_t block[2] = {packed << 16 | packed, 0};
    constexpr float HEM_U = 0.8984375f, HEM_V = 0.341796875f;
    const auto x = static_cast<LONG>(HEM_U * static_cast<float>(desc.Width)) / 4 * 4;
    const auto y = static_cast<LONG>(HEM_V * static_cast<float>(desc.Height)) / 4 * 4;
    const RECT area{x - 4, y - 4, x + 8, y + 8};
    D3DLOCKED_RECT rect{};
    if (FAILED(IDirect3DTexture9_LockRect(texture, 0, &rect, &area, 0))) {
        return false;
    }
    for (int row = 0; row < 3; ++row) {
        for (int i = 0; i < 3; ++i) {
            std::memcpy(static_cast<uint8_t *>(rect.pBits) + row * rect.Pitch + i * 8, block, 8);
        }
    }
    IDirect3DTexture9_UnlockRect(texture, 0);
    h.done = true;
    return true;
}

void mark(IDirect3DTexture9 *texture)
{
    if (texture == nullptr || g_files.blocks == 0) {
        return;
    }
    auto &m = g_marked;
    if (m.texture != texture) {
        D3DSURFACE_DESC desc{};
        m = {};
        m.texture = texture;
        m.usable = SUCCEEDED(IDirect3DTexture9_GetLevelDesc(texture, 0, &desc)) && desc.Format == D3DFMT_DXT1 && desc.Width == desc.Height &&
                   (desc.Width == 2048 || desc.Width == 1024) && desc.Pool == D3DPOOL_MANAGED;
        m.skipped = desc.Width == 1024 ? 1 : 0;
        if (!m.usable) {
            log_line("no marks: face.dds is %ux%u, pool %d", static_cast<unsigned>(desc.Width), static_cast<unsigned>(desc.Height), static_cast<int>(desc.Pool));
        }
    }
    if (!m.usable || m.step == g_now.marks) {
        return;
    }
    // Only the blocks that differ from the step before. They are sorted by size, all of one size are written at once.
    const size_t size = 8 + size_t{g_files.steps} * 8;
    const auto *block = g_files.marks.data() + 16;
    const auto old = static_cast<size_t>(m.step);
    const auto wanted = static_cast<size_t>(g_now.marks);
    D3DLOCKED_RECT rect{};
    int locked = -1;
    int changed = 0;
    for (uint32_t i = 0; i < g_files.blocks; ++i, block += size) {
        uint16_t head[3];
        std::memcpy(head, block, sizeof(head));
        if (head[0] < m.skipped || std::memcmp(block + 8 + old * 8, block + 8 + wanted * 8, 8) == 0) {
            continue;
        }
        const int level = head[0] - static_cast<int>(m.skipped);
        if (level != locked) {
            if (locked >= 0) {
                IDirect3DTexture9_UnlockRect(texture, static_cast<UINT>(locked));
            }
            locked = SUCCEEDED(IDirect3DTexture9_LockRect(texture, static_cast<UINT>(level), &rect, nullptr, 0)) ? level : -1;
            if (locked < 0) {
                m.usable = false;
                return;
            }
        }
        std::memcpy(static_cast<uint8_t *>(rect.pBits) + head[2] * static_cast<size_t>(rect.Pitch) + head[1] * size_t{8}, block + 8 + wanted * 8, 8);
        ++changed;
    }
    if (locked >= 0) {
        IDirect3DTexture9_UnlockRect(texture, static_cast<UINT>(locked));
    }
    log_line("marks: step %d -> %d, %d blocks", m.step, g_now.marks, changed);
    m.step = g_now.marks;
}

bool can_change() { return g_seen != 0 && GetTickCount() - g_seen < 500; }

int photo_expression() { return g_photo; }

void set_photo_expression(int expression) { g_photo = expression >= CALM && expression < EXPRESSION_COUNT ? expression : AUTO; }

}  // namespace face_expression
