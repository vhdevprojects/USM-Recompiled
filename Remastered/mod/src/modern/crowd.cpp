#include "crowd.h"

#include "controller_ini.h"
#include "entity_handle_manager.h"
#include "far_traffic.h"
#include "travel.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <vector>

// The game keeps two lists of reusable figures, 10 pedestrians and 30 cars. Everything that leaves a circle around the
// camera is taken out of the world and comes back on another lane inside of it. This module makes the lists longer and
// the circles wider. All limits are written again whenever a mission starts or ends, so that missions and races keep the
// traffic they were made for.
// Counts figures refused by the full list of a lane, for the log
extern "C" uint32_t usm_lane_refused;
uint32_t usm_lane_refused = 0;

namespace {

// Original values
constexpr int PEDS_ORIGINAL = 10;
constexpr int CARS_ORIGINAL = 30;
constexpr float CARS_VISIBLE_ORIGINAL = 15.0f;
constexpr float PED_RADIUS_ORIGINAL = 50.0f;
constexpr float CAR_RADIUS_ORIGINAL = 90.0f;
constexpr float CAR_MIN_ORIGINAL = 40.0f;
constexpr float CAR_NEAR = 10.0f;

constexpr int PEDS_LIMIT = 80;
constexpr int CARS_LIMIT = 120;
const int &ENTITY_SLOTS = MAX_ENTITIES;  // larger with more districts

struct config_t {
    bool enabled;
    float ped_scale;
    float car_scale;
    float ped_radius;
    float car_radius;
    int max_peds;
    int max_cars;
    bool neighbours;
    bool in_missions;
    int min_free_entities;
    int min_free_mb;
    bool log;
} g_cfg{};

int g_ped_goal = PEDS_ORIGINAL;  // length of the lists
int g_car_goal = CARS_ORIGINAL;
bool g_peds_ready = false;  // the hooks of each part are in place
bool g_cars_ready = false;

// Operands of the game's instructions point here
float g_ped_far_sq = 3025.0f;     // 0x006C2F3E: always taken out of the world
float g_ped_behind_sq = 400.0f;   // 0x006C2F69: taken out behind the camera
float g_car_total = 30.0f;        // 0x006D976E, 0x006D97A3, 0x006D81DA
float g_car_visible = 15.0f;      // 0x006D97BE
float g_car_min_goal = 40.0f;     // 0x006D7FBF: the least distance of a new car in view grows up to this value
float g_car_appear = 90.0f;       // 0x006C9A68, 0x006C9A74, 0x006C9DD7: new cars stand on this circle
int g_recycle_seen = 0;           // 0x006D819C: below 8 cars in view the others are taken out, one per frame

// ---------------------------------------------------------------------------------------------

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Crowd] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

template <typename T>
T &field(void *object, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

template <typename Result, typename... Args>
Result this_call(uint32_t address, void *self, Args... args)
{
    using func_t = Result(__fastcall *)(void *, void *, Args...);
    return reinterpret_cast<func_t>(address)(self, nullptr, args...);
}

template <typename Result, typename... Args>
Result virtual_call(void *self, size_t offset, Args... args)
{
    return this_call<Result>(field<uint32_t>(field<void *>(self, 0), offset), self, args...);
}

bool leads_to(uint32_t address, uint32_t original)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    int32_t rel = 0;
    std::memcpy(&rel, code + 1, 4);
    return code[0] == 0xE8 && address + 5 + static_cast<uint32_t>(rel) == original;
}

struct operand_t {
    uint32_t address;  // of the four bytes
    uint32_t original;
};

bool operands_match(std::initializer_list<operand_t> operands)
{
    for (const auto &operand : operands) {
        if (std::memcmp(reinterpret_cast<const void *>(operand.address), &operand.original, 4) != 0) {
            log_line("0x%08X: unexpected bytes", static_cast<unsigned>(operand.address));
            return false;
        }
    }
    return true;
}

void write_operand(uint32_t address, const void *value)
{
    const auto number = reinterpret_cast<uint32_t>(value);
    std::memcpy(reinterpret_cast<void *>(address), &number, 4);
}

// ---------------------------------------------------------------------------------------------
// Access to the game

uint8_t *world()
{
    return var<uint8_t *>(0x0095C770);
}

void *camera()
{
    void *game = var<void *>(0x009682E0);
    return game == nullptr ? nullptr : this_call<void *>(0x00514A50, game, 0);
}

// Matrix of an entity: +0x20 forward, +0x30 position
const float *placement(void *entity)
{
    if ((field<uint32_t>(entity, 8) >> 28) & 1) {
        this_call<void>(0x004DB590, entity, 1);
    }
    return field<const float *>(entity, 0x14);
}

struct list_t {
    void **begin;
    void **end;

    [[nodiscard]] int size() const
    {
        return begin == nullptr ? 0 : static_cast<int>(end - begin);
    }
};

list_t peds()
{
    return {var<void **>(0x0096D274), var<void **>(0x0096D278)};
}

list_t cars()
{
    return {var<void **>(0x0096D2AC), var<void **>(0x0096D2B0)};
}

void *actor_of(void *spawner)
{
    return virtual_call<void *>(spawner, 0xC);
}

bool is_free(void *spawner)
{
    return field<bool>(spawner, 5);
}

bool mission_active()
{
    // mission_manager +0x3C: script waiting for its pack, +0x40: running script
    void *manager = var<void *>(0x00968518);
    return manager != nullptr && (field<void *>(manager, 0x3C) != nullptr || field<void *>(manager, 0x40) != nullptr);
}

int used_entities()
{
    struct slot_t {
        void *entity;
        uint32_t id;
    };
    const auto *slots = var<const slot_t *>(0x0095A0D0);
    if (slots == nullptr) {
        return ENTITY_SLOTS;
    }
    return static_cast<int>(
        std::count_if(slots, slots + ENTITY_SLOTS, [](const slot_t &slot) { return slot.entity != nullptr; }));
}

int free_megabytes()
{
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    return GlobalMemoryStatusEx(&status) ? static_cast<int>(status.ullAvailVirtual >> 20) : 0;
}

// ---------------------------------------------------------------------------------------------
// Figures of a lane: the game has 64 of these records for all lanes with somebody on them. If they run out, further
// figures are not registered and nobody gives way to them.

struct lane_record {
    uint16_t count;
    uint32_t figures[20];
    void *lane;
    uint16_t used;
};
static_assert(sizeof(lane_record) == 0x5C);

constexpr int LANE_RECORDS_ORIGINAL = 64;
constexpr int LANE_RECORDS = 256;
constexpr uint32_t LANE_RECORDS_ADDRESS = 0x00968690;

lane_record g_lane_records[LANE_RECORDS]{};
bool g_lanes_moved = false;

bool move_lane_records()
{
    constexpr uint32_t BASE = LANE_RECORDS_ADDRESS;
    constexpr uint32_t LANE = BASE + 0x54;
    constexpr uint32_t USED = BASE + 0x58;
    constexpr uint32_t USED_END = USED + LANE_RECORDS_ORIGINAL * sizeof(lane_record);

    struct place_t {
        uint32_t instruction;
        uint32_t value;
    };
    static constexpr place_t PLACES[] = {
        {0x005BFBC2, USED}, {0x005BFBD1, USED_END}, {0x005BFBE7, USED}, {0x005BFBF2, BASE}, {0x005BFBFB, LANE},
        {0x005BFC19, BASE}, {0x005BFC20, USED},     {0x005BFC27, LANE}, {0x005BFC37, BASE}, {0x005BFDDF, BASE},
        {0x005BFDFF, BASE}, {0x005BFE23, BASE},     {0x005BFE45, BASE}, {0x005BFEAF, BASE}, {0x005C1A9F, BASE},
        {0x005C1ABF, BASE}, {0x005C1AE2, BASE},     {0x005C1B04, BASE}, {0x005C8292, BASE}, {0x005C82B4, BASE},
        {0x005C82DF, BASE}, {0x005C8333, BASE},     {0x005C8354, BASE}, {0x005C835D, USED}, {0x005C8366, LANE},
        {0x005C94FF, BASE}, {0x005C9553, BASE},     {0x005C9574, BASE}, {0x005C957D, USED}, {0x005C9586, LANE},
        {0x005CC97F, BASE}, {0x005CCAC4, BASE},     {0x005CCC1F, BASE}, {0x005CCCB8, BASE}, {0x005CCD7F, BASE},
        {0x005CCDEB, BASE}, {0x005CCF53, BASE},     {0x005CCF82, BASE}, {0x005CCFD2, BASE}, {0x005CDDBE, BASE},
        {0x005CE25F, BASE}, {0x005D37A8, BASE},     {0x005D39DF, BASE}, {0x005D3A00, BASE}, {0x005D3C45, BASE},
        {0x005D42AC, BASE}, {0x005D5EEF, BASE},     {0x005E45D0, BASE},
    };

    // The address stands 1 to 3 bytes behind the start of the instruction.
    uint8_t *operands[std::size(PLACES)]{};
    for (size_t i = 0; i < std::size(PLACES); ++i) {
        for (int offset = 1; offset <= 3 && operands[i] == nullptr; ++offset) {
            auto *candidate = reinterpret_cast<uint8_t *>(PLACES[i].instruction + offset);
            if (std::memcmp(candidate, &PLACES[i].value, 4) == 0) {
                operands[i] = candidate;
            }
        }
        if (operands[i] == nullptr) {
            log_line("0x%08X: unexpected bytes, lane records stay", static_cast<unsigned>(PLACES[i].instruction));
            return false;
        }
    }

    const auto base = reinterpret_cast<uint32_t>(g_lane_records);
    for (size_t i = 0; i < std::size(PLACES); ++i) {
        const uint32_t value = PLACES[i].value == USED_END ? base + (USED - BASE) + sizeof(g_lane_records)
                                                           : base + (PLACES[i].value - BASE);
        std::memcpy(operands[i], &value, 4);
    }
    return true;
}

int used_lane_records()
{
    const auto *records = g_lanes_moved ? g_lane_records : reinterpret_cast<lane_record *>(LANE_RECORDS_ADDRESS);
    const int count = g_lanes_moved ? LANE_RECORDS : LANE_RECORDS_ORIGINAL;
    return static_cast<int>(
        std::count_if(records, records + count, [](const lane_record &record) { return record.used != 0; }));
}

// ---------------------------------------------------------------------------------------------
// Limits

struct limits_t {
    int peds;
    int cars;
    float cars_visible;
    float ped_radius;
    float car_radius;
    float car_min;
};

bool g_full = false;  // more figures than the original at the moment
bool g_was_full = false;
int g_near_frames = 0;  // after a jump of the camera new figures may appear nearby
bool g_covered = false;  // the fast travel hides the picture, figures may appear everywhere

// Why figures did not appear, since the last line of the protocol
struct rejects_t {
    int spawned = 0;
    int no_lane = 0;
    int lane_full = 0;
    int too_far = 0;
    int in_view = 0;    // too close in the picture
    int too_close = 0;  // beside or behind the camera
    int blocked = 0;    // place of a mission or a script
    int spacing = 0;
    int no_figure = 0;
    int by_game = 0;    // pedestrians the original search placed
    int second = 0;     // cars found by the search behind the camera
    int budget = 0;     // cars that wait for the next frame
};

rejects_t g_ped_rejects;
rejects_t g_car_rejects;

limits_t limits()
{
    if (!g_full) {
        return {PEDS_ORIGINAL,
                CARS_ORIGINAL,
                CARS_VISIBLE_ORIGINAL,
                PED_RADIUS_ORIGINAL,
                CAR_RADIUS_ORIGINAL,
                CAR_MIN_ORIGINAL};
    }

    // From the original 40 m of 90 m to 75 m of 120 m: the ring in which cars in view appear keeps a width of 45 m.
    const float car_min = std::max(CAR_MIN_ORIGINAL, g_cfg.car_radius - 45.0f);
    return {g_ped_goal,
            g_car_goal,
            CARS_VISIBLE_ORIGINAL * static_cast<float>(g_car_goal) / static_cast<float>(CARS_ORIGINAL),
            g_cfg.ped_radius,
            g_cfg.car_radius,
            car_min};
}

void write_limits()
{
    const auto now = limits();

    if (g_cars_ready) {
        g_car_total = static_cast<float>(now.cars);
        g_car_visible = now.cars_visible;
        var<float>(0x00937FA8) = now.car_radius;
        if (g_full) {
            // In the original the least distance never grows: the counter that starts it is always 0 at that place.
            g_car_min_goal = g_near_frames > 0 ? CAR_NEAR : now.car_min;
            var<float>(0x00937FA4) = g_car_min_goal;
            // Smaller than the circle where cars leave, otherwise those driving away vanish at once
            g_car_appear = std::max(CAR_RADIUS_ORIGINAL, now.car_radius - 12.0f);
            // Cars per frame, counted from here up to 1
            var<int>(0x0096C9F4) = g_near_frames > 0 ? -9 : -1;
        } else {
            g_car_min_goal = CAR_MIN_ORIGINAL;
            g_car_appear = CAR_RADIUS_ORIGINAL;
            if (g_was_full) {
                var<float>(0x00937FA4) = CAR_NEAR;
            }
        }
        g_was_full = g_full;
        if (far_traffic::cars_on()) {
            // All of them come from the drawn traffic, wherever it is.
            g_car_visible = g_car_total;
        }
    }

    if (g_peds_ready) {
        const bool wide = now.ped_radius > PED_RADIUS_ORIGINAL;
        const float radius = now.ped_radius;
        g_ped_far_sq = wide ? (radius * 1.1f) * (radius * 1.1f) : 3025.0f;
        g_ped_behind_sq = wide ? (radius * 0.75f) * (radius * 0.75f) : 400.0f;
        if (far_traffic::peds_on()) {
            // Closer they would become real again at once.
            g_ped_behind_sq = g_ped_far_sq;
        }

        // Ring in front of the camera, distance beside it, and the cone in which nobody may appear at all
        const bool nearby = g_near_frames > 0;
        var<float>(0x00937220) = radius;
        var<float>(0x00937218) = nearby ? 8.0f : (wide ? radius - 12.0f : 40.0f);
        var<float>(0x00937204) = nearby ? 8.0f : (wide ? radius * 0.55f : 25.0f);
        var<float>(0x00938214) = nearby ? 5.0f : (wide ? radius - 15.0f : 35.0f);
        var<float>(0x00938210) = wide ? 0.5f : 0.65f;
    }
}

// ---------------------------------------------------------------------------------------------
// Longer lists

bool g_creation_failed = false;

bool room_for_more()
{
    return used_entities() + g_cfg.min_free_entities <= ENTITY_SLOTS && free_megabytes() >= g_cfg.min_free_mb;
}

// One turn of the loop in 0x006D1960
void add_ped(int id)
{
    constexpr uint32_t SIZE = 0x4C;
    void *spawner = reinterpret_cast<uint32_t(__cdecl *)()>(0x00439820)() >= SIZE
                        ? reinterpret_cast<void *(__cdecl *)(uint32_t, int)>(0x0059F750)(SIZE, 0)
                        : reinterpret_cast<void *(__cdecl *)(uint32_t)>(0x00822046)(SIZE);
    if (spawner == nullptr) {
        g_creation_failed = true;
        return;
    }

    this_call<void *>(0x006D1910, spawner, id);
    var<void *>(0x0096C9BC) = spawner;
    void *actor = this_call<void *>(0x006C30A0, spawner);
    var<void *>(0x0096C9BC) = nullptr;
    if (actor == nullptr) {
        // Not worth taking apart: this happens once at most.
        log_line("no figure for pedestrian %d, the list stays as it is", id);
        g_creation_failed = true;
        return;
    }

    virtual_call<void>(spawner, 0x1C, field<uint32_t>(actor, 0x1C));
    this_call<void>(0x006DBB80,
                    reinterpret_cast<void *>(0x0096D270),
                    var<void **>(0x0096D278),
                    1,
                    static_cast<const void *>(&spawner));
}

void grow_lists()
{
    const int frame = field<int>(world(), 0x164);
    if (!g_full || g_creation_failed || frame % 3 != 0) {
        return;
    }

    // Both only after the game made its own ones
    const bool want_ped =
        g_peds_ready && var<bool>(0x0096C9B8) && peds().size() >= PEDS_ORIGINAL && peds().size() < g_ped_goal;
    const bool want_car =
        g_cars_ready && var<bool>(0x0096C9E8) && cars().size() >= CARS_ORIGINAL && cars().size() < g_car_goal;
    if (!(want_ped || want_car)) {
        return;
    }

    static bool full_up = false;
    static DWORD last_check = 0;
    if (full_up && GetTickCount() - last_check < 5000) {
        return;
    }
    full_up = !room_for_more();
    if (full_up) {
        last_check = GetTickCount();
        if (g_cfg.log) {
            log_line("no room: %d entities, %d MB free", used_entities(), free_megabytes());
        }
        return;
    }

    if (want_car && (!want_ped || frame % 2 == 0)) {
        const int before = cars().size();
        // The number decides about the model: 0..29 is the original mix
        reinterpret_cast<void(__cdecl *)(int)>(0x006CCE80)(before % CARS_ORIGINAL);
        if (cars().size() == before) {
            log_line("no figure for car %d, the list stays as it is", before);
            g_creation_failed = true;
        }
    } else {
        add_ped(peds().size());
    }
}

// ---------------------------------------------------------------------------------------------
// Lanes of the districts

void *g_pending[PEDS_LIMIT + CARS_LIMIT + 64]{};
int g_pending_count = 0;

struct lane_info {
    void *graph;
    void *lane;
    uint32_t rank;
    uint32_t flags;
};

void forget_spawn_lanes()
{
    if (auto *lanes = var<void *>(0x0096C9B0); lanes != nullptr) {
        field<lane_info *>(lanes, 8) = field<lane_info *>(lanes, 4);
    }
    var<void *>(0x0096C9B4) = nullptr;
    // Position of the camera at the last search (matrix at 0x00938140): search again
    var<float>(0x00938170) = 1.0e6f;
}

bool has_lane(void *graph, void *lane)
{
    if (lane == nullptr) {
        return false;
    }
    for (const size_t offset : {0u, 8u, 0x10u}) {
        auto *lanes = field<void **>(graph, offset);
        const int count = field<int>(graph, offset + 4);
        if (lanes != nullptr && count > 0 && std::find(lanes, lanes + count, lane) != lanes + count) {
            return true;
        }
    }
    return false;
}

void leave_lane(void *&lane, uint32_t handle, bool car)
{
    this_call<void>(0x005C8320, lane, handle);
    if (car) {
        this_call<void>(0x005BFEA0, lane);
    }
    lane = nullptr;
}

void remember(void *spawner)
{
    if (g_pending_count < static_cast<int>(std::size(g_pending))) {
        g_pending[g_pending_count++] = spawner;
    }
}

// A district is unloaded. The original leaves figures on lanes that no longer exist and only checks later whether the
// memory still looks like a lane.
void leave_graph(void *graph)
{
    const auto the_peds = peds();
    for (void **it = the_peds.begin; it != the_peds.end; ++it) {
        void *ped = *it;
        void *actor = ped == nullptr ? nullptr : actor_of(ped);
        if (actor == nullptr) {
            continue;
        }

        auto &lane = field<void *>(ped, 0x10);
        auto &previous = field<void *>(ped, 0x14);
        bool affected = false;
        void *home = this_call<void *>(0x004C0760, actor);
        const bool at_home = home != nullptr && field<void *>(home, 0x100) == graph;
        if (field<void *>(ped, 0x18) != nullptr && (at_home || has_lane(graph, lane))) {
            this_call<void>(0x006C70C0, ped);  // leaves the crossing
            affected = true;
        }
        if (has_lane(graph, lane)) {
            leave_lane(lane, field<uint32_t>(ped, 0x3C), false);
            affected = true;
        }
        if (has_lane(graph, previous)) {
            previous = nullptr;
        }
        if (affected && !is_free(ped)) {
            remember(ped);
        }
    }

    const auto the_cars = cars();
    for (void **it = the_cars.begin; it != the_cars.end; ++it) {
        void *car = *it;
        void *actor = car == nullptr ? nullptr : actor_of(car);
        if (actor == nullptr) {
            continue;
        }

        bool affected = false;
        for (const size_t offset : {0x13Cu, 0x140u}) {
            auto &lane = field<void *>(car, offset);
            if (has_lane(graph, lane)) {
                leave_lane(lane, field<uint32_t>(actor, 0x1C), true);
                affected = true;
            }
        }
        if (affected && !is_free(car)) {
            remember(car);
        }
    }
}

void __fastcall release_district_graph(void *graph, void *)
{
    far_traffic::graph_released(graph);
    leave_graph(graph);
    forget_spawn_lanes();
    // The search for lanes keeps the roads next to the camera and clears a mark in them when it starts again.
    this_call<void>(0x005C99F0, reinterpret_cast<void *>(0x009371AC));
    this_call<void>(0x005D5CB0, graph);
}

void take_out_pending()
{
    const auto listed = [](const list_t &list, void *spawner) {
        return list.size() > 0 && std::find(list.begin, list.end, spawner) != list.end;
    };

    for (int i = 0; i < g_pending_count; ++i) {
        void *spawner = g_pending[i];
        // +4: may be taken out. Missions clear it for their own figures.
        if ((listed(peds(), spawner) || listed(cars(), spawner)) && !is_free(spawner) && field<bool>(spawner, 4) &&
            actor_of(spawner) != nullptr) {
            virtual_call<void>(spawner, 4);
        }
    }
    g_pending_count = 0;
}

// Lane: +0 nodes, +4 road, +0xC number of nodes, +0x10 lane record. Road: +4 and +0xC numbers of lanes, +0x10 lanes.
// Graph: +0x18 crossings (array, number), a crossing begins with its four roads.
struct lane_nodes {
    const float *points;
    int count;
};

lane_nodes nodes_of(void *lane)
{
    return {field<const float *>(lane, 0), field<uint16_t>(lane, 0xC)};
}

bool lane_valid(void *lane, void *graph)
{
    return this_call<uint8_t>(0x005C8380, lane, graph) != 0;
}

bool road_within(void *road, const float *eye, float radius)
{
    auto **lanes = field<void **>(road, 0x10);
    if (lanes == nullptr || field<int>(road, 4) + field<int>(road, 0xC) <= 0 || lanes[0] == nullptr) {
        return false;
    }
    const auto nodes = nodes_of(lanes[0]);
    for (int i = 0; nodes.points != nullptr && i + 1 < nodes.count; ++i) {
        const float *a = nodes.points + i * 3;
        const float x = a[3] - a[0];
        const float z = a[5] - a[2];
        const float length_sq = std::max(x * x + z * z, 0.01f);
        const float t = std::clamp(((eye[0] - a[0]) * x + (eye[2] - a[2]) * z) / length_sq, 0.0f, 1.0f);
        const float dx = a[0] + x * t - eye[0];
        const float dz = a[2] + z * t - eye[2];
        if (dx * dx + dz * dz < radius * radius) {
            return true;
        }
    }
    return false;
}

// The search of the original only takes the roads of the two nearest crossings in front of the camera, about 25 lanes.
// This adds all other roads within the circle.
void collect_roads(void *graph, void *view, void *lanes, float least, float most)
{
    static std::vector<void *> known;
    known.clear();
    for (auto *it = field<lane_info *>(lanes, 4), *end = field<lane_info *>(lanes, 8); it != end; ++it) {
        if (it->lane != nullptr) {
            known.push_back(field<void *>(it->lane, 4));
        }
    }

    void *crossings = field<void *>(graph, 0x18);
    auto **list = crossings == nullptr ? nullptr : field<void **>(crossings, 0);
    const int count = list == nullptr ? 0 : std::min(field<int>(crossings, 4), 1024);
    const float *eye = placement(view) + 12;
    for (int i = 0; i < count; ++i) {
        for (int side = 0; list[i] != nullptr && side < 4; ++side) {
            void *road = field<void *>(list[i], static_cast<size_t>(side) * 4);
            if (road == nullptr || std::find(known.begin(), known.end(), road) != known.end()) {
                continue;
            }
            known.push_back(road);
            if (road_within(road, eye, most + 5.0f)) {
                this_call<void>(0x005DE110, road, graph, view, least, most, lanes, 2 + i);
            }
        }
    }
}

constexpr size_t REGIONS = 0x0;  // of the terrain
constexpr size_t REGIONS_TOTAL = 0xC;

// 0x005DEBB0 collects the lanes of one district around the camera. Behind the border of the district the streets stay
// empty, which shows with a wider circle.
void __fastcall collect_lanes(void *graph, void *, void *view, void *lanes, float least, float most)
{
    const auto collect = [&](void *which) {
        this_call<void>(0x005DEBB0, which, view, lanes, least, most);
        if (g_full) {
            collect_roads(which, view, lanes, least, most);
        }
    };
    collect(graph);

    void *terrain = field<void *>(world(), 0x1AC);
    if (!g_full || !g_cfg.neighbours || terrain == nullptr || field<void *>(terrain, 0x6C) != nullptr) {
        return;
    }

    void *home = this_call<void *>(0x004C0760, view);
    if (home == nullptr) {
        return;
    }
    const auto *it = field<const uint16_t *>(home, 0x6C);
    const auto *end = field<const uint16_t *>(home, 0x70);
    if (it == nullptr || end - it > 64) {
        return;
    }
    auto **regions = field<void **>(terrain, REGIONS);
    const int total = field<int>(terrain, REGIONS_TOTAL);
    for (; it != end; ++it) {
        void *region = regions == nullptr || *it >= total ? nullptr : regions[*it];
        if (region == nullptr || (field<uint32_t>(region, 0x50) & 0x40110) != 0x10) {
            continue;
        }
        void *other = field<void *>(region, 0x100);
        if (other != nullptr && other != graph && field<void *>(other, 0) != nullptr &&
            field<void *>(other, 0x18) != nullptr) {
            collect(other);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// New figures

uint32_t random_number()
{
    static uint32_t state = GetTickCount() | 1;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

float random_share()
{
    return static_cast<float>(random_number() & 0xFFFF) / 65536.0f;
}

struct sight_t {
    float distance;  // flat
    float cosine;    // to the direction of the camera
};

sight_t sight_of(const float *eye, const float *point)
{
    const float x = point[0] - eye[12];
    const float y = point[1] - eye[13];
    const float z = point[2] - eye[14];
    const float length = std::max(std::sqrt(x * x + y * y + z * z), 0.01f);
    return {std::sqrt(x * x + z * z), (x * eye[8] + y * eye[9] + z * eye[10]) / length};
}

constexpr float SEEN = 0.35f;  // cosine, wider than the picture of a wide screen

// 0x005CCFB0 only places pedestrians on a narrow ring in front of the camera. This one uses the whole circle: at the
// edge in the picture, closer beside and behind it.
void place_pedestrians(void *view)
{
    const auto *lanes = var<void *>(0x0096C9B0);
    const auto *first = lanes == nullptr ? nullptr : field<lane_info *>(const_cast<void *>(lanes), 4);
    const auto count =
        first == nullptr ? 0 : static_cast<uint32_t>(field<lane_info *>(const_cast<void *>(lanes), 8) - first);
    if (count == 0) {
        ++g_ped_rejects.no_lane;
        return;
    }

    const float *eye = placement(view);
    const float radius = limits().ped_radius;
    const float edge = radius - 12.0f;
    const bool jumped = g_near_frames > 0;
    const float least_seen = g_covered ? 6.0f : (jumped ? 25.0f : edge);
    const float least_unseen = jumped ? 6.0f : 25.0f;
    const int goal = reinterpret_cast<int(__cdecl *)()>(0x006C2E60)();

    int room = std::min(goal - var<int>(0x0096C9CC), jumped ? 12 : 2);
    for (int attempt = jumped ? 200 : 24; attempt > 0 && room > 0; --attempt) {
        const auto &info = first[random_number() % count];
        void *lane = info.lane;
        if (lane == nullptr || !lane_valid(lane, info.graph) || this_call<int>(0x005C0190, lane) != 1) {
            ++g_ped_rejects.no_lane;
            continue;
        }

        const auto nodes = nodes_of(lane);
        if (nodes.count < 2) {
            ++g_ped_rejects.no_lane;
            continue;
        }
        const auto record = field<int16_t>(lane, 0x10);
        const auto *records = g_lanes_moved ? g_lane_records : reinterpret_cast<lane_record *>(LANE_RECORDS_ADDRESS);
        if (record >= 0 && records[record].count >= 12) {
            ++g_ped_rejects.lane_full;
            continue;
        }

        const float *a = nodes.points + (random_number() % static_cast<uint32_t>(nodes.count - 1)) * 3;
        const float x = a[3] - a[0];
        const float z = a[5] - a[2];
        const float length = std::sqrt(x * x + z * z);
        if (length < 6.0f) {
            ++g_ped_rejects.no_lane;
            continue;
        }
        const float along = 3.0f + random_share() * (length - 6.0f);
        const float share = along / length;
        const float side = (random_number() & 1) != 0 ? 0.3f : -0.3f;
        const float point[3]{
            a[0] + x * share + z / length * side, a[1] + (a[4] - a[1]) * share, a[2] + z * share - x / length * side};

        const auto sight = sight_of(eye, point);
        if (sight.distance > radius - 2.0f) {
            ++g_ped_rejects.too_far;
            continue;
        }
        const bool seen = sight.cosine > SEEN;
        if (sight.distance < (seen ? least_seen : least_unseen)) {
            ++(seen ? g_ped_rejects.in_view : g_ped_rejects.too_close);
            continue;
        }
        if (reinterpret_cast<uint8_t(__cdecl *)(const float *, int)>(0x006C49B0)(point, 3) != 0) {
            ++g_ped_rejects.blocked;
            continue;
        }

        const auto list = peds();
        const bool crowded = std::any_of(list.begin, list.end, [&](void *other) {
            void *actor = other == nullptr || is_free(other) ? nullptr : actor_of(other);
            if (actor == nullptr) {
                return false;
            }
            const float *place = placement(actor) + 12;
            const float dx = place[0] - point[0];
            const float dz = place[2] - point[2];
            return dx * dx + dz * dz < 16.0f;
        });
        if (crowded) {
            ++g_ped_rejects.spacing;
            continue;
        }

        void *ped = reinterpret_cast<void *(__cdecl *)()>(0x006CAEB0)();
        if (ped == nullptr) {
            ++g_ped_rejects.no_figure;
            return;
        }
        // Same arguments as in 0x005CE202: position, direction to the first node, lane, any segment
        virtual_call<void>(
            ped, 0, point[0], point[1], point[2], -x / length, 0.0f, -z / length, lane, -1, 0, 1);
        ++g_ped_rejects.spawned;
        --room;
    }
}

// Instead of 0x006D0590, called while there are too few pedestrians
void __cdecl seed_pedestrians()
{
    const int before = var<int>(0x0096C9CC);
    if (g_full && far_traffic::peds_on()) {
        const int goal = reinterpret_cast<int(__cdecl *)()>(0x006C2E60)();
        g_ped_rejects.spawned += far_traffic::place_peds(std::min(goal - before, g_near_frames > 0 ? 12 : 2));
        return;
    }
    reinterpret_cast<void(__cdecl *)()>(0x006D0590)();
    g_ped_rejects.by_game += var<int>(0x0096C9CC) - before;

    if (void *view = camera(); g_full && view != nullptr) {
        place_pedestrians(view);
    }
}

int g_car_searches = 0;  // failed ones in this frame

// Instead of 0x006CCD10: lane and position of a new car
void *__fastcall find_car_place(void *car, void *, int type, float *at, void **graph, void **info, int *segment)
{
    if (!g_full) {
        return this_call<void *>(0x006CCD10, car, type, at, graph, info, segment);
    }
    if (far_traffic::cars_on()) {
        void *found = far_traffic::take_car(car, at, segment);
        g_car_rejects.no_lane += found == nullptr;
        return found;
    }
    void *view = camera();
    const auto *lanes = var<void *>(0x0096C9B0);
    if (view == nullptr || lanes == nullptr) {
        return nullptr;
    }
    const bool jumped = g_near_frames > 0;
    if (g_car_searches >= (jumped ? 40 : 6)) {
        ++g_car_rejects.budget;
        return nullptr;
    }

    const float *eye = placement(view);
    // The last argument keeps the search in front of the camera. The original never clears it.
    for (const int in_front : {1, 0}) {
        void *found = this_call<void *>(0x006C9990, car, type, at, graph, info, segment, 0, 0, in_front);
        if (found == nullptr) {
            ++g_car_rejects.no_lane;
            continue;
        }

        const auto sight = sight_of(eye, at);
        const bool seen = sight.cosine > SEEN;
        const float least = g_covered ? CAR_NEAR : (jumped ? 30.0f : (seen ? limits().car_min : 35.0f));
        if (sight.distance > limits().car_radius) {
            ++g_car_rejects.too_far;
        } else if (sight.distance < least) {
            ++(seen ? g_car_rejects.in_view : g_car_rejects.too_close);
        } else {
            g_car_rejects.second += in_front == 0;
            return found;
        }
    }
    ++g_car_searches;
    return nullptr;
}

// Instead of 0x006C4A40, for a position that was found
uint8_t __cdecl car_place_blocked(const float *at)
{
    const auto blocked = reinterpret_cast<uint8_t(__cdecl *)(const float *)>(0x006C4A40)(at);
    ++(blocked != 0 ? g_car_rejects.blocked : g_car_rejects.spawned);
    return blocked;
}

bool g_recycle_frame = false;

// Instead of 0x006B9DD0, called for each car just before the check whether it may be taken out because too few others
// are in view. With 80 cars that would empty the streets behind the camera all the time.
void __fastcall look_at_car(void *car, void *)
{
    this_call<void>(0x006B9DD0, car);
    if (g_full && !g_recycle_frame) {
        g_recycle_seen = 1000;
    } else {
        g_recycle_seen = var<int>(0x0096C9FC) + static_cast<int>(field<uint8_t>(car, 8) & 1u);
    }
}

// Only if the list is used up, four cars per second
void choose_recycling()
{
    static DWORD last = 0;
    const DWORD now = GetTickCount();
    const auto list = cars();
    g_recycle_frame = !far_traffic::cars_on() && now - last >= 250 && std::none_of(list.begin, list.end, [](void *car) {
                          return car != nullptr && is_free(car);
                      });
    if (g_recycle_frame) {
        last = now;
    }
}

// ---------------------------------------------------------------------------------------------
// Protocol

struct watch_t {
    bool active[256]{};
    int appeared = 0;
    int appeared_in_view = 0;
    float nearest_in_view = 1.0e9f;
    int vanished = 0;
    int vanished_far = 0;
    int vanished_behind = 0;
    int vanished_seen = 0;
    float distance[256]{};  // last frame
    float cosine[256]{};
};

watch_t g_watch_peds;
watch_t g_watch_cars;
int64_t g_ticks_sum = 0;
int64_t g_ticks_max = 0;
int g_calls = 0;
int g_moved_max = 0;

int count_active(const list_t &list, watch_t &watch, void *view, float radius, int &in_view)
{
    const float *eye = placement(view);
    int active = 0;
    in_view = 0;
    for (int i = 0; i < std::min(list.size(), static_cast<int>(std::size(watch.active))); ++i) {
        void *spawner = list.begin[i];
        void *actor = spawner == nullptr ? nullptr : actor_of(spawner);
        const bool now = actor != nullptr && !is_free(spawner);
        if (now) {
            const auto sight = sight_of(eye, placement(actor) + 12);
            const float distance = sight.distance;
            const bool seen = sight.cosine > 0.6f;
            watch.distance[i] = sight.distance;
            watch.cosine[i] = sight.cosine;
            ++active;
            in_view += seen;
            if (!watch.active[i]) {
                ++watch.appeared;
                if (seen) {
                    ++watch.appeared_in_view;
                    watch.nearest_in_view = std::min(watch.nearest_in_view, distance);
                }
            }
        } else if (watch.active[i]) {
            ++watch.vanished;
            ++(watch.distance[i] > radius ? watch.vanished_far
                                          : (watch.cosine[i] < SEEN ? watch.vanished_behind : watch.vanished_seen));
        }
        watch.active[i] = now;
    }
    return active;
}

void write_statistics(void *view)
{
    int peds_seen = 0;
    int cars_seen = 0;
    const int peds_active = count_active(peds(), g_watch_peds, view, limits().ped_radius, peds_seen);
    const int cars_active = count_active(cars(), g_watch_cars, view, limits().car_radius, cars_seen);

    static DWORD last = 0;
    const DWORD now = GetTickCount();
    if (now - last < 2000) {
        return;
    }
    last = now;

    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    const double ms = 1000.0 / static_cast<double>(frequency.QuadPart);
    const float density = var<float>(0x00937FF8);
    const auto *lanes = var<void *>(0x0096C9B0);
    const int lane_count =
        lanes == nullptr ? 0
                         : static_cast<int>(field<lane_info *>(const_cast<void *>(lanes), 8) -
                                            field<lane_info *>(const_cast<void *>(lanes), 4));

    const auto nearest = [](const watch_t &watch) {
        return watch.appeared_in_view == 0 ? 0.0 : static_cast<double>(watch.nearest_in_view);
    };
    log_line("peds active %d in view %d goal %d list %d | cars active %d in view %d parked %d goal %d list %d | "
             "mission %d density %.2f",
             peds_active,
             peds_seen,
             static_cast<int>(static_cast<float>(peds().size()) * var<float>(0x00937FF0)),
             peds().size(),
             cars_active,
             cars_seen,
             var<int>(0x0096C9F0),
             static_cast<int>(g_car_total * density),
             cars().size(),
             mission_active() ? 1 : 0,
             static_cast<double>(density));
    log_line("  appeared peds %d (%d in view, nearest %.0f m) cars %d (%d in view, nearest %.0f m) | vanished %d/%d | "
             "entities %d/%d lane records %d/%d refused %u lanes %d moved max %d/600 | %d MB free | %.2f ms avg %.2f ms max",
             g_watch_peds.appeared,
             g_watch_peds.appeared_in_view,
             nearest(g_watch_peds),
             g_watch_cars.appeared,
             g_watch_cars.appeared_in_view,
             nearest(g_watch_cars),
             g_watch_peds.vanished,
             g_watch_cars.vanished,
             used_entities(),
             ENTITY_SLOTS,
             used_lane_records(),
             g_lanes_moved ? LANE_RECORDS : LANE_RECORDS_ORIGINAL,
             static_cast<unsigned>(usm_lane_refused),
             lane_count,
             g_moved_max,
             free_megabytes(),
             g_calls == 0 ? 0.0 : static_cast<double>(g_ticks_sum) * ms / g_calls,
             static_cast<double>(g_ticks_max) * ms);

    int walks = 0;
    if (lanes != nullptr) {
        for (int i = 0; i < lane_count; ++i) {
            void *lane = field<lane_info *>(const_cast<void *>(lanes), 4)[i].lane;
            walks += lane != nullptr && this_call<int>(0x005C0190, lane) == 1;
        }
    }
    const auto &p = g_ped_rejects;
    const auto &c = g_car_rejects;
    log_line("  peds: placed %d + %d by the game | rejected: no lane %d lane full %d far %d in view %d close %d blocked %d "
             "spacing %d no figure %d | vanished: far %d behind %d in view %d | lanes for peds %d for cars %d%s",
             p.spawned, p.by_game, p.no_lane, p.lane_full, p.too_far, p.in_view, p.too_close, p.blocked, p.spacing,
             p.no_figure, g_watch_peds.vanished_far, g_watch_peds.vanished_behind, g_watch_peds.vanished_seen, walks,
             lane_count - walks, g_covered ? " | covered" : "");
    log_line("  cars: placed %d (%d by the second search) | rejected: no place %d far %d in view %d close %d blocked %d "
             "waiting %d | vanished: far %d behind %d in view %d | in front %d of %.0f",
             c.spawned, c.second, c.no_lane, c.too_far, c.in_view, c.too_close, c.blocked, c.budget,
             g_watch_cars.vanished_far, g_watch_cars.vanished_behind, g_watch_cars.vanished_seen, var<int>(0x0096C9FC),
             static_cast<double>(g_car_visible * density));
    g_ped_rejects = {};
    g_car_rejects = {};
    far_traffic::write_log();

    for (auto *watch : {&g_watch_peds, &g_watch_cars}) {
        watch->vanished_far = watch->vanished_behind = watch->vanished_seen = 0;
        watch->appeared = watch->appeared_in_view = watch->vanished = 0;
        watch->nearest_in_view = 1.0e9f;
    }
    g_ticks_sum = g_ticks_max = 0;
    g_calls = g_moved_max = 0;
}

// ---------------------------------------------------------------------------------------------

void follow_camera(void *view)
{
    static float last[3]{1.0e6f, 0.0f, 0.0f};
    const float *place = placement(view) + 12;
    const float x = place[0] - last[0];
    const float z = place[2] - last[2];
    std::memcpy(last, place, sizeof(last));

    if (x * x + z * z > 60.0f * 60.0f) {
        // Short, because a cut in a scene is a jump, too. The first time is behind the loading picture.
        static bool first = true;
        g_near_frames = first ? 150 : 15;
        first = false;
        forget_spawn_lanes();
    } else if (g_near_frames > 0) {
        --g_near_frames;
    }

    g_covered = travel_covered();
    if (g_covered) {
        g_near_frames = std::max(g_near_frames, 2);
    }

    // Districts finish loading while the camera stands still.
    static DWORD last_search = 0;
    const DWORD now = GetTickCount();
    if (g_full && g_cfg.neighbours && now - last_search >= (g_covered ? 200u : 2000u)) {
        last_search = now;
        var<float>(0x00938170) = 1.0e6f;
    }
}

// Called by 0x006D8610 before lanes, cars and pedestrians advance, with the share of figures that the number of
// other characters leaves (0.2 to 1)
void __cdecl set_ped_density(float density)
{
    void *view = camera();
    take_out_pending();
    if (view != nullptr && world() != nullptr) {
        g_full = g_cfg.in_missions || !mission_active();
        follow_camera(view);
        write_limits();
        grow_lists();
        g_car_searches = 0;
        choose_recycling();
        if (g_cfg.log) {
            g_moved_max = std::max(g_moved_max, var<int>(0x0095C890));
            write_statistics(view);
        }
    }

    density = std::clamp(density, 0.0f, 1.0f);
    const int size = peds().size();
    if (g_peds_ready && size > PEDS_ORIGINAL) {
        // The game multiplies with the length of the list and cuts off, hence the small addition.
        const int goal = std::min(limits().peds, size);
        density = std::min(1.0f, (density * static_cast<float>(goal) + 0.01f) / static_cast<float>(size));
    }
    var<float>(0x00937FF0) = density;
}

void __cdecl advance_traffic_and_peds(float time)
{
    LARGE_INTEGER start{};
    LARGE_INTEGER end{};
    QueryPerformanceCounter(&start);
    reinterpret_cast<void(__cdecl *)(float)>(0x006D8610)(time);
    if (g_cars_ready) {
        const auto now = limits();
        far_traffic::step(time,
                          {now.peds, now.cars, now.ped_radius, now.car_radius, now.ped_radius - 12.0f, now.car_radius - 12.0f},
                          g_full,
                          g_covered,
                          g_near_frames > 0);
    } else {
        far_traffic::observe(time, g_full);
    }
    QueryPerformanceCounter(&end);
    const int64_t ticks = end.QuadPart - start.QuadPart;
    g_ticks_sum += ticks;
    g_ticks_max = std::max(g_ticks_max, ticks);
    ++g_calls;
}

// ---------------------------------------------------------------------------------------------
// Installation

void read_config()
{
    using modern_ini::get_float;
    using modern_ini::get_int;
    constexpr const char *S = "Crowd";

    g_cfg.enabled = get_int(S, "Enabled", 1) != 0;
    g_cfg.ped_scale = std::clamp(get_float(S, "PedestrianScale", 2.0f), 1.0f, 4.0f);
    g_cfg.car_scale = std::clamp(get_float(S, "TrafficScale", 2.0f), 1.0f, 4.0f);
    g_cfg.ped_radius = std::clamp(get_float(S, "PedestrianRadius", 75.0f), PED_RADIUS_ORIGINAL, 110.0f);
    g_cfg.car_radius = std::clamp(get_float(S, "TrafficRadius", 120.0f), CAR_RADIUS_ORIGINAL, 160.0f);
    g_cfg.max_peds = std::clamp(get_int(S, "MaxPedestrians", 45), PEDS_ORIGINAL, PEDS_LIMIT);
    g_cfg.max_cars = std::clamp(get_int(S, "MaxCars", 80), CARS_ORIGINAL, CARS_LIMIT);
    g_cfg.neighbours = get_int(S, "NeighbourDistricts", 1) != 0;
    g_cfg.in_missions = get_int(S, "MissionTraffic", 0) != 0;
    g_cfg.min_free_entities = std::clamp(get_int(S, "MinFreeEntities", 1500), 1000, ENTITY_SLOTS);
    g_cfg.min_free_mb = std::clamp(get_int(S, "MinFreeMB", 300), 100, 2000);
    g_cfg.log = get_int(S, "Log", 0) != 0;

    // The scale is the density on the street, so a wider circle needs more figures again.
    const auto goal = [](int original, float scale, float radius, float original_radius, int most) {
        const float wider = radius / original_radius;
        return std::clamp(static_cast<int>(std::lround(static_cast<float>(original) * scale * wider * wider)),
                          original,
                          most);
    };
    g_ped_goal = goal(PEDS_ORIGINAL, g_cfg.ped_scale, g_cfg.ped_radius, PED_RADIUS_ORIGINAL, g_cfg.max_peds);
    g_car_goal = goal(CARS_ORIGINAL, g_cfg.car_scale, g_cfg.car_radius, CAR_RADIUS_ORIGINAL, g_cfg.max_cars);
}

bool install_peds()
{
    static constexpr uint8_t LOOP[] = {0x83, 0xF9, 0x0A, 0x7C, 0x0A, 0x83, 0xC1, 0xF6, 0x83, 0xF9, 0x0A, 0x7D, 0xF8};
    static constexpr uint8_t FAR_AWAY[] = {0xD8, 0x15};
    static constexpr uint8_t BEHIND[] = {0xD8, 0x1D};
    if (!modern_ini::bytes_match(0x006D1C82, LOOP, sizeof(LOOP)) ||
        !modern_ini::bytes_match(0x006C2F3E, FAR_AWAY, sizeof(FAR_AWAY)) ||
        !modern_ini::bytes_match(0x006C2F69, BEHIND, sizeof(BEHIND)) ||
        !leads_to(0x006D1BEA, 0x006D0590) || !operands_match({{0x006C2F40, 0x008A5AF4}, {0x006C2F6B, 0x0087EEE8}})) {
        return false;
    }
    REDIRECT(0x006D1BEA, seed_pedestrians);

    // The check for the distance goes round the list, 90 pedestrians per second.
    *reinterpret_cast<uint8_t *>(0x006D1C84) = static_cast<uint8_t>(g_ped_goal);
    *reinterpret_cast<uint8_t *>(0x006D1C89) = static_cast<uint8_t>(-g_ped_goal);
    *reinterpret_cast<uint8_t *>(0x006D1C8C) = static_cast<uint8_t>(g_ped_goal);
    write_operand(0x006C2F40, &g_ped_far_sq);
    write_operand(0x006C2F6B, &g_ped_behind_sq);
    return true;
}

bool install_cars()
{
    if (!operands_match({{0x006D9770, 0x0087EEC0},
                         {0x006D97A5, 0x0087EEC0},
                         {0x006D81DC, 0x0087EEC0},
                         {0x006D97C0, 0x008A5A68},
                         {0x006D7FC1, 0x00893DF8},
                         {0x006D819E, 0x0096C9FC},
                         {0x006C9A6A, 0x00937FA8},
                         {0x006C9A76, 0x00937FA8},
                         {0x006C9DD9, 0x00937FA8}}) ||
        !leads_to(0x006D9869, 0x006CCD10) || !leads_to(0x006D9875, 0x006C4A40) || !leads_to(0x006D815A, 0x006B9DD0)) {
        return false;
    }
    REDIRECT(0x006D9869, find_car_place);
    REDIRECT(0x006D9875, car_place_blocked);
    REDIRECT(0x006D815A, look_at_car);
    write_operand(0x006D819E, &g_recycle_seen);
    write_operand(0x006C9A6A, &g_car_appear);
    write_operand(0x006C9A76, &g_car_appear);
    write_operand(0x006C9DD9, &g_car_appear);

    write_operand(0x006D9770, &g_car_total);
    write_operand(0x006D97A5, &g_car_total);
    write_operand(0x006D81DC, &g_car_total);
    write_operand(0x006D97C0, &g_car_visible);
    write_operand(0x006D7FC1, &g_car_min_goal);

    // Cars fade out at 90 m times LodScale. The game takes the nearest of 90, 100, 150, ... m.
    static constexpr uint8_t PUSH_90[] = {0x68, 0x00, 0x00, 0xB4, 0x42};
    if (g_cfg.car_radius > CAR_RADIUS_ORIGINAL + 5.0f) {
        const float fade = 150.0f;
        for (const uint32_t address : {0x006D8FC8u, 0x006D90F1u, 0x006BAC9Bu, 0x006D9F3Eu}) {
            if (modern_ini::bytes_match(address, PUSH_90, sizeof(PUSH_90))) {
                std::memcpy(reinterpret_cast<void *>(address + 1), &fade, 4);
            } else {
                log_line("0x%08X: unexpected bytes, cars may fade earlier", static_cast<unsigned>(address));
            }
        }
    }
    return true;
}

}  // namespace

// The list of a lane holds 20 figures, but the game never checks that when it adds one at 0x005C80B0. The 21st lands in
// the fields behind the list and in the count of the next record; from then on every removal shifts foreign memory.
// It happens with the original traffic as well, only less often. A figure that does not fit stays unregistered,
// as when all records are in use.
[[gnu::naked]] static void add_to_lane()
{
    asm("cmp word ptr [ecx], 20\n\t"
        "jae 1f\n\t"
        "push ebx\n\t"
        "mov ebx, ecx\n\t"
        "lea ecx, [esp + 8]\n\t"
        "push 0x005C80B7\n\t"
        "ret\n\t"
        "1: inc dword ptr [_usm_lane_refused]\n\t"
        "xor eax, eax\n\t"
        "ret 8");
}

// The same list is also filled at 0x005BFC74 (append) and 0x005BFE76 (append, takes a record first), again without a
// check. A full list takes the way out the game already has there for figures it does not accept (result -1).
[[gnu::naked]] static void append_to_list()
{
    asm("movzx eax, word ptr [esi]\n\t"
        "cmp eax, 20\n\t"
        "jae 1f\n\t"
        "mov ecx, dword ptr [esp + 8]\n\t"
        "push 0x005BFC7B\n\t"
        "ret\n\t"
        "1: inc dword ptr [_usm_lane_refused]\n\t"
        "push 0x005BFC8A\n\t"
        "ret");
}

[[gnu::naked]] static void append_to_lane()
{
    asm("movzx eax, word ptr [esi]\n\t"
        "cmp eax, 20\n\t"
        "jae 1f\n\t"
        "mov ecx, dword ptr [esp + 12]\n\t"
        "push 0x005BFE7D\n\t"
        "ret\n\t"
        "1: inc dword ptr [_usm_lane_refused]\n\t"
        "push 0x005BFE8D\n\t"
        "ret");
}

static void guard_lane_lists()
{
    struct guard_t {
        uint32_t address;
        uint8_t original[7];
        void (*replacement)();
    };
    static constexpr guard_t GUARDS[] = {
        {0x005C80B0, {0x53, 0x8B, 0xD9, 0x8D, 0x4C, 0x24, 0x08}, add_to_lane},
        {0x005BFC74, {0x0F, 0xB7, 0x06, 0x8B, 0x4C, 0x24, 0x08}, append_to_list},
        {0x005BFE76, {0x0F, 0xB7, 0x06, 0x8B, 0x4C, 0x24, 0x0C}, append_to_lane},
    };
    for (const auto &guard : GUARDS) {
        if (std::memcmp(reinterpret_cast<const void *>(guard.address), guard.original, sizeof(guard.original)) != 0) {
            log_line("0x%08X: unexpected bytes, lists of the lanes stay unguarded there", guard.address);
            continue;
        }
        SET_JUMP(guard.address, guard.replacement);
    }
}

void crowd_patch()
{
    guard_lane_lists();
    read_config();
    if (!g_cfg.enabled) {
        // Test of the original traffic: only looks
        if (leads_to(0x0055842F, 0x006D8610) && far_traffic::install_space(false)) {
            REDIRECT(0x0055842F, advance_traffic_and_peds);
        }
        return;
    }

    if (!leads_to(0x006D86C4, 0x006C2E10)) {
        log_line("0x006D86C4: unexpected call, nothing changed");
        return;
    }

    const bool more_peds = g_ped_goal > PEDS_ORIGINAL || g_cfg.ped_radius > PED_RADIUS_ORIGINAL;
    const bool more_cars = g_car_goal > CARS_ORIGINAL || g_cfg.car_radius > CAR_RADIUS_ORIGINAL;
    if (!(more_peds || more_cars || g_cfg.log)) {
        return;
    }

    if (more_peds || more_cars) {
        g_lanes_moved = move_lane_records();
        // Without this figures would stay on lanes of unloaded districts more often than in the original.
        const bool safe = leads_to(0x00550389, 0x005D5CB0) && leads_to(0x006CFF9D, 0x005DEBB0);
        if (safe) {
            REDIRECT(0x00550389, release_district_graph);
            REDIRECT(0x006CFF9D, collect_lanes);
            g_peds_ready = more_peds && install_peds();
            g_cars_ready = more_cars && install_cars();
        } else {
            log_line("unexpected calls for the lanes, amounts stay original");
        }
    }

    REDIRECT(0x006D86C4, set_ped_density);
    if (leads_to(0x0055842F, 0x006D8610)) {
        REDIRECT(0x0055842F, advance_traffic_and_peds);
        far_traffic::install_space(true);
        far_traffic::install(g_cars_ready, g_peds_ready);
        // The game does not draw figures behind this distance (140 m). Cars leave at 1.1 times their circle.
        if (g_cars_ready) {
            var<float>(0x00921C80) = std::max(var<float>(0x00921C80), g_cfg.car_radius * 1.1f + 8.0f);
        }
    }

    log_line("pedestrians %d in %.0f m (%s), cars %d in %.0f m (%s), lane records %d",
             g_ped_goal,
             static_cast<double>(g_cfg.ped_radius),
             g_peds_ready ? "on" : "off",
             g_car_goal,
             static_cast<double>(g_cfg.car_radius),
             g_cars_ready ? "on" : "off",
             g_lanes_moved ? LANE_RECORDS : LANE_RECORDS_ORIGINAL);
}
