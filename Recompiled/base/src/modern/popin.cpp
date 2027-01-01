// What appears in the city, and why (addresses of USM.exe):
//
// - A district is loaded late. Its buildings are drawn up to 167 m * DrawDistanceScale. If it gets ready inside of that
//   distance, all of it is there from one picture to the next. Here its parts are blended in (DistrictFade), and as long
//   as it is missing, the boxes of the simplified city stay in its place. The game hides them within 167 m whether the
//   district is loaded or not, which leaves a hole.
// - The boxes themselves vanish at 167 m in one step (0x00407F80), although they are larger than the building inside.
//   They are dissolved in round dots like those of the picture style instead (BoxFade). The same goes for the plain
//   stand-ins of large buildings, which the game keeps drawn over the real ones from 147 m on (0x00540250).
// - Some parts belong to a group with a distance of its own, 100 to 500 m (0x00565840): a hard limit that knows neither
//   LodScale nor a transition (GroupFade).
// - Only 9 districts in view are drawn at once (0x00547000), the others are left out (AllDistricts).
//
// The loading itself is in districts.cpp. The game blends parts by their distance anyway, through the last argument of
// render_region_mesh (0x00537390); all of the above uses that way.

#include "popin.h"

#include "districts.h"

#include "controller_ini.h"

#include "func_wrapper.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

extern "C" {
// Loading time per picture in seconds, 0.002 in the original
[[gnu::used]] float modern_popin_budget = 0.002f;
}

namespace popin {
bool g_boxes = false;
}

namespace {

constexpr size_t REGION_SIZE = 0x134;
constexpr uint32_t F_READY = 0x10;
constexpr uint32_t F_INTERIOR = 0x40100;
constexpr float BUDGET_ORIGINAL = 0.002f;
constexpr float BOX_DISTANCE_SQ = 27889.0f;  // 167 m, as in the original
constexpr int LEGO_BITS = 65 * 32;
constexpr int64_t INTERVAL = 5000;

struct config_t {
    float budget;         // seconds
    float district_fade;  // ms
    float group_fade;     // m
    bool all_districts;
    bool log;
    float radius;
    float lod_scale;
    bool far_ground;
};

struct district {
    uint8_t *region = nullptr;
    char name[33]{};
    bool used = false;      // a district of the city, not an interior
    bool loadable = false;  // the game may load it now, the same conditions as in 0x0054EC50
    bool ready = false;
    float low[3]{};
    float high[3]{};
    float distance = 0;
    float fade = 1;     // of its parts
    float box_out = 0;  // of the boxes inside, 1 = gone
    int64_t ready_time = 0;
    int64_t wanted_time = 0;   // in range, but missing
    int64_t visible_time = 0;  // the same and in view
    uint32_t groups[8]{};
    uint32_t groups_known[8]{};
};

config_t g_cfg{};
float g_lego_range = 0;

const void *g_owner = nullptr;
std::vector<district> g_districts;
std::vector<int> g_ready;  // indices
int64_t g_last_time = 0;
bool g_after_pause = true;
float g_eye[3]{};
float g_eye_before[3]{};
float g_group_factor = 1;
float g_far_factor = 1;  // ground beyond the draw distance

struct statistics {
    int frames, gap_frames, appeared, appeared_near, hard, lost, groups, hard_groups, over, over_most, entity_frames;
    int boxes_gap, boxes_dots, boxes_hard, lines;
    double budget;
};
statistics g_stat{};
int64_t g_stat_time = 0;
std::string g_text;

using build_t = void(__fastcall *)(void *, void *, void *, void *);
using group_t = bool(__cdecl *)(const uint8_t *, uint32_t, const float *);
using mesh_t = void(__fastcall *)(void *, void *, void *, float);

constexpr uint32_t BUILD_CALL = 0x0054B3FB;
constexpr uint32_t BUILD = 0x00547000;
constexpr uint32_t GROUP_CALL = 0x0053D01F;
constexpr uint32_t GROUP = 0x00565840;
constexpr uint32_t MESH_CALL = 0x0053D234;
constexpr uint32_t MESH = 0x00537390;

template <typename T>
T &field(uint8_t *object, size_t offset)
{
    return *reinterpret_cast<T *>(object + offset);
}

int64_t now_ms()
{
    static int64_t frequency = 0;
    LARGE_INTEGER t;
    if (frequency == 0) {
        QueryPerformanceFrequency(&t);
        frequency = t.QuadPart;
    }
    QueryPerformanceCounter(&t);
    return t.QuadPart / frequency * 1000 + t.QuadPart % frequency * 1000 / frequency;
}

[[gnu::format(printf, 1, 2)]] void add_line(const char *format, ...)
{
    char text[400];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    char head[40];
    std::snprintf(head, sizeof(head), "%10lu [PopIn] ", GetTickCount());
    g_text += head;
    g_text += text;
    g_text += '\n';
}

void write_lines()
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (g_text.empty()) {
        return;
    }
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fputs(g_text.c_str(), file);
        std::fclose(file);
    }
    g_text.clear();
}

float distance_to(const district &d, const float *point)
{
    const float x = std::max({d.low[0] - point[0], point[0] - d.high[0], 0.0f});
    const float z = std::max({d.low[2] - point[2], point[2] - d.high[2], 0.0f});
    return std::sqrt(x * x + z * z);
}

// The six planes of the current scene, as nglListAddMesh tests them
bool in_view(const district &d)
{
    const auto *scene = var<const uint8_t *>(0x00971F00);
    if (scene == nullptr) {
        return false;
    }
    const auto *plane = reinterpret_cast<const float *>(scene + 0x2AC);
    for (int i = 0; i < 6; ++i, plane += 4) {
        float best = -plane[3];
        for (int axis = 0; axis < 3; ++axis) {
            best += plane[axis] * (plane[axis] > 0 ? d.high[axis] : d.low[axis]);
        }
        if (best < 0) {
            return false;
        }
    }
    return true;
}

uint8_t *terrain()
{
    auto *world = var<uint8_t *>(0x0095C770);
    return world == nullptr ? nullptr : field<uint8_t *>(world, 0x1AC);
}

// Reads the bounds of all districts, again after every pause: the terrain may be a new one.
bool find_districts()
{
    auto *the_terrain = terrain();
    auto *first = var<uint8_t *>(0x0095C924);
    if (the_terrain == nullptr || first == nullptr) {
        g_owner = nullptr;
        g_districts.clear();
        g_ready.clear();
        return false;
    }
    if (g_owner == first && !g_after_pause) {
        return !g_districts.empty();
    }

    g_owner = first;
    g_ready.clear();
    g_districts.assign(static_cast<size_t>(std::clamp(var<int>(0x0095C920), 0, 256)), district{});
    for (size_t i = 0; i < g_districts.size(); ++i) {
        auto &d = g_districts[i];
        d.region = first + i * REGION_SIZE;
        auto *sector = field<void *>(d.region, 0x64);
        if (sector == nullptr || (field<uint32_t>(d.region, 0x50) & F_INTERIOR) != 0) {
            continue;
        }
        THISCALL(0x0052C580, sector, &d.low[0], &d.high[0]);
        auto **packs = field<uint8_t **>(d.region, 0x10C);
        if (packs != nullptr && packs != field<uint8_t **>(d.region, 0x110)) {
            std::memcpy(d.name, packs[0], sizeof(d.name) - 1);  // fixedstring<8>
        }
        d.used = true;
    }
    return !g_districts.empty();
}

// Small parts keep their own transparency and are drawn in full if they were not drawn in the picture before
// (0x0053A481). Marked as drawn but invisible, they come in on their own.
void hide_small_parts(uint8_t *region)
{
    auto *map = field<uint8_t *>(region, 0x9C);
    auto *drawn = field<uint32_t *>(region, 0xA0);
    if (map == nullptr || drawn == nullptr || drawn[0] != LEGO_BITS) {
        return;
    }
    auto *parts = field<uint8_t *>(map, 0x08);
    const int count = std::min<int>(field<uint16_t>(map, 0x14), LEGO_BITS);
    for (int i = 0; parts != nullptr && i < count; ++i) {
        parts[i * 0x20 + 1] = 0;
        drawn[1 + i / 32] |= 1u << (i % 32);
    }
}

void became_ready(district &d, int64_t now, bool visible)
{
    const bool near_enough = d.distance < g_cfg.radius;
    const bool blend = g_cfg.district_fade > 0 && !g_after_pause && near_enough;
    d.ready_time = now;
    d.fade = blend ? 0.0f : 1.0f;
    d.box_out = blend ? 0.0f : 1.0f;
    std::memset(d.groups_known, 0, sizeof(d.groups_known));
    if (blend) {
        hide_small_parts(d.region);
    }

    if (g_cfg.log && !g_after_pause) {
        ++g_stat.appeared;
        g_stat.appeared_near += near_enough && visible;
        g_stat.hard += near_enough && visible && !blend;
        add_line("district %.32s ready at %.0f m, %s, %s: %lld ms after it came within %.0f m, seen missing for %lld ms",
                 d.name, static_cast<double>(d.distance), visible ? "in view" : "not in view",
                 !near_enough ? "beyond the draw distance (ok)" : !visible ? "ok" : blend ? "blended in" : "POPPED",
                 static_cast<long long>(d.wanted_time != 0 ? now - d.wanted_time : 0),
                 static_cast<double>(g_cfg.radius + 60), static_cast<long long>(d.visible_time != 0 ? now - d.visible_time : 0));
    }
    d.wanted_time = d.visible_time = 0;
}

void was_removed(const district &d, bool visible)
{
    if (g_cfg.log && !g_after_pause && visible && d.distance < g_cfg.radius) {
        ++g_stat.lost;
        add_line("district %.32s removed at %.0f m, in view: POPPED, no slot left for it", d.name, static_cast<double>(d.distance));
    }
}

void write_summary(int64_t now)
{
    if (!g_cfg.log) {
        return;
    }
    if (g_stat_time == 0) {
        g_stat_time = now;
    }
    if (now - g_stat_time < INTERVAL || g_stat.frames == 0) {
        return;
    }

    int missing = 0;
    float nearest = 9999;
    for (const auto &d : g_districts) {
        if (d.used && d.loadable && !d.ready && d.distance < g_cfg.radius) {
            ++missing;
            nearest = std::min(nearest, d.distance);
        }
    }
    const auto &s = g_stat;
    add_line("5 s: districts ready %d (%d in view within %.0f m, %d popped), removed in view %d | missing now %d, nearest %.0f m, "
             "missing in view in %d%% of the pictures | groups switched %d, %d popped | boxes per picture: %d for missing districts, "
             "%d dissolving; popped %d | more than 9 districts in view in %d of %d pictures, most %d, %s | 380 figures and objects "
             "reached in %d | loading %.1f ms per picture allowed",
             s.appeared, s.appeared_near, static_cast<double>(g_cfg.radius), s.hard, s.lost, missing,
             static_cast<double>(missing != 0 ? nearest : 0.0f), s.gap_frames * 100 / s.frames, s.groups, s.hard_groups,
             s.boxes_gap / s.frames, s.boxes_dots / s.frames, s.boxes_hard, s.over, s.frames, 9 + s.over_most,
             g_cfg.all_districts ? "all drawn" : "rest left out", s.entity_frames, s.budget / s.frames * 1000);
    write_lines();
    g_stat = {};
    g_stat_time = now;
}

void update(int64_t now, float fade_time)
{
    g_ready.clear();

    float nearest_missing = 1e9f;
    bool gap = false;
    for (size_t i = 0; i < g_districts.size(); ++i) {
        auto &d = g_districts[i];
        if (!d.used) {
            continue;
        }

        d.distance = distance_to(d, g_eye);
        const auto flags = field<uint32_t>(d.region, 0x50);
        const bool ready = (flags & F_READY) != 0;
        d.loadable = (flags & 1) == 0 && ((flags >> 14) & 1) != 0 &&
                     field<uint8_t *>(d.region, 0x10C) != field<uint8_t *>(d.region, 0x110);
        const bool relevant = d.distance < g_cfg.radius + 60;
        const bool visible = (relevant && (!ready || !d.ready)) || (d.ready && !ready) ? in_view(d) : false;
        if (ready && !d.ready) {
            became_ready(d, now, visible);
        } else if (!ready && d.ready) {
            was_removed(d, visible);
        }
        d.ready = ready;

        if (ready) {
            if (d.box_out < 1) {
                const auto time = static_cast<float>(now - d.ready_time);
                d.fade = std::clamp(time / fade_time, 0.0f, 1.0f);
                d.box_out = std::clamp(time / fade_time - 1, 0.0f, 1.0f);  // after the real buildings
            }
            g_ready.push_back(static_cast<int>(i));
        } else if (relevant && d.loadable) {
            nearest_missing = std::min(nearest_missing, d.distance);
            if (d.wanted_time == 0) {
                d.wanted_time = now;
            }
            if (visible && d.distance < g_cfg.radius) {
                gap = true;
                if (d.visible_time == 0) {
                    d.visible_time = now;
                }
            }
        } else {
            d.wanted_time = d.visible_time = 0;
        }
    }

    if (g_cfg.budget > 0) {
        modern_popin_budget = nearest_missing < g_cfg.radius + 30 ? g_cfg.budget : BUDGET_ORIGINAL;
    }
    ++g_stat.frames;
    g_stat.gap_frames += gap;
    g_stat.budget += static_cast<double>(modern_popin_budget);
    if (const auto *entities = var<const uint32_t *>(0x0095C7B8); entities != nullptr) {
        g_stat.entity_frames += entities[0x1770 / 4] >= 380;
    }
    write_summary(now);
    g_after_pause = false;
}

// 0x00547000 wds_render_manager::build_render_data_regions
void __fastcall build_regions(void *self, void *, void *list, void *camera)
{
    modern_districts_extra_count = 0;
    reinterpret_cast<build_t>(BUILD)(self, nullptr, list, camera);

    const int extra = std::min(modern_districts_extra_count, DISTRICT_EXTRA_MAX);
    if (extra > 0) {
        ++g_stat.over;
        g_stat.over_most = std::max(g_stat.over_most, extra);
        for (int i = 0; g_cfg.all_districts && i < extra; ++i) {
            uint32_t entry[5]{reinterpret_cast<uint32_t>(modern_districts_extra[i])};
            using insert_t = void(__fastcall *)(void *, void *, void *);
            reinterpret_cast<insert_t>(0x00570190)(list, nullptr, entry);
        }
    }

    // The game has just brought the matrix of the camera up to date.
    if (auto *matrix = field<uint8_t *>(static_cast<uint8_t *>(camera), 0x14); matrix != nullptr) {
        std::memcpy(g_eye_before, g_eye, sizeof(g_eye));
        std::memcpy(g_eye, matrix + 0x30, sizeof(g_eye));
    }
    g_lego_range = std::min(var<float>(0x00921E2C), g_cfg.radius - 40);
    // Loading screens, films and pauses: whatever changed meanwhile was not seen to change.
    const int64_t now = now_ms();
    g_after_pause = g_after_pause || g_owner == nullptr || now - g_last_time > 300;
    g_last_time = now;
    if (find_districts()) {
        update(now, std::max(g_cfg.district_fade, 1.0f));
    }
}

const district *district_of(const uint8_t *region)
{
    const auto index = static_cast<size_t>(region - static_cast<const uint8_t *>(g_owner)) / REGION_SIZE;
    return g_owner != nullptr && index < g_districts.size() && g_districts[index].region == region ? &g_districts[index] : nullptr;
}

// 0x00565840: is a part near enough for its group? Called right before the part is drawn.
bool __cdecl check_group(const uint8_t *region, uint32_t number, const float *camera)
{
    const auto *d = district_of(region);
    g_group_factor = d != nullptr ? d->fade : 1.0f;
    g_far_factor = d != nullptr ? std::clamp((g_cfg.radius - d->distance) / 40, 0.0f, 1.0f) : 1.0f;
    const uint32_t group = number & 0xFF;
    if (group == 0) {
        return true;
    }
    if (g_cfg.group_fade <= 0 && !g_cfg.log) {
        return reinterpret_cast<group_t>(GROUP)(region, number, camera);
    }

    const float limit_sq = (*reinterpret_cast<const float *const *>(region + 0x44))[group];
    const float *center = *reinterpret_cast<const float *const *>(region + 0x48) + group * 4;
    const float x = camera[0] - center[0];
    const float z = camera[2] - center[2];
    const float distance_sq = x * x + z * z;
    bool visible = distance_sq < limit_sq;
    if (g_cfg.group_fade > 0) {
        const float limit = std::sqrt(limit_sq) * g_cfg.lod_scale;
        const float left = limit - std::sqrt(distance_sq);
        visible = left > 0;
        g_group_factor *= std::clamp(left / g_cfg.group_fade, 0.0f, 1.0f);
    }

    if (g_cfg.log && d != nullptr) {
        auto &entry = const_cast<district &>(*d);
        const uint32_t bit = 1u << (group % 32);
        auto &known = entry.groups_known[group / 32];
        auto &state = entry.groups[group / 32];
        if ((known & bit) != 0 && ((state & bit) != 0) != visible) {
            ++g_stat.groups;
            // A step that is larger than the width of the transition would jump as well.
            const float moved = std::hypot(g_eye[0] - g_eye_before[0], g_eye[2] - g_eye_before[2]);
            if (g_cfg.group_fade <= 0 || moved > g_cfg.group_fade) {
                ++g_stat.hard_groups;
                if (++g_stat.lines <= 10) {
                    add_line("group %u of district %.32s %s at %.0f m, limit %.0f m: POPPED if in view", static_cast<unsigned>(group),
                             d->name, visible ? "appeared" : "vanished", static_cast<double>(std::sqrt(distance_sq)),
                             static_cast<double>(std::sqrt(limit_sq)));
                }
            }
        }
        known |= bit;
        state = visible ? state | bit : state & ~bit;
    }
    return visible;
}

// 0x00537390 render_region_mesh
void __fastcall draw_part(void *self, void *, void *mesh, float fade)
{
    fade *= g_group_factor;
    if (g_cfg.far_ground && g_far_factor < 1) {
        // A district joins in at the draw distance: its ground further out must not appear in one step.
        const auto *sphere = reinterpret_cast<const float *>(static_cast<const uint8_t *>(mesh) + 0x20);
        const float x = sphere[0] - g_eye[0];
        const float z = sphere[2] - g_eye[2];
        const float reach = g_cfg.radius - 10 + sphere[4];
        if (x * x + z * z > reach * reach) {
            fade *= g_far_factor;
        }
    }
    if (fade > 0.004f) {
        reinterpret_cast<mesh_t>(MESH)(self, nullptr, mesh, fade);
    }
}

[[gnu::format(printf, 1, 2)]] void log_now(const char *format, ...)
{
    char text[300];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    add_line("%s", text);
    write_lines();
}

bool leads_to(uint32_t address, uint32_t target)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    uint32_t relative = 0;
    std::memcpy(&relative, code + 1, 4);
    return code[0] == 0xE8 && address + 5 + relative == target;
}

template <typename T>
bool holds(uint32_t address, T value)
{
    return std::memcmp(reinterpret_cast<const void *>(address), &value, sizeof(value)) == 0;
}

template <typename T>
void store(uint32_t address, T value)
{
    std::memcpy(reinterpret_cast<void *>(address), &value, sizeof(value));
}

}  // namespace

// mov dword ptr [esp + 4], 0.002 between a comparison and its jump: the flags have to survive.
[[gnu::naked, gnu::noipa]] static void set_budget()
{
    asm("push ecx\n\t"
        "mov ecx, dword ptr [_modern_popin_budget]\n\t"
        "mov dword ptr [esp + 12], ecx\n\t"
        "pop ecx\n\t"
        "ret");
}

namespace popin {

bool logging()
{
    return g_cfg.log;
}

static float opacity_within(const float *place, float distance_sq, float outer)
{
    if (distance_sq >= outer * outer) {
        return 1;
    }
    for (const int index : g_ready) {
        const auto &d = g_districts[static_cast<size_t>(index)];
        if (place[0] < d.low[0] || place[0] > d.high[0] || place[2] < d.low[2] || place[2] > d.high[2]) {
            continue;
        }
        const float by_distance = std::clamp((std::sqrt(distance_sq) - (outer - 50)) / 50, 0.0f, 1.0f);
        return std::max(by_distance, 1 - d.box_out);
    }
    return 1;
}

float box_opacity(const float *place, float distance_sq)
{
    // The small parts end at radius - 40, the walls at radius - 10.
    return opacity_within(place, distance_sq, g_cfg.radius - 40);
}

float part_opacity(const float *place, float distance)
{
    // Never nearer than in the original (147 m)
    return opacity_within(place, distance * distance, std::max(g_cfg.radius - 40, 197.0f));
}

void count_box(const float *place, float distance_sq, float opacity)
{
    if (g_boxes) {
        g_stat.boxes_gap += opacity >= 1 && distance_sq < BOX_DISTANCE_SQ;
        g_stat.boxes_dots += opacity > 0 && opacity < 1;
        return;
    }
    // The boxes are collected before update(): g_eye still belongs to the last picture.
    const float x = place[0] - g_eye[0];
    const float z = place[2] - g_eye[2];
    g_stat.boxes_hard += (x * x + z * z < BOX_DISTANCE_SQ) != (distance_sq < BOX_DISTANCE_SQ);
}

}  // namespace popin

void popin_patch(const popin_options &options)
{
    using namespace modern_ini;
    constexpr const char *S = "Render";
    g_cfg.radius = options.radius;
    g_cfg.lod_scale = options.lod_scale;
    g_cfg.far_ground = options.far_ground;
    g_cfg.budget = std::clamp(get_float(S, "StreamBudgetMs", 4), 0.0f, 12.0f) / 1000;
    g_cfg.district_fade = std::clamp(get_float(S, "DistrictFade", 0.4f), 0.0f, 3.0f) * 1000;
    g_cfg.group_fade = std::clamp(get_float(S, "GroupFade", 20), 0.0f, 60.0f);
    g_cfg.all_districts = get_int(S, "AllDistricts", 1) != 0;
    g_cfg.log = get_int(S, "LogPopIn", 0) != 0;
    const bool boxes = options.boxes && get_int(S, "BoxFade", 1) != 0;

    if (g_cfg.budget <= 0 && g_cfg.district_fade <= 0 && g_cfg.group_fade <= 0 && !g_cfg.all_districts && !boxes && !g_cfg.log) {
        return;
    }
    if (!leads_to(BUILD_CALL, BUILD) || !leads_to(GROUP_CALL, GROUP) || !leads_to(MESH_CALL, MESH) ||
        !holds<uint32_t>(0x0053A295, 0x00921E2C) || !holds<uint32_t>(0x0053A29C, 0x00921E2C)) {
        log_now("unexpected code, everything stays as it was");
        return;
    }

    REDIRECT(BUILD_CALL, build_regions);
    if (g_cfg.district_fade > 0 || g_cfg.group_fade > 0 || g_cfg.log) {
        REDIRECT(GROUP_CALL, check_group);
        REDIRECT(MESH_CALL, draw_part);
    }
    if (g_cfg.district_fade > 0) {
        g_lego_range = g_cfg.radius - 40;
        store(0x0053A295, reinterpret_cast<uint32_t>(&g_lego_range));
        store(0x0053A29C, reinterpret_cast<uint32_t>(&g_lego_range));
    }

    constexpr uint8_t BUDGET[] = {0xC7, 0x44, 0x24, 0x04, 0x6F, 0x12, 0x03, 0x3B};
    if (g_cfg.budget > 0) {
        if (bytes_match(0x00558D3F, BUDGET, sizeof(BUDGET))) {
            std::memset(reinterpret_cast<void *>(0x00558D3F), 0x90, sizeof(BUDGET));
            REDIRECT(0x00558D3F, set_budget);
        } else {
            g_cfg.budget = 0;
            log_now("StreamBudgetMs: unexpected code, skipped");
        }
    }

    // The first test of the distance (147 m) is dropped, city_boxes.cpp decides.
    constexpr uint8_t NEAR_BOX[] = {0xD8, 0x1D, 0xE8, 0x99, 0x88, 0x00};
    static float s_nothing = -1;
    if (boxes && bytes_match(0x00535549, NEAR_BOX, sizeof(NEAR_BOX))) {
        store(0x0053554B, reinterpret_cast<uint32_t>(&s_nothing));
        popin::g_boxes = true;
    }

    if (g_cfg.log) {
        log_now("on: draw distance %.0f m, loading up to %.1f ms, district fade %.0f ms, group fade %.0f m x %.1f, boxes %s, all districts %s",
                static_cast<double>(g_cfg.radius), static_cast<double>(g_cfg.budget) * 1000, static_cast<double>(g_cfg.district_fade),
                static_cast<double>(g_cfg.group_fade), static_cast<double>(g_cfg.lod_scale), popin::g_boxes ? "dissolve" : "original",
                g_cfg.all_districts ? "yes" : "no");
    }
}
