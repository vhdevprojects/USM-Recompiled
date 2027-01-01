#include "far_traffic.h"

#include "car_boxes.h"
#include "controller_ini.h"
#include "entity_handle_manager.h"
#include "hidden.h"
#include "utility.h"
#include "variable.h"
#include "settings_reload.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

// The game only knows figures it can drive into, about 100 of them in a circle of 120 m. Seen from the roofs they come
// out of nothing. Everything further away is only a place, a direction and a look here. It follows copies of the lanes
// and is drawn with the parts of a real figure of the same look: that one is drawn once per picture into a list
// instead of the scene, and the list is repeated for every place.
namespace far_traffic {
namespace {

struct config_t {
    bool cars;
    bool peds;
    bool parked;
    float car_distance;
    float ped_distance;
    int max_cars;
    int max_peds;
    int max_drawn;
    bool keep;
    bool hide;
    bool test;
    bool log;
} g_cfg{};

constexpr float LANE_END = 6.0f;      // cars wait here for the light
constexpr float SEEN = 0.35f;         // cosine to the direction of the camera, wider than the picture
constexpr float FADE = 30.0f;         // metres
constexpr float SMALL_PARTS = 200.0f; // wheels and the like are left out behind this distance
constexpr int SEEDS = 4;              // looks of each car model
constexpr int MODELS = 8;
constexpr int ALPHA_STEPS = 8;
constexpr int PARKABLE = 1;           // the only model the game parks

circle_t g_circle{};
bool g_running = false;     // free city, traffic on
bool g_covered = false;
bool g_hidden = true;       // covered, or the camera just jumped: whatever appears now was not seen appearing
float g_presence = 0.0f;    // 0..1, everything drawn here fades with it when a mission starts or ends
float g_clock = 0.0f;
float g_eye[3]{};
float g_front[3]{0.0f, 0.0f, 1.0f};

// ---------------------------------------------------------------------------------------------
// Access to the game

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

uint32_t call_target(uint32_t address)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    int32_t rel = 0;
    std::memcpy(&rel, code + 1, 4);
    return code[0] == 0xE8 ? address + 5 + static_cast<uint32_t>(rel) : 0;
}

// Rows of the matrix: right, up, forward, position
const float *placement(void *entity)
{
    if ((field<uint32_t>(entity, 8) >> 28) & 1) {
        this_call<void>(0x004DB590, entity, 1);
    }
    return field<const float *>(entity, 0x14);
}

struct list_t {
    void **begin;
    int size;
};

list_t list_at(uint32_t address, uint32_t exists)
{
    auto **begin = var<void **>(address);
    if (!var<bool>(exists) || begin == nullptr) {
        return {nullptr, 0};
    }
    return {begin, std::min(static_cast<int>(var<void **>(address + 4) - begin), 128)};
}

list_t cars()
{
    return list_at(0x0096D2AC, 0x0096C9E8);
}

list_t peds()
{
    return list_at(0x0096D274, 0x0096C9B8);
}

void *actor_of(void *spawner)
{
    return spawner == nullptr ? nullptr : virtual_call<void *>(spawner, 0xC);
}

// 0x006CCF70 clears the cars over several pictures: the entries become null one by one, the list stays valid meanwhile.
bool is_free(void *spawner)
{
    return spawner == nullptr || field<bool>(spawner, 5);
}

bool may_leave(void *spawner)
{
    return spawner != nullptr && field<bool>(spawner, 4);
}

int index_in(const list_t &list, void *spawner)
{
    for (int i = 0; i < list.size; ++i) {
        if (list.begin[i] == spawner) {
            return i;
        }
    }
    return -1;
}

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

float flat_distance(const float *a, const float *b)
{
    const float x = a[0] - b[0];
    const float z = a[2] - b[2];
    return std::sqrt(x * x + z * z);
}

struct sight_t {
    float distance;
    bool seen;
};

sight_t sight_of(const float *point)
{
    const float x = point[0] - g_eye[0];
    const float y = point[1] - g_eye[1];
    const float z = point[2] - g_eye[2];
    const float length = std::max(std::sqrt(x * x + y * y + z * z), 0.01f);
    return {std::sqrt(x * x + z * z), (x * g_front[0] + y * g_front[1] + z * g_front[2]) / length > SEEN};
}

// ---------------------------------------------------------------------------------------------
// Protocol

struct counts_t {
    int car_to_real = 0;
    float car_to_real_near = 1.0e9f;
    float car_to_real_far = 0.0f;
    int car_to_drawn = 0;
    int ped_to_real = 0;
    float ped_to_real_near = 1.0e9f;
    int ped_to_drawn = 0;
    int parked_to_real = 0;
    int new_seen = 0;       // appeared in the picture, should stay 0
    float new_seen_near = 1.0e9f;
    int made = 0;
    int removed = 0;
    int refused = 0;        // the game did not want the real car there
    int no_model = 0;       // close, but no free real car of that model
    int look_changed = 0;
    int released = 0;
    int close = 0;          // pictures of the last picture closer than 40 m, parked ones included
    int drawn_cars = 0;     // of the last picture
    int drawn_peds = 0;
    int meshes = 0;
    int captures = 0;
    float farthest = 0.0f;
    float nearest = 1.0e9f;
    int64_t move_ticks = 0;
    int64_t draw_ticks = 0;
    int moves = 0;
    int draws = 0;
    bool list_full = false;
} g_count;

int64_t ticks()
{
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

// ---------------------------------------------------------------------------------------------
// Copies of the lanes. They stay when the game unloads the district, so that the far streets keep their traffic.

struct lane_t {
    std::vector<float> points;   // x, y, z
    std::vector<float> lengths;  // from the start
    float length = 0;
    bool walk = false;
    void *lane = nullptr;  // of the game, only while its district is loaded
    void *graph = nullptr;
    std::vector<int> next;
    size_t next_known = 0;  // number of lanes when next was filled
};

std::vector<lane_t> g_lanes;
std::unordered_map<uint64_t, int> g_lane_keys;
std::unordered_map<void *, int> g_lane_of;           // lane of the game
std::unordered_map<int64_t, std::vector<int>> g_starts;  // first nodes in squares of 48 m
car_boxes::grid_t<8192> g_lane_boxes;                // a car every 4 m of each lane for cars
std::vector<void *> g_scanned;                       // graph of each region
int g_region = 0;

constexpr float SQUARE = 48.0f;

int64_t square_of(float x, float z)
{
    return (static_cast<int64_t>(std::floor(x / SQUARE)) << 32) ^
           (static_cast<int64_t>(std::floor(z / SQUARE)) & 0xFFFFFFFFLL);
}

struct place_t {
    float at[3];
    float dir[3];
    int segment;
};

place_t place_on(const lane_t &lane, float s);

void add_lane(void *lane, void *graph)
{
    const auto *points = field<const float *>(lane, 0);
    const int count = field<uint16_t>(lane, 0xC);
    if (points == nullptr || count < 2 || count > 512) {
        return;
    }
    const bool walk = this_call<int>(0x005C0190, lane) != 0;

    const float *last = points + (count - 1) * 3;
    uint64_t key = walk ? 0x9E3779B97F4A7C15ULL : 0x517CC1B727220A95ULL;
    for (const float v : {points[0], points[2], last[0], last[2], points[1]}) {
        key = (key ^ static_cast<uint64_t>(static_cast<int64_t>(std::floor(v * 4.0f)))) * 0x100000001B3ULL;
        key ^= key >> 29;
    }
    if (const auto known = g_lane_keys.find(key); known != g_lane_keys.end()) {
        auto &old = g_lanes[static_cast<size_t>(known->second)];
        old.lane = lane;
        old.graph = graph;
        g_lane_of[lane] = known->second;
        return;
    }
    if (g_lanes.size() >= 20000) {
        return;
    }

    lane_t copy;
    copy.points.assign(points, points + count * 3);
    copy.lengths.push_back(0.0f);
    for (int i = 0; i + 1 < count; ++i) {
        const float *a = points + i * 3;
        const float x = a[3] - a[0];
        const float y = a[4] - a[1];
        const float z = a[5] - a[2];
        copy.length += std::sqrt(x * x + y * y + z * z);
        copy.lengths.push_back(copy.length);
    }
    if (!(copy.length > 4.0f) || copy.length > 5000.0f) {
        return;
    }
    copy.walk = walk;
    copy.lane = lane;
    copy.graph = graph;
    const int index = static_cast<int>(g_lanes.size());
    if (!walk) {
        g_starts[square_of(points[0], points[2])].push_back(index);
        for (float s = 2.2f; s < copy.length - 1.0f; s += 4.0f) {
            const auto place = place_on(copy, s);
            const float flat = std::max(std::sqrt(place.dir[0] * place.dir[0] + place.dir[2] * place.dir[2]), 0.01f);
            car_boxes::box_t box;
            box.x = place.at[0];
            box.y = place.at[1];
            box.z = place.at[2];
            box.fx = place.dir[0] / flat;
            box.fz = place.dir[2] / flat;
            box.half_length = 2.0f;
            box.index = index;
            g_lane_boxes.add(box);
        }
    }
    g_lanes.push_back(std::move(copy));
    g_lane_keys[key] = index;
    g_lane_of[lane] = index;
}

void scan_graph(void *graph)
{
    for (const size_t offset : {0u, 8u, 0x10u}) {
        auto **lanes = field<void **>(graph, offset);
        const int count = lanes == nullptr ? 0 : std::min(field<int>(graph, offset + 4), 16384);
        for (int i = 0; i < count; ++i) {
            if (lanes[i] != nullptr && this_call<uint8_t>(0x005C8380, lanes[i], graph) != 0) {
                add_lane(lanes[i], graph);
            }
        }
    }
}

// The city has one graph for all districts (region::get_traffic_path_graph 0x00519880 prefers it). Without it: one
// region per call
void scan_lanes()
{
    void *world = var<void *>(0x0095C770);
    void *terrain = world == nullptr ? nullptr : field<void *>(world, 0x1AC);
    if (terrain == nullptr) {
        return;
    }
    auto **regions = field<void **>(terrain, 0);
    const int total = field<int>(terrain, 0xC);
    if (regions == nullptr || total <= 0 || total > 4096) {
        return;
    }
    g_scanned.resize(static_cast<size_t>(total) + 1, nullptr);

    if (void *graph = field<void *>(terrain, 0x6C); graph != nullptr) {
        auto &scanned = g_scanned[static_cast<size_t>(total)];
        if (graph != scanned && field<void *>(graph, 0) != nullptr) {
            scan_graph(graph);
            scanned = graph;
        }
        return;
    }

    for (int tries = 0; tries < 16; ++tries) {
        g_region = (g_region + 1) % total;
        auto &scanned = g_scanned[static_cast<size_t>(g_region)];
        void *region = regions[g_region];
        void *graph = region == nullptr || (field<uint32_t>(region, 0x50) & 0x40110) != 0x10
                          ? nullptr
                          : field<void *>(region, 0x100);
        if (graph == nullptr || graph == scanned || field<void *>(graph, 0) == nullptr) {
            continue;
        }
        scan_graph(graph);
        scanned = graph;
        return;
    }
}

place_t place_on(const lane_t &lane, float s)
{
    s = std::clamp(s, 0.0f, lane.length);
    const auto it = std::upper_bound(lane.lengths.begin() + 1, lane.lengths.end() - 1, s);
    const auto i = static_cast<size_t>(it - lane.lengths.begin()) - 1;
    const float *a = &lane.points[i * 3];
    const float length = std::max(lane.lengths[i + 1] - lane.lengths[i], 0.001f);
    const float share = (s - lane.lengths[i]) / length;
    place_t place{};
    for (int k = 0; k < 3; ++k) {
        place.at[k] = a[k] + (a[k + 3] - a[k]) * share;
        place.dir[k] = (a[k + 3] - a[k]) / length;
    }
    place.segment = static_cast<int>(i);
    return place;
}

// Nearest place on the lane, result: distance
float project(const lane_t &lane, const float *point, float &s)
{
    float best = 1.0e12f;
    for (size_t i = 0; i + 1 < lane.lengths.size(); ++i) {
        const float *a = &lane.points[i * 3];
        const float x = a[3] - a[0];
        const float z = a[5] - a[2];
        const float t =
            std::clamp(((point[0] - a[0]) * x + (point[2] - a[2]) * z) / std::max(x * x + z * z, 0.001f), 0.0f, 1.0f);
        const float dx = a[0] + x * t - point[0];
        const float dz = a[2] + z * t - point[2];
        if (const float d = dx * dx + dz * dz; d < best) {
            best = d;
            s = lane.lengths[i] + (lane.lengths[i + 1] - lane.lengths[i]) * t;
        }
    }
    return std::sqrt(best);
}

// Lanes that begin on the other side of the crossing
void find_next(int index)
{
    auto &lane = g_lanes[static_cast<size_t>(index)];
    if (lane.next_known == g_lanes.size() || (!lane.next.empty() && lane.next_known + 200 > g_lanes.size())) {
        return;
    }
    lane.next_known = g_lanes.size();
    lane.next.clear();
    const auto end = place_on(lane, lane.length);
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dz = -1; dz <= 1; ++dz) {
            const auto it = g_starts.find(square_of(end.at[0] + static_cast<float>(dx) * SQUARE,
                                                    end.at[2] + static_cast<float>(dz) * SQUARE));
            if (it == g_starts.end()) {
                continue;
            }
            for (const int other : it->second) {
                const auto start = place_on(g_lanes[static_cast<size_t>(other)], 0.0f);
                const float x = start.at[0] - end.at[0];
                const float z = start.at[2] - end.at[2];
                const float ahead = x * end.dir[0] + z * end.dir[2];
                const float turn = start.dir[0] * end.dir[0] + start.dir[2] * end.dir[2];
                const float side = std::fabs(x * end.dir[2] - z * end.dir[0]);
                // Straight on stays in its lane, turns end beside it.
                const bool straight = turn > 0.85f && side < 3.0f && ahead < 45.0f;
                const bool bend = turn > -0.3f && turn <= 0.85f && ahead < 32.0f && side < 32.0f;
                if (other != index && ahead > -1.0f && (straight || bend) &&
                    std::fabs(start.at[1] - end.at[1]) < 6.0f && lane.next.size() < 12) {
                    lane.next.push_back(other);
                    if (straight) {  // more often
                        lane.next.push_back(other);
                    }
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Looks. The game picks parts and colours of a car at random when it appears. With a fixed start of its random numbers
// the same number gives the same car.

using srand_t = void(__cdecl *)(unsigned);
srand_t g_srand = nullptr;

struct real_car {
    int model = -1;
    int seed = -1;
    bool active = false;
    float at[3]{};
    int lane = -1;
    float s = 0;
    float v = 0;
};

struct real_ped {
    uint64_t look = 0;  // 0: unknown
    bool active = false;
    bool walking = false;
    float at[3]{};
};

real_car g_cars[128];
real_ped g_peds[128];
int g_next_seed = -1;  // for the car that is appearing now

void __fastcall dress_car(void *vehicle, void *)
{
    const int index = index_in(cars(), static_cast<uint8_t *>(vehicle) - 0xC);
    if (index < 0 || g_srand == nullptr) {
        this_call<void>(0x006D88F0, vehicle);
        return;
    }
    auto &car = g_cars[index];
    if (g_next_seed >= 0) {
        car.seed = g_next_seed;
    } else if (car.seed < 0) {
        car.seed = static_cast<int>(random_number() % SEEDS);
    }
    g_srand(static_cast<unsigned>(7919 * (car.seed + 1) + 104729));
    this_call<void>(0x006D88F0, vehicle);
    g_srand(random_number());
}

int cars_with(int model, int seed)
{
    return static_cast<int>(std::count_if(std::begin(g_cars), std::end(g_cars), [&](const real_car &car) {
        return car.model == model && car.seed == seed;
    }));
}

uint64_t look_of_ped(void *ped, void *actor)
{
    uint64_t look = (static_cast<uint64_t>(field<uint32_t>(ped, 0x44)) << 32) | 1u;
    if (void *variants = field<void *>(actor, 0x12C); variants != nullptr) {
        if (const auto *variant = field<const uint32_t *>(variants, 0x1C); variant != nullptr) {
            look ^= static_cast<uint64_t>(*variant) << 1;  // begins with the name
        }
    }
    return look;
}

// ---------------------------------------------------------------------------------------------
// Drawn figures

enum kind_t : uint8_t { DRIVES, STANDS, WALKS };

// How long somebody waits for somebody else
struct patience_t {
    uint32_t serial = 0;  // number of a drawn car
    uint32_t who = 0;     // in the way
    float time = 0;
    uint32_t pass_who = 0;  // waited long enough for this one
    float pass = 0;
};

struct ghost {
    kind_t kind = DRIVES;
    bool dead = false;
    uint8_t model = 0;
    uint8_t seed = 0;
    uint64_t look = 0;
    int lane = -1;
    int next = -1;
    float link = 0;     // length of the way over the crossing
    float s = 0;
    float v = 0;
    float speed = 0;    // wanted
    float rank = 0;     // 0..1: only a part of them is drawn far away
    float side = 0;     // pedestrians
    float way = 1;      // pedestrians: along the lane or against it
    float shift[3]{};   // fades away: difference to the lane after a real car became this one
    float at[3]{};
    float dir[3]{0, 0, 1};
    float wait = 0;     // before the next try to become real
    int donor = -1;     // walking pedestrian that lends its pose
    float last_alpha = -1.0f;  // of the last picture, for the protocol
    float room = 1.0e6f;       // to cars of other lanes
    hidden::sight sight;       // behind a house?
    patience_t patience;
};

std::vector<ghost> g_ghosts;
int g_pick = -1;             // becomes real with the next appearing car
void *g_pick_car = nullptr;
uint32_t g_pick_entry[4]{};  // graph, lane, rank, flags as in the list of the game

// Height of a figure above its lane, measured at the real ones
struct height_t {
    float value = 0;
    int samples = 0;

    void add(float v)
    {
        if (std::fabs(v) < 2.5f && samples < 400) {
            ++samples;
            value += (v - value) / static_cast<float>(std::min(samples, 60));
        }
    }
};

height_t g_car_height[MODELS];
height_t g_parked_height;
height_t g_ped_height;
float g_ped_speed = 1.3f;

// Parked cars: every place of the city has its car or stays empty for good
struct spot_t {
    float matrix[16];
    int slot;          // in the entity list of the game, -1 = not loaded
    void *marker;
    int turn;          // of the search that saw it last
    uint8_t seed;
    bool used;
    float rank;
    bool taken;        // by a car that is not ours
    void *car;         // stands there as a real one
    float wait;
    size_t checked;    // number of lane places it was compared with
    hidden::sight sight;
};

std::vector<spot_t> g_spots;
std::unordered_map<uint64_t, int> g_spot_keys;
int g_slot = 0;
int g_turn = 0;
int g_spot_pick = -1;

float visible_distance(float rank, bool walks)
{
    const float most = walks ? g_cfg.ped_distance : g_cfg.car_distance;
    const float all = walks ? std::max(g_circle.ped_radius + 25.0f, most * 0.65f)
                            : std::max(g_circle.car_radius + 40.0f, most * 0.45f);
    return all + std::max(most - all, 0.0f) * rank;
}

float alpha_at(float distance, float rank, bool walks)
{
    return std::clamp((visible_distance(rank, walks) - distance) / FADE, 0.0f, 1.0f) * g_presence;
}

// May a figure come or go here without anybody noticing?
bool unnoticed(const float *at, float rank, bool walks)
{
    if (g_covered || g_presence < 0.02f) {
        return true;
    }
    const auto sight = sight_of(at);
    return alpha_at(sight.distance, rank, walks) < 0.01f || (!sight.seen && sight.distance > 45.0f);
}

// ---------------------------------------------------------------------------------------------
// Room between the cars. The game only knows the order of the cars on one lane and measures distances between middles.
// Here every car is a rectangle, whichever lane it is on: real ones, drawn ones and parked ones.

using car_boxes::box_t;

constexpr float KEEP = 1.0f;        // metres between bumpers, least
constexpr float BRAKES = 9.0f;      // m/s2 of a real car, the game brakes with up to 18
constexpr float OVERLAP = 0.1f;     // less counts as touching
constexpr int LANE_MOST = 14;       // the list of a lane holds 20, some come from other lanes
constexpr uint32_t FAR_ID = 1000;
constexpr uint32_t PARKED_ID = 0x40000000;

struct car_size {
    float half_length = 2.35f;
    float half_width = 0.95f;
    float forward = 0.0f;  // of the middle, from the origin of the model
    bool known = false;
};

car_size g_sizes[MODELS];
car_boxes::grid_t<2048> g_boxes;      // real and drawn ones, of this frame
car_boxes::grid_t<4096> g_spot_boxes; // every parking place that was found, see spot_t::used
uint32_t g_serial = 0;
bool g_keeping = false;     // free city, cars keep their distance
int64_t g_space_ticks = 0;
int g_space_calls = 0;
int g_spots_blocked = 0;    // parking places that stay empty: in a lane or in each other
int g_spots_twins = 0;
int g_net_far = 0;          // taken away by the safety net
int g_net_real = 0;
int g_waits = 0;            // times a real car was slowed down here
int g_sorted = 0;           // lanes with a wrong order
int g_lane_full = 0;

patience_t g_patience[128];

void measure(int model, void *actor)
{
    auto &size = g_sizes[model];
    if (size.known) {
        return;
    }
    size.known = true;
    const float radius = virtual_call<float>(actor, 0x254);
    if (radius > 1.5f && radius < 12.0f) {
        size.half_width = radius > 4.0f ? 1.25f : 0.95f;
        size.half_length = std::clamp(std::sqrt(std::max(radius * radius - size.half_width * size.half_width - 0.5f, 1.0f)),
                                      1.8f, 7.0f);
    }
    // The first box of the collision mesh: middle, radius, three half axes
    const char *source = "radius";
    void *shape = field<void *>(actor, 0x54);
    if (shape != nullptr && field<uint32_t>(shape, 0) == 0x00888E58 && field<void *>(shape, 0x10) != nullptr) {
        const auto *node = reinterpret_cast<const float *>(field<uint8_t *>(shape, 0x10) + 0x10);
        const float wide = std::fabs(node[4]) + std::fabs(node[7]) + std::fabs(node[10]);
        const float length = std::fabs(node[6]) + std::fabs(node[9]) + std::fabs(node[12]);
        if (length > 1.5f && length < 7.5f && wide > 0.6f && wide < 1.8f && length > wide && std::fabs(node[2]) < 3.0f) {
            size.half_length = length;
            size.half_width = wide;
            size.forward = node[2];
            source = "collision mesh";
        }
    }
    log_line("car model %d: %.2f x %.2f m, middle %.2f m ahead (%s, radius %.2f m)", model,
             static_cast<double>(size.half_length * 2), static_cast<double>(size.half_width * 2),
             static_cast<double>(size.forward), source, static_cast<double>(radius));
}

box_t box_at(int model, const float *at, const float *dir)
{
    const auto &size = g_sizes[model >= 0 && model < MODELS ? model : PARKABLE];
    box_t box;
    const float flat = std::sqrt(dir[0] * dir[0] + dir[2] * dir[2]);
    if (flat > 0.01f) {
        box.fx = dir[0] / flat;
        box.fz = dir[2] / flat;
    }
    box.x = at[0] + box.fx * size.forward;
    box.y = at[1];
    box.z = at[2] + box.fz * size.forward;
    box.half_length = size.half_length;
    box.half_width = size.half_width;
    return box;
}

box_t box_of_real(int index, void *car, const float *matrix)
{
    box_t box = box_at(g_cars[index].model, matrix + 12, matrix + 8);
    box.kind = car_boxes::REAL;
    box.index = index;
    box.id = static_cast<uint32_t>(index) + 1;
    box.still = field<uint32_t>(car, 0x228) != 0;
    box.loose = matrix[5] < 0.7f;
    return box;
}

box_t box_of_ghost(int index)
{
    auto &g = g_ghosts[static_cast<size_t>(index)];
    if (g.patience.serial == 0) {
        g.patience.serial = FAR_ID + ++g_serial;
    }
    box_t box = box_at(g.model, g.at, g.dir);
    box.kind = car_boxes::DISTANT;
    box.index = index;
    box.id = g.patience.serial;
    return box;
}

// Heights: a real car stands above the lane its picture stands on, less than the tolerance of the comparison.
void build_boxes()
{
    g_boxes.clear();
    const auto list = cars();
    for (int i = 0; i < list.size && i < static_cast<int>(std::size(g_cars)); ++i) {
        void *actor = g_cars[i].active ? actor_of(list.begin[i]) : nullptr;
        if (actor != nullptr) {
            g_boxes.add(box_of_real(i, list.begin[i], placement(actor)));
        }
    }
    for (size_t i = 0; i < g_ghosts.size(); ++i) {
        if (!g_ghosts[i].dead && g_ghosts[i].kind != WALKS) {
            g_boxes.add(box_of_ghost(static_cast<int>(i)));
        }
    }
}

bool gone(const box_t &box)
{
    if (box.kind == car_boxes::DISTANT) {
        return static_cast<size_t>(box.index) >= g_ghosts.size() || g_ghosts[static_cast<size_t>(box.index)].dead;
    }
    if (box.kind == car_boxes::PARKED) {
        const auto &spot = g_spots[static_cast<size_t>(box.index)];
        return !g_cfg.parked || !spot.used || spot.car != nullptr || spot.taken;
    }
    return !g_cars[box.index].active;
}

// func(box) for everything that stands or drives nearby
template <typename Func>
void around(float x, float z, float radius, Func func)
{
    const auto present = [&](const box_t &box) { return gone(box) || func(box); };
    g_boxes.around(x, z, radius, present);
    if (g_cfg.parked) {
        g_spot_boxes.around(x, z, radius, present);
    }
}

bool box_free(const box_t &box, float along, float side)
{
    bool found = true;
    around(box.x, box.z, 16.0f, [&](const box_t &other) {
        found = other.id == box.id || car_boxes::depth(box, other, along, side) <= 0.0f;
        return found;
    });
    return found;
}

const patience_t *patience_of(const box_t &box)
{
    switch (box.kind) {
    case car_boxes::REAL:
        return &g_patience[box.index];
    case car_boxes::DISTANT:
        return &g_ghosts[static_cast<size_t>(box.index)].patience;
    default:
        return nullptr;
    }
}

// Free metres in front of the bumper, whoever is there. In a queue the one behind waits. Where ways cross or merge both
// have the other one ahead, there the lower number goes first. Nobody waits for ever.
float room_for(const box_t &me, patience_t &patience, float look, bool turning, float speed, float seconds)
{
    float room = 1.0e6f;
    uint32_t who = 0;
    bool queue = false;
    bool first = false;
    bool still = false;
    const float reach = look + me.half_length + 7.0f;
    around(me.x + me.fx * reach * 0.5f, me.z + me.fz * reach * 0.5f, reach * 0.5f + 2.0f, [&](const box_t &other) {
        if (other.id == me.id || (patience.pass > 0 && patience.pass_who == other.id)) {
            return true;
        }
        const auto ahead = car_boxes::look_ahead(me, other, 0.12f);
        if (!ahead.inside || ahead.room > look || ahead.room >= room || (other.still && ahead.room > 1.5f)) {
            return true;
        }
        const bool against = ahead.direction < -0.7f;
        if (against && !turning) {
            return true;  // the other half of the street
        }
        const bool behind = !ahead.mutual && ahead.direction > 0.3f;
        const bool mine = me.id < other.id;
        if (!behind) {
            const bool touches = car_boxes::depth(me, other) > 0.0f;
            if (touches && (other.still || mine || against)) {
                return true;  // apart is better than standing inside each other
            }
            const auto *others = patience_of(other);
            if (mine && others != nullptr && others->who == me.id && !car_boxes::look_ahead(me, other, 0.0f).inside) {
                return true;  // it lets me go
            }
        }
        room = ahead.room;
        who = other.id;
        queue = behind && !other.still;
        first = mine;
        still = other.still;
        return true;
    });

    patience.pass = std::max(patience.pass - seconds, 0.0f);
    if (who == 0 || who != patience.who) {
        patience.who = who;
        patience.time = 0;
    } else if (speed < 0.5f && room < KEEP + 1.0f && !queue) {
        patience.time += seconds;
        if (patience.time > (still ? 1.5f : (first ? 2.5f : 10.0f))) {
            patience.pass_who = who;
            patience.pass = 5.0f;
            patience.who = 0;
            patience.time = 0;
        }
    }
    return room;
}

using move_t = void(__fastcall *)(void *, void *, float, uint32_t, uint32_t);

// Last step of the traffic for a car: 0x006D4C40(time, stop, slow)
void __fastcall move_car(void *car, void *, float time, uint32_t stop, uint32_t slow)
{
    const auto move = reinterpret_cast<move_t>(0x006D4C40);
    // Chases, ambulances and cars of missions have their own rules.
    if (!g_keeping || field<int>(car, 0x1C4) != 0 || field<uint32_t>(car, 0x228) != 0) {
        move(car, nullptr, time, stop, slow);
        return;
    }
    const int index = index_in(cars(), car);
    void *actor = index < 0 ? nullptr : actor_of(car);
    if (actor == nullptr) {
        move(car, nullptr, time, stop, slow);
        return;
    }
    const float *matrix = placement(actor);
    auto &speed = field<float>(car, 0xD4);
    if (matrix[5] > 0.7f && speed > -0.5f) {
        const int64_t start = ticks();
        const int state = field<int>(car, 0x15C);
        const bool turning = state == 4 || state == 10 || state == 11;
        const float look = speed * speed / (2.0f * BRAKES) + KEEP + 1.5f;
        const float room =
            room_for(box_of_real(index, car, matrix), g_patience[index], look, turning, std::fabs(speed), time) - KEEP;
        const float most = room <= 0.0f ? 0.0f : std::sqrt(2.0f * BRAKES * room);
        if (most < speed || room < 0.3f) {
            g_waits += (stop & 0xFF) == 0;
            stop = 1;
            // The brake of the game takes a moment, this does not.
            speed = std::clamp(speed, 0.0f, std::max(most, room < 0.0f ? 0.0f : 0.5f));
        }
        g_space_ticks += ticks() - start;
    }
    move(car, nullptr, time, stop, slow);
}

// The game lets a car follow the one before it in the list of the lane. New cars go to the end of the list, wherever they
// stand, and then drive into cars they do not know or wait for cars behind them.
void sort_lane(void *lane)
{
    const auto it = g_lane_of.find(lane);
    if (lane == nullptr || it == g_lane_of.end()) {
        return;
    }
    const int record = field<int16_t>(lane, 0x10);
    if (record < 0 || record > 255) {
        return;
    }
    // Operand of 0x005BFEAF: the records may have moved
    auto *base = reinterpret_cast<uint8_t *>(var<uint32_t>(0x005BFEB1)) + record * 0x5C;
    const int count = field<uint16_t>(base, 0);
    if (count < 2 || count > 20) {
        return;
    }
    auto *handles = reinterpret_cast<uint32_t *>(base + 4);

    struct entry_t {
        uint32_t handle;
        void *car;
        float s;
    } entries[20];
    const auto list = cars();
    const auto &copy = g_lanes[static_cast<size_t>(it->second)];
    for (int i = 0; i < count; ++i) {
        entries[i] = {handles[i], nullptr, 0.0f};
        for (int k = 0; k < list.size; ++k) {
            void *actor = is_free(list.begin[k]) ? nullptr : actor_of(list.begin[k]);
            if (actor == nullptr || field<uint32_t>(actor, 0x1C) != handles[i]) {
                continue;
            }
            void *car = list.begin[k];
            const int state = field<int>(car, 0x15C);
            // Overtaking emergency cars change the order on purpose.
            if (field<void *>(car, 0x140) != lane || field<int>(car, 0x1C4) != 0 || this_call<void *>(0x006016C0, static_cast<uint8_t *>(car) + 0x174) != nullptr ||
                state == 5 || state == 6 || !may_leave(car)) {
                return;
            }
            entries[i].car = car;
            project(copy, placement(actor) + 12, entries[i].s);
            break;
        }
        if (entries[i].car == nullptr) {
            return;
        }
    }
    bool wrong = false;
    for (int i = 0; i + 1 < count; ++i) {
        wrong |= entries[i + 1].s > entries[i].s + 1.0f;
    }
    if (!wrong) {
        return;
    }
    std::stable_sort(entries, entries + count, [](const entry_t &a, const entry_t &b) { return a.s > b.s; });
    for (int i = 0; i < count; ++i) {
        handles[i] = entries[i].handle;
        field<int>(entries[i].car, 0x16C) = i;
    }
    ++g_sorted;
}

int cars_on_lane(void *lane)
{
    return this_call<int>(0x005BFDF0, lane);
}

void sort_lanes()
{
    static std::vector<void *> lanes;
    lanes.clear();
    const auto list = cars();
    for (int i = 0; i < list.size; ++i) {
        if (g_cars[i].active && field<uint32_t>(list.begin[i], 0x228) == 0) {
            lanes.push_back(field<void *>(list.begin[i], 0x140));
        }
    }
    std::sort(lanes.begin(), lanes.end());
    for (size_t i = 0; i + 1 < lanes.size(); ++i) {
        if (lanes[i] == lanes[i + 1] && (i == 0 || lanes[i - 1] != lanes[i])) {
            sort_lane(lanes[i]);
        }
    }
}

// Parking places that reach into a lane or into another place stay empty.
void check_spot(size_t index)
{
    auto &spot = g_spots[index];
    spot.checked = g_lane_boxes.size();
    if (!spot.used || !g_cfg.keep) {
        return;
    }
    const box_t box = box_at(PARKABLE, spot.matrix + 12, spot.matrix + 8);
    bool in_lane = false;
    g_lane_boxes.around(box.x, box.z, 8.0f, [&](const box_t &lane) {
        in_lane = car_boxes::depth(box, lane) > 0.15f;
        return !in_lane;
    });
    if (in_lane) {
        spot.used = false;
        ++g_spots_blocked;
        return;
    }
    bool twin = false;
    g_spot_boxes.around(box.x, box.z, 16.0f, [&](const box_t &other) {
        twin = other.index != static_cast<int>(index) && g_spots[static_cast<size_t>(other.index)].used &&
               car_boxes::depth(box, other) > OVERLAP;
        return !twin;
    });
    if (twin) {
        spot.used = false;
        ++g_spots_twins;
    }
}

void check_spots()
{
    static size_t next = 0;
    for (int i = 0; i < 200 && !g_spots.empty(); ++i) {
        next = (next + 1) % g_spots.size();
        if (g_spots[next].checked != g_lane_boxes.size()) {
            check_spot(next);
        }
    }
}

struct pair_t {
    box_t a;
    box_t b;
    float depth;
};

// Every pair of cars that are inside each other
void find_pairs(std::vector<pair_t> &pairs)
{
    pairs.clear();
    const auto look_from = [&](const box_t &box) {
        around(box.x, box.z, 16.0f, [&](const box_t &other) {
            if (other.id > box.id && !box.loose && !other.loose) {
                if (const float d = car_boxes::depth(box, other); d > OVERLAP) {
                    pairs.push_back({box, other, d});
                }
            }
            return true;
        });
    };
    for (size_t i = 0; i < g_boxes.size(); ++i) {
        if (!gone(g_boxes[i])) {
            look_from(g_boxes[i]);
        }
    }
    for (size_t i = 0; g_cfg.parked && i < g_spot_boxes.size(); ++i) {
        if (!gone(g_spot_boxes[i])) {
            look_from(g_spot_boxes[i]);
        }
    }
}

const float *hero_at()
{
    void *world = var<void *>(0x0095C770);
    void *hero = world == nullptr ? nullptr : field<void *>(world, 0x230);
    return hero == nullptr ? nullptr : placement(hero) + 12;
}

// Out of sight, away from the hero, and nothing the player or a mission has to do with
bool may_vanish(const box_t &box)
{
    const float at[3]{box.x, box.y, box.z};
    if (const float *hero = hero_at(); hero != nullptr && flat_distance(hero, at) < 45.0f) {
        return false;
    }
    if (box.kind == car_boxes::DISTANT) {
        return unnoticed(at, g_ghosts[static_cast<size_t>(box.index)].rank, false);
    }
    if (box.kind != car_boxes::REAL) {
        return false;
    }
    void *car = cars().begin[box.index];
    const auto sight = sight_of(at);
    return !is_free(car) && may_leave(car) && field<int>(car, 0x1C4) == 0 && field<int>(car, 0x224) <= 0 &&
           (g_covered || (!sight.seen && sight.distance > 45.0f));
}

bool g_no_picture = false;  // the car that leaves does not become a drawn one

void safety_net(float seconds)
{
    static float pause = 0;
    pause -= seconds;
    if (pause > 0) {
        return;
    }
    pause = 0.5f;
    static std::vector<pair_t> pairs;
    find_pairs(pairs);
    bool taken = false;
    for (const auto &pair : pairs) {
        if (gone(pair.a) || gone(pair.b)) {
            continue;
        }
        // The drawn one first, it has the higher number.
        const box_t *choice = nullptr;
        for (const auto *box : {&pair.b, &pair.a}) {
            if (box->kind == car_boxes::DISTANT && may_vanish(*box)) {
                choice = box;
                break;
            }
        }
        if (choice != nullptr) {
            g_ghosts[static_cast<size_t>(choice->index)].dead = true;
            ++g_net_far;
            continue;
        }
        for (const auto *box : {&pair.b, &pair.a}) {
            if (!taken && box->kind == car_boxes::REAL && may_vanish(*box)) {
                void *car = cars().begin[box->index];
                g_no_picture = true;
                virtual_call<void>(car, 4);
                this_call<void>(0x006BC200, car);  // away from the street, as after 0x006D823A
                g_no_picture = false;
                g_cars[box->index].active = false;
                ++g_net_real;
                taken = true;  // one per call, the lists changed
            }
        }
    }
}

// Test help: [Crowd] TestOverlap=1
void lane_distances()
{
    int close_by[4]{};
    int alone = 0;
    float least = 1.0e6f;
    box_t place;
    for (size_t i = 0; i < g_lane_boxes.size(); ++i) {
        const auto &point = g_lane_boxes[i];
        float best = 1.0e6f;
        g_lane_boxes.around(point.x, point.z, 8.0f, [&](const box_t &other) {
            const float dx = other.x - point.x;
            const float dz = other.z - point.z;
            const float beside = std::fabs(dx * point.fz - dz * point.fx);
            if (other.index != point.index && std::fabs(other.y - point.y) < 3.0f &&
                point.fx * other.fx + point.fz * other.fz > 0.97f &&
                std::fabs(dx * point.fx + dz * point.fz) < 2.5f && beside > 0.3f) {
                best = std::min(best, beside);
            }
            return true;
        });
        if (best > 8.0f) {
            ++alone;
            continue;
        }
        ++close_by[best < 2.0f ? 0 : (best < 2.5f ? 1 : (best < 3.0f ? 2 : 3))];
        if (best < least) {
            least = best;
            place = point;
        }
    }
    log_line("overlap: lanes side by side, places every 4 m: under 2.0 m %d, under 2.5 m %d, under 3.0 m %d, more %d, "
             "without neighbour %d | least %.2f m at %.0f %.0f %.0f",
             close_by[0], close_by[1], close_by[2], close_by[3], alone, static_cast<double>(least), static_cast<double>(place.x),
             static_cast<double>(place.y), static_cast<double>(place.z));
}

void write_overlaps(float seconds)
{
    static float pause = 3.0f;
    pause -= seconds;
    if (pause > 0 || g_boxes.size() == 0) {
        return;
    }
    pause = 3.0f;
    static size_t lanes_known = 0;
    if (lanes_known != g_lane_boxes.size() && g_cfg.test) {
        lanes_known = g_lane_boxes.size();
        lane_distances();
    }

    static std::vector<pair_t> pairs;
    find_pairs(pairs);
    std::sort(pairs.begin(), pairs.end(), [](const pair_t &a, const pair_t &b) { return a.depth > b.depth; });
    int count[4]{};  // real/real, real/far, far/far, parked
    int seen = 0;
    const auto category = [](const pair_t &pair) {
        if (pair.a.still || pair.b.still) {
            return 3;
        }
        return (pair.a.kind == car_boxes::DISTANT) + (pair.b.kind == car_boxes::DISTANT);
    };
    const auto in_sight = [](const pair_t &pair) {
        const float at[3]{pair.a.x, pair.a.y, pair.a.z};
        const auto sight = sight_of(at);
        return sight.seen && sight.distance < 200.0f;
    };
    for (const auto &pair : pairs) {
        ++count[category(pair)];
        seen += in_sight(pair);
    }
    static int samples = 0;
    static int sums[4]{};
    static int seen_sum = 0;
    static float worst_ever = 0;
    ++samples;
    seen_sum += seen;
    for (int i = 0; i < 4; ++i) {
        sums[i] += count[i];
    }
    if (!pairs.empty()) {
        worst_ever = std::max(worst_ever, pairs[0].depth);
    }

    int real = 0;
    int still = 0;
    for (size_t i = 0; i < g_boxes.size(); ++i) {
        real += g_boxes[i].kind == car_boxes::REAL;
        still += g_boxes[i].still;
    }
    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    log_line("overlap: real/real %d real/far %d far/far %d parked %d | in view under 200 m %d | cars real %d (parked %d) "
             "far %d | keeping distance %s",
             count[0], count[1], count[2], count[3], seen, real, still, static_cast<int>(g_boxes.size()) - real,
             g_keeping ? "on" : "off");
    log_line("overlap: average of %d looks: real/real %.2f real/far %.2f far/far %.2f parked %.2f in view %.2f | deepest "
             "%.2f m | %.3f ms per frame",
             samples, static_cast<double>(sums[0]) / samples, static_cast<double>(sums[1]) / samples,
             static_cast<double>(sums[2]) / samples, static_cast<double>(sums[3]) / samples,
             static_cast<double>(seen_sum) / samples, static_cast<double>(worst_ever),
             g_space_calls == 0 ? 0.0
                                : static_cast<double>(g_space_ticks) * 1000.0 / static_cast<double>(frequency.QuadPart) /
                                      g_space_calls);
    log_line("overlap: since the last look: slowed %d, lanes sorted %d, lane full %d, net took far %d real %d | parking "
             "places %d, empty for good: in a lane %d, in each other %d",
             g_waits, g_sorted, g_lane_full, g_net_far, g_net_real, static_cast<int>(g_spots.size()), g_spots_blocked,
             g_spots_twins);
    g_space_ticks = 0;
    g_space_calls = g_waits = g_sorted = g_lane_full = g_net_far = g_net_real = 0;

    static constexpr const char *KINDS[] = {"real", "far", "parked"};
    const auto list = cars();
    for (size_t i = 0; i < pairs.size() && i < 5; ++i) {
        const auto &pair = pairs[i];
        const float at[3]{pair.a.x, pair.a.y, pair.a.z};
        char details[2][96]{};
        const box_t *both[]{&pair.a, &pair.b};
        for (int k = 0; k < 2; ++k) {
            const auto &box = *both[k];
            if (box.kind == car_boxes::REAL) {
                void *car = list.begin[box.index];
                std::snprintf(details[k], sizeof(details[k]), "model %d state %d type %d lane %d no %d %.1f m/s%s",
                              g_cars[box.index].model, field<int>(car, 0x15C), field<int>(car, 0x1C4),
                              g_cars[box.index].lane, field<int>(car, 0x16C), static_cast<double>(field<float>(car, 0xD4)),
                              may_leave(car) ? "" : " kept");
            } else if (box.kind == car_boxes::DISTANT) {
                const auto &g = g_ghosts[static_cast<size_t>(box.index)];
                std::snprintf(details[k], sizeof(details[k]), "model %d lane %d next %d %.1f m/s", g.model, g.lane, g.next,
                              static_cast<double>(g.v));
            }
        }
        log_line("overlap:   %s %.2f m at %.0f %.0f %.0f, %.0f m away, %s, cosine %.2f: %s (%s) / %s (%s)",
                 i == 0 ? "worst" : "also", static_cast<double>(pair.depth), static_cast<double>(pair.a.x),
                 static_cast<double>(pair.a.y), static_cast<double>(pair.a.z),
                 static_cast<double>(sight_of(at).distance), in_sight(pair) ? "in view" : "out of view",
                 static_cast<double>(pair.a.fx * pair.b.fx + pair.a.fz * pair.b.fz), KINDS[pair.a.kind], details[0],
                 KINDS[pair.b.kind], details[1]);
    }
}

void update_place(ghost &g, float seconds)
{
    if (g.kind == STANDS || g.lane < 0) {
        return;
    }
    const auto &lane = g_lanes[static_cast<size_t>(g.lane)];
    place_t place{};
    if (g.s <= lane.length || g.next < 0) {
        place = place_on(lane, g.s);
    } else {
        // Curve over the crossing
        const auto a = place_on(lane, lane.length);
        const auto b = place_on(g_lanes[static_cast<size_t>(g.next)], 0.0f);
        const float t = std::clamp((g.s - lane.length) / std::max(g.link, 0.1f), 0.0f, 1.0f);
        const float t2 = t * t;
        const float t3 = t2 * t;
        float length = 0;
        for (int k = 0; k < 3; ++k) {
            const float da = a.dir[k] * g.link;
            const float db = b.dir[k] * g.link;
            place.at[k] = (2 * t3 - 3 * t2 + 1) * a.at[k] + (t3 - 2 * t2 + t) * da + (3 * t2 - 2 * t3) * b.at[k] +
                          (t3 - t2) * db;
            place.dir[k] = (6 * t2 - 6 * t) * (a.at[k] - b.at[k]) + (3 * t2 - 4 * t + 1) * da + (3 * t2 - 2 * t) * db;
            length += place.dir[k] * place.dir[k];
        }
        length = std::max(std::sqrt(length), 0.001f);
        for (float &d : place.dir) {
            d /= length;
        }
    }

    const float keep = std::exp(-seconds * 0.7f);
    const float turn = seconds <= 0 ? 1.0f : 1.0f - std::exp(-seconds * 5.0f);
    float length = 0;
    for (int k = 0; k < 3; ++k) {
        g.shift[k] *= g.kind == DRIVES ? keep : 1.0f;
        g.at[k] = place.at[k] + g.shift[k];
        g.dir[k] += (place.dir[k] * g.way - g.dir[k]) * turn;
        length += g.dir[k] * g.dir[k];
    }
    if (g.kind == WALKS) {
        g.at[0] += place.dir[2] * g.side;
        g.at[2] -= place.dir[0] * g.side;
    }
    length = std::sqrt(length);
    if (length < 0.05f) {  // exactly turned round
        for (int k = 0; k < 3; ++k) {
            g.dir[k] = place.dir[k] * g.way;
        }
    } else {
        for (float &d : g.dir) {
            d /= length;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Lanes around the camera

struct area_t {
    std::vector<int> lanes;
    std::vector<float> sums;
    float total = 0;
    float near_total = 0;  // metres inside the circle of the real figures
    float spacing = 30;    // metres of lane for each figure
};

area_t g_car_area;
area_t g_ped_area;

void look_around(area_t &area, bool walk, float most, float radius, int real)
{
    area.lanes.clear();
    area.sums.clear();
    area.total = area.near_total = 0;
    for (size_t i = 0; i < g_lanes.size(); ++i) {
        const auto &lane = g_lanes[i];
        if (lane.walk != walk || lane.length < (walk ? 8.0f : 12.0f)) {
            continue;
        }
        const float *a = lane.points.data();
        const float *b = &lane.points[lane.points.size() - 3];
        if (std::min(flat_distance(a, g_eye), flat_distance(b, g_eye)) > most + lane.length) {
            continue;
        }
        float inside = 0;
        float close = 0;
        for (float s = 5.0f; s < lane.length; s += 10.0f) {
            const float d = flat_distance(place_on(lane, s).at, g_eye);
            inside += d < most ? 10.0f : 0.0f;
            close += d < radius ? 10.0f : 0.0f;
        }
        if (inside > 0) {
            area.lanes.push_back(static_cast<int>(i));
            area.total += inside;
            area.sums.push_back(area.total);
            area.near_total += close;
        }
    }
    // The density of the real figures goes on outside of their circle. Slowly, so that it does not jump on bridges.
    if (area.near_total > 100.0f && real > 0) {
        const float wanted = std::clamp(area.near_total / (static_cast<float>(real) * 0.85f), walk ? 6.0f : 15.0f,
                                        walk ? 60.0f : 90.0f);
        area.spacing += (wanted - area.spacing) * 0.2f;
    }
}

struct mark_t {
    float s;
    float v;
    float half;  // length
};

std::vector<std::vector<mark_t>> g_marks;  // figures on each lane
std::vector<int> g_marked;

void mark(int lane, float s, float v, float half)
{
    if (lane < 0) {
        return;
    }
    const auto i = static_cast<size_t>(lane);
    if (g_marks.size() < g_lanes.size()) {
        g_marks.resize(g_lanes.size());
    }
    if (g_marks[i].empty()) {
        g_marked.push_back(lane);
    }
    g_marks[i].push_back({s, v, half});
}

void mark_all()
{
    for (const int lane : g_marked) {
        g_marks[static_cast<size_t>(lane)].clear();
    }
    g_marked.clear();
    for (const auto &g : g_ghosts) {
        if (g.kind == STANDS || g.lane < 0) {
            continue;
        }
        const float half = g.kind == DRIVES ? g_sizes[g.model].half_length : 0.3f;
        const float length = g_lanes[static_cast<size_t>(g.lane)].length;
        if (g.kind == DRIVES && g.s > length && g.next >= 0) {
            mark(g.next, g.s - length - g.link, g.v, half);
        } else {
            mark(g.lane, g.s, g.v, half);
        }
    }
    for (const auto &car : g_cars) {
        if (car.active) {
            mark(car.lane, car.s, car.v, g_sizes[car.model >= 0 ? car.model : PARKABLE].half_length);
        }
    }
}

const std::vector<mark_t> &marks_on(int lane)
{
    static const std::vector<mark_t> none;
    return lane < 0 || static_cast<size_t>(lane) >= g_marks.size() ? none : g_marks[static_cast<size_t>(lane)];
}

bool place_free(int lane, float s, float gap)
{
    const auto &marks = marks_on(lane);
    return std::none_of(marks.begin(), marks.end(), [&](const mark_t &m) { return std::fabs(m.s - s) < gap; });
}

// ---------------------------------------------------------------------------------------------
// Movement

bool light_is_green(const float *dir)
{
    const float phase = std::fmod(g_clock, 32.0f);
    return std::fabs(dir[0]) > std::fabs(dir[2]) ? phase < 13.0f : (phase >= 16.0f && phase < 29.0f);
}

void drive(ghost &g, float seconds)
{
    const auto &lane = g_lanes[static_cast<size_t>(g.lane)];
    const float rest = lane.length - g.s;
    const float half = g_sizes[g.model].half_length + 2.2f;
    float room = g.room;
    if (rest > 0) {
        for (const auto &m : marks_on(g.lane)) {
            if (m.s > g.s + 0.01f) {
                room = std::min(room, m.s - g.s - m.half - half);
            }
        }
        if (rest < 60.0f) {
            if (g.next < 0) {
                find_next(g.lane);
                if (const auto &next = g_lanes[static_cast<size_t>(g.lane)].next; !next.empty()) {
                    g.next = next[random_number() % next.size()];
                    const auto a = place_on(lane, lane.length);
                    const auto b = place_on(g_lanes[static_cast<size_t>(g.next)], 0.0f);
                    g.link = std::max(flat_distance(a.at, b.at) *
                                          (a.dir[0] * b.dir[0] + a.dir[2] * b.dir[2] > 0.85f ? 1.0f : 1.15f),
                                      0.5f);
                }
            }
            if (rest > LANE_END - 2.0f && (g.next < 0 || !light_is_green(place_on(lane, lane.length).dir))) {
                room = std::min(room, rest - LANE_END);
            }
        }
    }
    if (g.next >= 0 && rest < 60.0f) {
        const float ahead = rest + g.link;
        for (const auto &m : marks_on(g.next)) {
            if (m.s + ahead > 0.01f) {
                room = std::min(room, m.s + ahead - m.half - half);
            }
        }
    }

    const bool bend = g.next >= 0 && rest < 0 &&
                      std::fabs(g_lanes[static_cast<size_t>(g.next)].length) > 0 && g.link > 0 &&
                      (g.dir[0] * place_on(g_lanes[static_cast<size_t>(g.next)], 0.0f).dir[0] +
                       g.dir[2] * place_on(g_lanes[static_cast<size_t>(g.next)], 0.0f).dir[2]) < 0.8f;
    const float wanted = room <= 0 ? 0.0f : std::min(bend ? 6.0f : g.speed, std::sqrt(2.0f * 3.5f * room));
    g.v += std::clamp(wanted - g.v, -7.0f * seconds, 2.5f * seconds);
    g.v = std::max(g.v, 0.0f);
    const float moved = std::min(g.v * seconds, std::max(room, 0.0f));
    g.s += moved;
    g.room -= moved;

    if (g.next >= 0 && g.s >= lane.length + g.link) {
        g.s -= lane.length + g.link;
        g.lane = g.next;
        g.next = -1;
    }
}

// Other lanes, crossings and parked cars, a third of the cars per frame
void look_around_ghosts(float seconds)
{
    static size_t turn = 0;
    turn = (turn + 1) % 3;
    for (size_t i = turn; i < g_ghosts.size(); i += 3) {
        auto &g = g_ghosts[i];
        if (g.kind != DRIVES || g.dead) {
            continue;
        }
        const bool turning = g.lane >= 0 && g.s > g_lanes[static_cast<size_t>(g.lane)].length;
        g.room = room_for(box_of_ghost(static_cast<int>(i)), g.patience, g.v * g.v / 7.0f + KEEP + 2.5f, turning, g.v,
                          seconds * 3.0f) -
                 KEEP;
    }
}

void walk(ghost &g, float seconds)
{
    const float length = g_lanes[static_cast<size_t>(g.lane)].length;
    g.s += g_ped_speed * g.v * g.way * seconds;
    if (g.s < 1.0f) {
        g.s = 1.0f;
        g.way = 1.0f;
    } else if (g.s > length - 1.0f) {
        g.s = length - 1.0f;
        g.way = -1.0f;
    }
}

bool any_look(ghost &g)
{
    if (g.kind == WALKS) {
        const auto list = peds();
        for (int tries = 0; tries < 12 && list.size > 0; ++tries) {
            const auto &ped = g_peds[random_number() % static_cast<uint32_t>(list.size)];
            if (ped.look != 0) {
                g.look = ped.look;
                return true;
            }
        }
        return false;
    }
    const auto list = cars();
    for (int tries = 0; tries < 12 && list.size > 0; ++tries) {
        const auto &car = g_cars[random_number() % static_cast<uint32_t>(list.size)];
        if (car.model >= 0 && car.seed >= 0) {
            g.model = static_cast<uint8_t>(car.model);
            g.seed = static_cast<uint8_t>(car.seed);
            return true;
        }
    }
    return false;
}

void populate(const area_t &area, bool walks, bool everywhere)
{
    if (area.lanes.empty()) {
        return;
    }
    // Close to the camera there may only be as many as the game has real figures for.
    const float radius = walks ? g_circle.ped_radius : g_circle.car_radius;
    const int near_most = (walks ? g_circle.peds : g_circle.cars) * 85 / 100;
    int near_count = static_cast<int>(
        walks ? std::count_if(std::begin(g_peds), std::end(g_peds), [](const real_ped &ped) { return ped.active; })
              : std::count_if(std::begin(g_cars), std::end(g_cars), [](const real_car &car) { return car.active; }));
    int count = near_count;
    for (const auto &g : g_ghosts) {
        if (!g.dead && g.kind == (walks ? WALKS : DRIVES)) {
            ++count;
            near_count += flat_distance(g.at, g_eye) < radius;
        }
    }
    const int goal =
        std::min(walks ? g_cfg.max_peds : g_cfg.max_cars, static_cast<int>(area.total / std::max(area.spacing, 1.0f)));
    const float gap = walks ? 3.0f : 12.0f;
    int missing = std::min(goal - count, everywhere ? 2000 : 4);
    for (int tries = everywhere ? missing * 6 : 12; tries > 0 && missing > 0; --tries) {
        const float at = random_share() * area.total;
        const auto it = std::lower_bound(area.sums.begin(), area.sums.end(), at);
        if (it == area.sums.end()) {
            continue;
        }
        const int index = area.lanes[static_cast<size_t>(it - area.sums.begin())];
        const auto &lane = g_lanes[static_cast<size_t>(index)];
        const auto most = std::max(1.0f, std::ceil(lane.length / area.spacing * 1.3f));
        if (static_cast<float>(marks_on(index).size()) >= most) {
            continue;
        }

        ghost g;
        g.kind = walks ? WALKS : DRIVES;
        g.lane = index;
        g.s = 2.0f + random_share() * std::max(lane.length - (walks ? 4.0f : LANE_END + 4.0f), 0.0f);
        g.rank = random_share();
        g.way = walks && (random_number() & 1) != 0 ? -1.0f : 1.0f;
        g.side = walks ? (random_share() - 0.5f) * 2.0f : 0.0f;
        g.speed = walks ? 0.0f : 7.5f + random_share() * 5.0f;
        g.v = walks ? 0.85f + random_share() * 0.3f : g.speed;
        update_place(g, 0.0f);
        const auto sight = sight_of(g.at);
        if (sight.distance > (walks ? g_cfg.ped_distance : g_cfg.car_distance) + 15.0f || !place_free(index, g.s, gap) ||
            (sight.distance < radius && near_count >= near_most) ||
            (!everywhere && !unnoticed(g.at, g.rank, walks)) || !any_look(g)) {
            continue;
        }
        if (!walks && g_cfg.keep && !box_free(box_at(g.model, g.at, g.dir), 2.0f, 0.3f)) {
            continue;
        }
        g_ghosts.push_back(g);
        if (!walks) {
            g_boxes.add(box_of_ghost(static_cast<int>(g_ghosts.size()) - 1));
        }
        mark(index, g.s, g.v, walks ? 0.3f : g_sizes[g.model].half_length);
        near_count += sight.distance < radius;
        ++g_count.made;
        --missing;
    }
}

void remove_far()
{
    for (auto &g : g_ghosts) {
        const bool walks = g.kind == WALKS;
        const auto sight = sight_of(g.at);
        const float most = (walks ? g_cfg.ped_distance : g_cfg.car_distance) + 40.0f;
        // Cars without a way on, and those that came off their lane
        const bool stuck = g.kind == STANDS || (!walks && g.next < 0 && g.v < 0.1f &&
                                                g.s > g_lanes[static_cast<size_t>(g.lane)].length - LANE_END - 1.0f &&
                                                g_lanes[static_cast<size_t>(g.lane)].next.empty());
        // The hero could run through a picture. Behind him it goes, in front of him it waits for a real figure.
        const bool in_the_way = sight.distance < 40.0f && !sight.seen;
        if (sight.distance > most || in_the_way || (stuck && unnoticed(g.at, g.rank, walks))) {
            g.dead = true;
            ++g_count.removed;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Real figures

void look_at_cars(float seconds)
{
    const auto list = cars();
    for (int i = 0; i < static_cast<int>(std::size(g_cars)); ++i) {
        auto &car = g_cars[i];
        void *spawner = i < list.size ? list.begin[i] : nullptr;
        void *actor = actor_of(spawner);
        if (actor == nullptr) {
            car = {};
            continue;
        }
        const int model = field<int>(spawner, 0x64);
        car.model = model >= 0 && model < MODELS ? model : -1;
        if (car.model >= 0) {
            measure(car.model, actor);
        }
        const bool before = car.active;
        car.active = !is_free(spawner);
        car.lane = -1;
        if (!car.active) {
            g_patience[i] = {};
            continue;
        }
        const float *matrix = placement(actor);
        if (seconds > 0) {
            car.v = before ? std::min(flat_distance(car.at, matrix + 12) / seconds, 20.0f) : 0.0f;
        }
        std::memcpy(car.at, matrix + 12, sizeof(car.at));
        if (field<uint32_t>(spawner, 0x228) != 0) {
            continue;  // parked
        }
        if (const auto it = g_lane_of.find(field<void *>(spawner, 0x140)); it != g_lane_of.end()) {
            const auto &lane = g_lanes[static_cast<size_t>(it->second)];
            const float away = project(lane, car.at, car.s);
            if (away < 6.0f) {
                car.lane = it->second;
            }
            if (away < 1.5f && car.model >= 0 && matrix[5] > 0.97f && car.s > 2.0f && car.s < lane.length - 2.0f) {
                g_car_height[car.model].add(car.at[1] - place_on(lane, car.s).at[1]);
            }
        }
    }
}

void look_at_peds(float seconds)
{
    const auto list = peds();
    for (int i = 0; i < static_cast<int>(std::size(g_peds)); ++i) {
        auto &ped = g_peds[i];
        void *spawner = i < list.size ? list.begin[i] : nullptr;
        void *actor = actor_of(spawner);
        if (actor == nullptr) {
            ped = {};
            continue;
        }
        ped.look = look_of_ped(spawner, actor);
        const bool active = !is_free(spawner);
        if (active) {
            const float *matrix = placement(actor);
            const float moved = flat_distance(ped.at, matrix + 12);
            const float speed = seconds > 0 ? moved / seconds : 0.0f;
            ped.walking = ped.active && speed > 0.6f && speed < 2.6f && matrix[5] > 0.97f;
            if (ped.walking) {
                g_ped_speed += (speed - g_ped_speed) * 0.002f;
            }
            std::memcpy(ped.at, matrix + 12, sizeof(ped.at));
            if (ped.walking && g_ped_height.samples < 400) {
                if (const auto it = g_lane_of.find(field<void *>(spawner, 0x10)); it != g_lane_of.end()) {
                    float s = 0;
                    const auto &lane = g_lanes[static_cast<size_t>(it->second)];
                    if (project(lane, ped.at, s) < 2.0f) {
                        g_ped_height.add(ped.at[1] - place_on(lane, s).at[1]);
                    }
                }
            }
        } else {
            ped.walking = false;
        }
        ped.active = active;
    }
}

// The game lets new cars and pedestrians fade in. These were there before.
void show_at_once(void *spawner, void *actor, bool car)
{
    field<uint8_t>(actor, 0x2E) = 0xFF;
    if (car) {
        field<uint8_t>(spawner, 0x20C) = 0xFF;
        this_call<void>(0x006C68D0, static_cast<uint8_t *>(spawner) + 0xC, 1.0f);
    }
}

using spawn_t = void(__fastcall *)(void *, void *, float, float, float, float, float, float, void *, int, int, int);

// First entry in the table of the cars
void __fastcall car_appears(void *car, void *, float x, float y, float z, float dx, float dy, float dz, void *lane,
                            int segment, int waiting, int moving)
{
    const bool ours = g_pick >= 0 && g_pick_car == car && g_pick < static_cast<int>(g_ghosts.size());
    g_next_seed = ours ? g_ghosts[static_cast<size_t>(g_pick)].seed : -1;
    reinterpret_cast<spawn_t>(0x006D9070)(car, nullptr, x, y, z, dx, dy, dz, lane, segment, waiting, moving);
    g_next_seed = -1;
    if (!ours) {
        return;
    }

    auto &g = g_ghosts[static_cast<size_t>(g_pick)];
    // Its speed, not the wanted one: it may stand in a queue.
    field<float>(car, 0xD4) = g_cfg.keep ? g.v : g.speed;
    if (void *actor = actor_of(car); actor != nullptr) {
        show_at_once(car, actor, true);
    }
    g.dead = true;
    if (g_cfg.keep) {
        if (const int index = index_in(cars(), car); index >= 0) {
            box_t box = box_of_ghost(g_pick);
            box.kind = car_boxes::REAL;
            box.index = index;
            box.id = static_cast<uint32_t>(index) + 1;
            g_boxes.add(box);
            g_patience[index] = {};
            auto &real = g_cars[index];
            real.active = true;
            std::memcpy(real.at, g.at, sizeof(real.at));
            real.lane = g.lane;
            real.s = g.s;
            real.v = g.v;
        }
        sort_lane(lane);
    }
    g_pick = -1;
    // It points to the entry here. Without it the search of the game begins at the start of its list.
    var<void *>(0x0096C9B4) = nullptr;

    const float distance = flat_distance(g.at, g_eye);
    ++g_count.car_to_real;
    g_count.car_to_real_near = std::min(g_count.car_to_real_near, distance);
    g_count.car_to_real_far = std::max(g_count.car_to_real_far, distance);
}

void car_becomes_drawn(void *car)
{
    void *actor = actor_of(car);
    const int index = index_in(cars(), car);
    if (actor == nullptr || index < 0 || g_cars[index].model < 0 || g_cars[index].seed < 0) {
        return;
    }
    for (auto &spot : g_spots) {
        if (spot.car == car) {
            spot.car = nullptr;
            spot.taken = false;
            return;
        }
    }

    const float *matrix = placement(actor);
    const auto sight = sight_of(matrix + 12);
    if (matrix[5] < 0.9f || sight.distance < 45.0f || g_ghosts.size() >= 4000) {
        return;
    }

    ghost g;
    g.model = static_cast<uint8_t>(g_cars[index].model);
    g.seed = static_cast<uint8_t>(g_cars[index].seed);
    g.rank = random_share();
    std::memcpy(g.at, matrix + 12, sizeof(g.at));
    std::memcpy(g.dir, matrix + 8, sizeof(g.dir));

    float away = 1.0e9f;
    if (const auto it = g_lane_of.find(field<void *>(car, 0x140)); it != g_lane_of.end()) {
        away = project(g_lanes[static_cast<size_t>(it->second)], g.at, g.s);
        g.lane = it->second;
    }
    if (away > 8.0f) {
        for (const int candidate : g_car_area.lanes) {
            const auto &lane = g_lanes[static_cast<size_t>(candidate)];
            if (flat_distance(lane.points.data(), g.at) > lane.length + 10.0f) {
                continue;
            }
            float s = 0;
            const float d = project(lane, g.at, s);
            const auto place = place_on(lane, s);
            if (d < away && place.dir[0] * g.dir[0] + place.dir[2] * g.dir[2] > 0.5f) {
                away = d;
                g.lane = candidate;
                g.s = s;
            }
        }
    }
    if (away > 12.0f) {
        g.kind = STANDS;
        g.lane = -1;
        g.at[1] -= g_car_height[g.model].value;
    } else {
        const auto place = place_on(g_lanes[static_cast<size_t>(g.lane)], g.s);
        for (int k = 0; k < 3; ++k) {
            g.shift[k] = g.at[k] - place.at[k];
        }
        g.shift[1] = 0.0f;
        g.at[1] = place.at[1];
        // The wanted speed, the present one may be that of a queue
        g.speed = std::clamp(g_cfg.keep ? 20.0f * field<float>(car, 0x1B8) : std::fabs(field<float>(car, 0xD4)), 6.0f, 14.0f);
        g.v = std::min(g_cars[index].v, 14.0f);
    }
    g.wait = 3.0f;  // otherwise the same car is taken back at once
    g.last_alpha = 1.0f;
    g_ghosts.push_back(g);
    g_boxes.add(box_of_ghost(static_cast<int>(g_ghosts.size()) - 1));
    ++g_count.car_to_drawn;
}

// Second entry in the table of the cars
void __fastcall car_leaves(void *car, void *)
{
    if (g_running && g_presence > 0.0f && !g_no_picture && !is_free(car) && may_leave(car)) {
        car_becomes_drawn(car);
    }
    if (const int index = index_in(cars(), car); index >= 0 && index < static_cast<int>(std::size(g_cars))) {
        g_cars[index].active = false;
    }
    this_call<void>(0x006D1DB0, car);
}

void __fastcall ped_leaves(void *ped, void *)
{
    void *actor = actor_of(ped);
    if (g_running && g_cfg.peds && g_presence > 0.0f && !is_free(ped) && may_leave(ped) && actor != nullptr) {
        const float *matrix = placement(actor);
        const auto sight = sight_of(matrix + 12);
        const auto it = g_lane_of.find(field<void *>(ped, 0x10));
        const int index = index_in(peds(), ped);
        float s = 0;
        if (index >= 0 && it != g_lane_of.end() && matrix[5] > 0.9f && sight.distance > 40.0f && g_ghosts.size() < 4000) {
            const auto &lane = g_lanes[static_cast<size_t>(it->second)];
            const float away = project(lane, matrix + 12, s);
            if (away < 6.0f && lane.walk) {
                ghost g;
                const auto place = place_on(lane, s);
                g.kind = WALKS;
                g.look = look_of_ped(ped, actor);
                g.lane = it->second;
                g.s = s;
                g.v = 0.95f + random_share() * 0.1f;
                g.rank = random_share();
                g.way = matrix[8] * place.dir[0] + matrix[10] * place.dir[2] >= 0 ? 1.0f : -1.0f;
                g.side = (matrix[12] - place.at[0]) * place.dir[2] - (matrix[14] - place.at[2]) * place.dir[0];
                g.donor = index;
                g.last_alpha = 1.0f;
                update_place(g, 0.0f);
                std::memcpy(g.dir, matrix + 8, sizeof(g.dir));
                g_ghosts.push_back(g);
                ++g_count.ped_to_drawn;
            }
        }
    }
    this_call<void>(0x006CA8F0, ped);
}

// The search of the game for a free parking place around the camera
void *__cdecl find_parking()
{
    g_spot_pick = -1;
    if (!cars_on() || !g_cfg.parked) {
        return reinterpret_cast<void *(__cdecl *)()>(0x006BC150)();
    }
    float best = g_covered ? 90.0f : 70.0f;
    for (size_t i = 0; i < g_spots.size(); ++i) {
        const auto &spot = g_spots[i];
        if (!spot.used || spot.car != nullptr || spot.slot < 0 || spot.wait > 0) {
            continue;
        }
        const float distance = flat_distance(spot.matrix + 12, g_eye);
        if (distance < best) {
            const auto *slots = var<const uint32_t *>(0x0095A0D0);
            void *marker = slots == nullptr ? nullptr : reinterpret_cast<void *>(slots[spot.slot * 2]);
            if (marker != nullptr && marker == spot.marker && field<uint32_t>(marker, 0) == 0x00885DB8 &&
                (field<uint32_t>(marker, 4) & 0x2000) == 0) {
                best = distance;
                g_spot_pick = static_cast<int>(i);
            }
        }
    }
    return g_spot_pick < 0 ? nullptr : g_spots[static_cast<size_t>(g_spot_pick)].marker;
}

// "In the picture and closer than 50 m"
uint8_t __cdecl parking_in_view(void **marker, float share)
{
    return g_spot_pick >= 0 ? 0 : reinterpret_cast<uint8_t(__cdecl *)(void **, float)>(0x006DA630)(marker, share);
}

void __fastcall park_car(void *car, void *, void *marker)
{
    const bool ours = g_spot_pick >= 0 && g_spots[static_cast<size_t>(g_spot_pick)].marker == marker;
    g_next_seed = ours ? g_spots[static_cast<size_t>(g_spot_pick)].seed : -1;
    this_call<void>(0x006D8F20, car, marker);
    g_next_seed = -1;
    if (ours) {
        auto &spot = g_spots[static_cast<size_t>(g_spot_pick)];
        spot.car = car;
        if (void *actor = actor_of(car); actor != nullptr) {
            show_at_once(car, actor, true);
        }
        ++g_count.parked_to_real;
    }
    g_spot_pick = -1;
}

// Places of the parked cars, a part of the entity list per call
void scan_spots(float seconds)
{
    const auto *slots = var<const uint32_t *>(0x0095A0D0);
    if (slots == nullptr) {
        return;
    }
    const int SLOTS = MAX_ENTITIES;
    for (int i = 0; i < 512; ++i, ++g_slot) {
        if (g_slot >= SLOTS) {
            g_slot = 0;
            for (auto &spot : g_spots) {
                if (spot.turn != g_turn) {
                    spot.slot = -1;
                    spot.marker = nullptr;
                }
            }
            ++g_turn;
        }
        void *entity = reinterpret_cast<void *>(slots[g_slot * 2]);
        if (entity == nullptr || field<uint32_t>(entity, 0) != 0x00885DB8) {
            continue;
        }
        const float *matrix = placement(entity);
        uint64_t key = 0xCBF29CE484222325ULL;
        for (const int k : {12, 13, 14}) {
            key = (key ^ static_cast<uint64_t>(static_cast<int64_t>(std::floor(matrix[k] * 4.0f)))) * 0x100000001B3ULL;
            key ^= key >> 31;
        }
        auto it = g_spot_keys.find(key);
        if (it == g_spot_keys.end()) {
            if (g_spots.size() >= 8000) {
                continue;
            }
            spot_t spot{};
            std::memcpy(spot.matrix, matrix, sizeof(spot.matrix));
            spot.used = (key >> 8) % 100 < 60;
            spot.seed = static_cast<uint8_t>((key >> 20) % SEEDS);
            spot.rank = static_cast<float>((key >> 32) & 0xFFFF) / 65536.0f;
            it = g_spot_keys.emplace(key, static_cast<int>(g_spots.size())).first;
            g_spots.push_back(spot);
            box_t box = box_at(PARKABLE, spot.matrix + 12, spot.matrix + 8);
            box.kind = car_boxes::PARKED;
            box.still = true;
            box.index = it->second;
            box.id = PARKED_ID + static_cast<uint32_t>(it->second);
            g_spot_boxes.add(box);
            check_spot(static_cast<size_t>(it->second));
        }
        auto &spot = g_spots[static_cast<size_t>(it->second)];
        spot.slot = g_slot;
        spot.marker = entity;
        spot.turn = g_turn;
        spot.taken = spot.car == nullptr && (field<uint32_t>(entity, 4) & 0x2000) != 0;
    }

    const auto list = cars();
    for (auto &spot : g_spots) {
        spot.wait = std::max(spot.wait - seconds, 0.0f);
        if (spot.car == nullptr) {
            continue;
        }
        const int index = index_in(list, spot.car);
        if (index < 0 || !g_cars[index].active || field<uint32_t>(spot.car, 0x228) == 0) {
            spot.car = nullptr;
        } else if (g_parked_height.samples < 400 && flat_distance(g_cars[index].at, spot.matrix + 12) < 0.5f) {
            g_parked_height.add(g_cars[index].at[1] - spot.matrix[13]);
        }
    }
}

// Real cars are needed near the camera. Parked ones go back early, and if the list is used up the farthest one does.
void release_cars()
{
    static float pause = 0;
    pause -= 0.01f;
    const auto list = cars();
    if (pause > 0 || list.size == 0) {
        return;
    }

    int farthest = -1;
    float distance = 0;
    bool any_free = false;
    for (int i = 0; i < list.size; ++i) {
        void *car = list.begin[i];
        any_free |= is_free(car) && may_leave(car);
        if (!g_cars[i].active || !may_leave(car) || field<int>(car, 0x224) > 0) {
            continue;
        }
        const float d = flat_distance(g_cars[i].at, g_eye);
        const bool parked = field<uint32_t>(car, 0x228) != 0;
        if (parked && d > 90.0f) {
            farthest = i;
            distance = 1.0e9f;
            break;
        }
        if (d > distance) {
            farthest = i;
            distance = d;
        }
    }
    if (farthest < 0) {
        return;
    }
    if (distance < 1.0e8f) {
        float needed = 1.0e9f;
        for (const auto &g : g_ghosts) {
            if (g.kind == DRIVES && !g.dead) {
                needed = std::min(needed, flat_distance(g.at, g_eye));
            }
        }
        if (any_free || distance < 95.0f || needed > 75.0f) {
            return;
        }
    }
    void *car = list.begin[farthest];
    if (actor_of(car) != nullptr) {
        virtual_call<void>(car, 4);
        this_call<void>(0x006BC200, car);  // away from the street, as after 0x006D823A
        ++g_count.released;
    }
    pause = 0.05f;
}

// ---------------------------------------------------------------------------------------------
// Drawing

struct part_t {
    void *mesh;
    float relative[16];
    uint32_t params[8];
    const void *params_at;  // for the short way, which keeps the address
    void *shaders;
    const float *bones;     // of this picture, relative to the figure
    int bone_count;
    bool quick;
    float radius;
};

struct figure_t {
    std::vector<part_t> parts;
    float hand = 1;  // right = up x forward, or the other way round
    bool valid = false;
};

figure_t *g_capture = nullptr;
float g_capture_root[16]{};

constexpr int BONES = 12000;
float *g_bones = nullptr;  // two pictures
int g_bone_side = 0;
int g_bone_used = 0;

float *take_bones(int count)
{
    if (g_bones == nullptr) {
        g_bones = static_cast<float *>(VirtualAlloc(nullptr, BONES * 2 * 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    }
    if (g_bones == nullptr || count <= 0 || g_bone_used + count > BONES) {
        return nullptr;
    }
    float *bones = g_bones + (g_bone_side * BONES + g_bone_used) * 16;
    g_bone_used += count;
    return bones;
}

void multiply(const float *a, const float *b, float *out)
{
    for (int row = 0; row < 4; ++row) {
        const float *r = a + row * 4;
        const float w = row == 3 ? 1.0f : 0.0f;
        for (int k = 0; k < 3; ++k) {
            out[row * 4 + k] = r[0] * b[k] + r[1] * b[4 + k] + r[2] * b[8 + k] + w * b[12 + k];
        }
        out[row * 4 + 3] = w;
    }
}

// Only for turned and moved matrices
void invert(const float *m, float *out)
{
    for (int row = 0; row < 3; ++row) {
        for (int k = 0; k < 3; ++k) {
            out[row * 4 + k] = m[k * 4 + row];
        }
        out[row * 4 + 3] = 0.0f;
    }
    for (int k = 0; k < 3; ++k) {
        out[12 + k] = -(m[12] * m[k * 4] + m[13] * m[k * 4 + 1] + m[14] * m[k * 4 + 2]);
    }
    out[15] = 1.0f;
}

void keep_part(void *mesh, const float *matrix, const uint32_t *params, void **shaders, bool quick)
{
    if (mesh == nullptr || matrix == nullptr || params == nullptr || shaders == nullptr || g_capture->parts.size() >= 48) {
        return;
    }
    part_t part{};
    part.mesh = mesh;
    float inverse[16];
    invert(g_capture_root, inverse);
    multiply(matrix, inverse, part.relative);
    std::memcpy(part.params, params, sizeof(part.params));
    part.params_at = params;
    part.shaders = *shaders;
    part.quick = quick;
    part.radius = field<float>(mesh, 0x30);
    if ((params[0] & 4) != 0) {
        const auto count = static_cast<int>(params[1]);
        const auto *source = reinterpret_cast<const float *>(params[2]);
        float *bones = source == nullptr || count > 256 ? nullptr : take_bones(count);
        if (bones == nullptr) {
            return;
        }
        for (int i = 0; i < count; ++i) {
            multiply(source + i * 16, inverse, bones + i * 16);
        }
        part.bones = bones;
        part.bone_count = count;
    }
    g_capture->parts.push_back(part);
}

using add_t = void(__cdecl *)(void *, const void *, void *, void *);
add_t g_add_figure = nullptr;  // 0x004F9BB3
add_t g_add_other = nullptr;   // 0x004E3857
add_t g_add_quick = nullptr;   // 0x004E35A6

void __cdecl add_figure(void *mesh, const void *matrix, void *params, void *shaders)
{
    if (g_capture == nullptr) {
        g_add_figure(mesh, matrix, params, shaders);
        return;
    }
    keep_part(mesh, static_cast<const float *>(matrix), static_cast<const uint32_t *>(params),
              static_cast<void **>(shaders), false);
}

void __cdecl add_other(void *mesh, const void *matrix, void *params, void *shaders)
{
    if (g_capture == nullptr) {
        g_add_other(mesh, matrix, params, shaders);
        return;
    }
    keep_part(mesh, static_cast<const float *>(matrix), static_cast<const uint32_t *>(params),
              static_cast<void **>(shaders), false);
}

void __cdecl add_quick(void *mesh, const void *matrix, void *params, void *shaders)
{
    if (g_capture == nullptr) {
        g_add_quick(mesh, matrix, params, shaders);
        return;
    }
    keep_part(mesh, static_cast<const float *>(matrix), static_cast<const uint32_t *>(params),
              static_cast<void **>(shaders), true);
}

// Lets the figure draw itself into the list
void capture(figure_t &figure, void *spawner, void *actor, bool car, float alpha)
{
    figure.parts.clear();
    figure.valid = false;
    const float *root = placement(actor);
    std::memcpy(g_capture_root, root, sizeof(g_capture_root));
    const float *r = g_capture_root;
    figure.hand = (r[5] * r[10] - r[6] * r[9]) * r[0] + (r[6] * r[8] - r[4] * r[10]) * r[1] +
                              (r[4] * r[9] - r[5] * r[8]) * r[2] <
                          0
                      ? -1.0f
                      : 1.0f;

    // Free figures are switched off, with all their parts. 0x40000: shadow of the game, on the ground of the original.
    constexpr uint32_t ACTIVE = 0x100;
    constexpr uint32_t VISIBLE = 0x200;
    auto &flags = field<uint32_t>(actor, 4);
    const uint32_t old_flags = flags;
    flags = (flags | VISIBLE) & ~0x40000u;

    static uint32_t member_flags[256];
    auto **members = field<void **>(actor, 0xC0);
    const int count = members == nullptr ? 0 : std::min<int>(field<uint16_t>(actor, 0xC4), 256);
    const bool idle = is_free(spawner);
    for (int i = 0; idle && i < count; ++i) {
        if (members[i] != nullptr) {
            member_flags[i] = field<uint32_t>(members[i], 4);
            field<uint32_t>(members[i], 4) |= ACTIVE;
        }
    }
    const uint8_t shown = car ? field<uint8_t>(spawner, 0x20C) : 0xFF;
    if (shown != 0xFF) {
        this_call<void>(0x006C68D0, static_cast<uint8_t *>(spawner) + 0xC, 1.0f);
    }

    g_capture = &figure;
    virtual_call<void>(actor, 0x1AC, alpha);
    g_capture = nullptr;

    if (shown != 0xFF) {
        this_call<void>(0x006C68D0, static_cast<uint8_t *>(spawner) + 0xC, static_cast<float>(shown) / 255.0f);
    }
    for (int i = 0; idle && i < count; ++i) {
        if (members[i] != nullptr) {
            field<uint32_t>(members[i], 4) =
                (field<uint32_t>(members[i], 4) & ~ACTIVE) | (member_flags[i] & ACTIVE);
        }
    }
    flags = (flags & ~(VISIBLE | 0x40000u)) | (old_flags & (VISIBLE | 0x40000u));
    figure.valid = !figure.parts.empty();
    ++g_count.captures;
}

struct slot_figure {
    figure_t figure;
    uint32_t picture = 0;
};

uint32_t g_picture = 0;
slot_figure g_car_figures[MODELS * SEEDS][ALPHA_STEPS];
std::unordered_map<uint64_t, slot_figure> g_ped_figures;
slot_figure g_poses[128];

const figure_t *car_figure(int model, int seed, int step)
{
    auto &slot = g_car_figures[model * SEEDS + seed][step];
    if (slot.picture == g_picture) {
        return slot.figure.valid ? &slot.figure : nullptr;
    }
    slot.picture = g_picture;
    slot.figure.valid = false;
    const auto list = cars();
    int best = -1;
    for (int i = 0; i < list.size; ++i) {
        if (g_cars[i].model == model && g_cars[i].seed == seed && actor_of(list.begin[i]) != nullptr) {
            // One that drives: its wheels turn. Not the ones the player bent.
            const bool drives = !is_free(list.begin[i]) && field<uint8_t>(list.begin[i], 0x20C) == 0xFF &&
                                may_leave(list.begin[i]);
            if (best < 0 || drives) {
                best = i;
            }
            if (drives) {
                break;
            }
        }
    }
    if (best >= 0) {
        capture(slot.figure, list.begin[best], actor_of(list.begin[best]), true,
                static_cast<float>(step + 1) / ALPHA_STEPS);
    }
    return slot.figure.valid ? &slot.figure : nullptr;
}

// If no real car has this colour at the moment, any other one of the model
const figure_t *some_car_figure(int model, int seed, int step)
{
    for (int i = 0; i < SEEDS; ++i) {
        if (const auto *figure = car_figure(model, (seed + i) % SEEDS, step); figure != nullptr) {
            return figure;
        }
    }
    return nullptr;
}

const figure_t *ped_figure(uint64_t look, int step)
{
    auto &slot = g_ped_figures[look * ALPHA_STEPS + static_cast<uint64_t>(step)];
    if (slot.picture == g_picture) {
        return slot.figure.valid ? &slot.figure : nullptr;
    }
    slot.picture = g_picture;
    slot.figure.valid = false;
    const auto list = peds();
    int best = -1;
    for (int i = 0; i < list.size; ++i) {
        if (g_peds[i].look == look && actor_of(list.begin[i]) != nullptr && (best < 0 || g_peds[i].walking)) {
            best = i;
        }
    }
    if (best >= 0) {
        capture(slot.figure, list.begin[best], actor_of(list.begin[best]), false,
                static_cast<float>(step + 1) / ALPHA_STEPS);
    }
    return slot.figure.valid ? &slot.figure : nullptr;
}

const figure_t *pose_of(int index)
{
    auto &slot = g_poses[index];
    if (slot.picture != g_picture) {
        slot.picture = g_picture;
        slot.figure.valid = false;
        const auto list = peds();
        if (void *actor = index < list.size ? actor_of(list.begin[index]) : nullptr; actor != nullptr) {
            capture(slot.figure, list.begin[index], actor, false, 1.0f);
        }
    }
    return slot.figure.valid ? &slot.figure : nullptr;
}

void build_matrix(const float *at, const float *dir, float height, float hand, float *m)
{
    const float flat = std::max(std::sqrt(dir[0] * dir[0] + dir[2] * dir[2]), 0.001f);
    const float right[3]{dir[2] / flat * hand, 0.0f, -dir[0] / flat * hand};
    m[0] = right[0];
    m[1] = right[1];
    m[2] = right[2];
    m[4] = (dir[1] * right[2] - dir[2] * right[1]) * hand;
    m[5] = (dir[2] * right[0] - dir[0] * right[2]) * hand;
    m[6] = (dir[0] * right[1] - dir[1] * right[0]) * hand;
    m[8] = dir[0];
    m[9] = dir[1];
    m[10] = dir[2];
    m[12] = at[0];
    m[13] = at[1] + height;
    m[14] = at[2];
    m[3] = m[7] = m[11] = 0.0f;
    m[15] = 1.0f;
}

bool in_picture(const float *at, float radius)
{
    // As at 0x00770540: middle, 1, radius, flags. -1 = outside
    return reinterpret_cast<int(__cdecl *)(float, float, float, float, float, uint32_t)>(0x0076F3E0)(
               at[0], at[1] + 0.8f, at[2], 1.0f, radius, 0) != -1;
}

bool list_has_room()
{
    const uint32_t used = var<uint32_t>(0x00971F0C) - var<uint32_t>(0x00971F08);
    const uint32_t size = var<uint32_t>(0x00971F10);
    if (used > (size > 0x40000 ? size / 4 * 3 : 0xE0000u)) {
        g_count.list_full = true;
        return false;
    }
    return true;
}

void emit(const figure_t &figure, const figure_t *pose, const float *matrix, float distance)
{
    for (const auto &part : figure.parts) {
        if (distance > SMALL_PARTS && part.radius < 0.7f && figure.parts.size() > 1) {
            continue;
        }
        float world[16];
        multiply(part.relative, matrix, world);
        void *shaders = part.shaders;
        if (part.quick) {
            reinterpret_cast<add_t>(0x00507690)(part.mesh, world, const_cast<void *>(part.params_at), &shaders);
        } else {
            uint32_t params[8];
            std::memcpy(params, part.params, sizeof(params));
            if (part.bones != nullptr) {
                const float *source = part.bones;
                if (pose != nullptr) {
                    for (const auto &other : pose->parts) {
                        if (other.bones != nullptr && other.bone_count == part.bone_count) {
                            source = other.bones;
                            break;
                        }
                    }
                }
                float *bones = take_bones(part.bone_count);
                if (bones == nullptr) {
                    return;
                }
                for (int i = 0; i < part.bone_count; ++i) {
                    multiply(source + i * 16, matrix, bones + i * 16);
                }
                params[2] = reinterpret_cast<uint32_t>(bones);
            }
            reinterpret_cast<add_t>(0x00770360)(part.mesh, world, params, &shaders);
        }
        ++g_count.meshes;
    }
}

// Behind a house or a roof? Then it is not drawn, and its place among the drawn ones goes to another figure.
bool behind(hidden::sight &sight, const float *at, float forward_x, float forward_z, int model, float distance)
{
    if (model < 0) {
        return hidden::behind(sight, at, forward_x, forward_z, 0.5f, 0.5f, 2.1f, distance);
    }
    const auto &size = g_sizes[model < MODELS ? model : PARKABLE];
    return hidden::behind(sight, at, forward_x, forward_z, size.half_length + std::fabs(size.forward), size.half_width + 0.15f,
                          size.half_length > 2.7f ? 3.6f : 2.2f, distance);
}

// Test help: with Log=1 the file far_hide_off.txt beside the game switches the test for hidden figures off while it is there.
bool hiding()
{
    static bool off = false;
    if (g_cfg.log && g_picture % 8 == 0) {
        static const std::string path = modern_ini::exe_dir() + "far_hide_off.txt";
        const bool now = GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
        if (now != off) {
            off = now;
            log_line("  far: figures behind houses are %s", off ? "drawn" : "left out");
        }
    }
    return g_cfg.hide && !off;
}

struct candidate_t {
    float distance;
    float alpha;
    int index;  // negative: parked, -1 - index
};

void draw(void *view)
{
    if (g_presence <= 0.01f || view == nullptr || (g_ghosts.empty() && g_spots.empty())) {
        return;
    }
    const auto list = cars();
    if (list.size == 0) {
        return;
    }
    // Pictures without entities of the city (panels of the comic scenes), same test as 0x00530900
    if (auto *panel = reinterpret_cast<void *(__cdecl *)()>(0x00738CB0)();
        panel != nullptr && field<void *>(panel, 4) != nullptr && (field<uint8_t>(panel, 0) & 0x20) == 0) {
        return;
    }

    const int64_t start = ticks();
    ++g_picture;
    g_bone_side ^= 1;
    g_bone_used = 0;
    g_count.drawn_cars = g_count.drawn_peds = g_count.meshes = g_count.close = 0;
    g_count.farthest = 0;
    g_count.nearest = 1.0e9f;

    float eye[3];
    std::memcpy(eye, placement(view) + 12, sizeof(eye));
    static std::vector<candidate_t> candidates;
    candidates.clear();
    hidden::begin(hiding(), eye, g_cfg.log);
    for (size_t i = 0; i < g_ghosts.size(); ++i) {
        auto &g = g_ghosts[i];
        const bool walks = g.kind == WALKS;
        const float distance = flat_distance(g.at, eye);
        const float alpha = g.dead ? 0.0f : alpha_at(distance, g.rank, walks);
        const float before = std::max(g.last_alpha, 0.0f);
        g.last_alpha = alpha;
        if (alpha > 0.05f && in_picture(g.at, walks ? 1.5f : 5.0f)) {
            if (alpha - before > 0.4f && !g_hidden) {
                ++g_count.new_seen;
                g_count.new_seen_near = std::min(g_count.new_seen_near, distance);
            }
            if (!behind(g.sight, g.at, g.dir[0], g.dir[2], walks ? -1 : g.model, distance)) {
                candidates.push_back({distance, alpha, static_cast<int>(i)});
            }
        }
    }
    for (size_t i = 0; g_cfg.parked && i < g_spots.size(); ++i) {
        auto &spot = g_spots[i];
        if (!spot.used || spot.car != nullptr || spot.taken) {
            continue;
        }
        const float distance = flat_distance(spot.matrix + 12, eye);
        const float alpha = alpha_at(distance, spot.rank, false);
        if (alpha > 0.05f && in_picture(spot.matrix + 12, 5.0f) &&
            !behind(spot.sight, spot.matrix + 12, spot.matrix[8], spot.matrix[10], PARKABLE, distance)) {
            candidates.push_back({distance, alpha, -1 - static_cast<int>(i)});
        }
    }
    const auto most = static_cast<size_t>(g_cfg.max_drawn);
    if (candidates.size() > most) {
        std::nth_element(candidates.begin(), candidates.begin() + g_cfg.max_drawn, candidates.end(),
                         [](const candidate_t &a, const candidate_t &b) { return a.distance < b.distance; });
        candidates.resize(most);
    }

    // Poses of pedestrians that are walking right now
    static int walkers[128];
    int walker_count = 0;
    for (int i = 0; i < 128; ++i) {
        if (g_peds[i].walking) {
            walkers[walker_count++] = i;
        }
    }

    for (const auto &c : candidates) {
        if (!list_has_room()) {
            break;
        }
        const int step = std::clamp(static_cast<int>(std::ceil(c.alpha * ALPHA_STEPS)) - 1, 0, ALPHA_STEPS - 1);
        float matrix[16];
        if (c.index < 0) {
            const auto &spot = g_spots[static_cast<size_t>(-1 - c.index)];
            const auto *figure = some_car_figure(PARKABLE, spot.seed, step);
            if (figure != nullptr) {
                std::memcpy(matrix, spot.matrix, sizeof(matrix));
                matrix[3] = matrix[7] = matrix[11] = 0.0f;
                matrix[15] = 1.0f;
                matrix[13] += g_parked_height.samples > 0 ? g_parked_height.value : g_car_height[PARKABLE].value;
                emit(*figure, nullptr, matrix, c.distance);
                ++g_count.drawn_cars;
            }
        } else {
            auto &g = g_ghosts[static_cast<size_t>(c.index)];
            if (g.kind == WALKS) {
                const auto *figure = ped_figure(g.look, step);
                if (figure == nullptr) {
                    continue;
                }
                if (walker_count > 0 && (g.donor < 0 || !g_peds[g.donor].walking)) {
                    g.donor = walkers[random_number() % static_cast<uint32_t>(walker_count)];
                }
                build_matrix(g.at, g.dir, g_ped_height.value, figure->hand, matrix);
                emit(*figure, g.donor >= 0 ? pose_of(g.donor) : nullptr, matrix, 0.0f);
                ++g_count.drawn_peds;
            } else {
                const auto *figure = some_car_figure(g.model, g.seed, step);
                if (figure == nullptr) {
                    continue;
                }
                build_matrix(g.at, g.dir, g_car_height[g.model].value, figure->hand, matrix);
                emit(*figure, nullptr, matrix, c.distance);
                ++g_count.drawn_cars;
            }
        }
        g_count.close += c.distance < 40.0f;
        g_count.farthest = std::max(g_count.farthest, c.distance);
        g_count.nearest = std::min(g_count.nearest, c.distance);
    }
    g_count.draw_ticks += ticks() - start;
    ++g_count.draws;
}

using entities_t = void(__fastcall *)(void *, void *, void *, void *, int);
entities_t g_entities[2]{};

template <int Which>
void __fastcall draw_entities(void *self, void *edx, void *list, void *view, int unused)
{
    g_entities[Which](self, edx, list, view, unused);
    draw(view);
}

// ---------------------------------------------------------------------------------------------

template <typename T>
bool swap_entry(uint32_t address, uint32_t original, T func)
{
    auto &entry = *reinterpret_cast<uint32_t *>(address);
    if (entry != original) {
        log_line("0x%08X: unexpected table entry", static_cast<unsigned>(address));
        return false;
    }
    entry = reinterpret_cast<uint32_t>(func);
    return true;
}

}  // namespace

bool cars_on()
{
    return g_cfg.cars && g_running && !g_ghosts.empty();
}

bool peds_on()
{
    return g_cfg.peds && g_running && !g_ghosts.empty();
}

void *take_car(void *car, float *at, int *segment)
{
    if (g_pick >= 0 && g_pick < static_cast<int>(g_ghosts.size())) {
        g_ghosts[static_cast<size_t>(g_pick)].wait = 0.5f;  // the last one was refused
        ++g_count.refused;
    }
    g_pick = -1;

    const int index = index_in(cars(), car);
    void *lanes = var<void *>(0x0096C9B0);
    if (index < 0 || lanes == nullptr || g_cars[index].model < 0) {
        return nullptr;
    }
    const auto &real = g_cars[index];
    // The last car with this look has to keep it, the drawn ones need it.
    const bool keeps = real.seed >= 0 && cars_with(real.model, real.seed) < 2;

    int best = -1;
    float distance = g_circle.car_appear;
    for (size_t i = 0; i < g_ghosts.size(); ++i) {
        const auto &g = g_ghosts[i];
        if (g.kind != DRIVES || g.dead || g.wait > 0 || g.model != real.model || g.lane < 0) {
            continue;
        }
        const float d = flat_distance(g.at, g_eye);
        const auto &lane = g_lanes[static_cast<size_t>(g.lane)];
        if (d < distance && lane.lane != nullptr && g.s > 1.0f && g.s < lane.length - 1.0f &&
            (!keeps || g.seed == real.seed || d < 60.0f)) {
            distance = d;
            best = static_cast<int>(i);
        }
    }
    if (best < 0) {
        return nullptr;
    }

    auto &g = g_ghosts[static_cast<size_t>(best)];
    const auto &lane = g_lanes[static_cast<size_t>(g.lane)];
    const auto *it = field<const uint32_t *>(lanes, 4);
    const auto *end = field<const uint32_t *>(lanes, 8);
    while (it != nullptr && it != end && reinterpret_cast<void *>(it[1]) != lane.lane) {
        it += 4;
    }
    const bool close = std::any_of(std::begin(g_cars), std::end(g_cars), [&](const real_car &other) {
        return other.active && flat_distance(other.at, g.at) < 6.0f;
    }) || (g_cfg.keep && !box_free(box_of_ghost(best), 0.6f, 0.1f));
    const bool full = g_cfg.keep && it != nullptr && it != end && cars_on_lane(lane.lane) >= LANE_MOST;
    g_lane_full += full;
    if (it == nullptr || it == end || close || full || this_call<uint8_t>(0x005C8380, lane.lane, lane.graph) == 0) {
        g.wait = 0.25f;
        return nullptr;
    }
    std::memcpy(g_pick_entry, it, sizeof(g_pick_entry));
    reinterpret_cast<uint8_t *>(g_pick_entry)[0xE] = 0;  // not one that waits at the crossing

    std::memcpy(at, g.at, 12);
    *segment = place_on(lane, g.s).segment;
    g_pick = best;
    g_pick_car = car;
    return g_pick_entry;
}

int place_peds(int room)
{
    const auto list = peds();
    int placed = 0;
    while (placed < room) {
        int best = -1;
        float distance = g_circle.ped_appear;
        for (size_t i = 0; i < g_ghosts.size(); ++i) {
            const auto &g = g_ghosts[i];
            const float d = g.kind == WALKS && !g.dead && g.wait <= 0 ? flat_distance(g.at, g_eye) : 1.0e9f;
            if (d < distance && g_lanes[static_cast<size_t>(g.lane)].lane != nullptr) {
                distance = d;
                best = static_cast<int>(i);
            }
        }
        if (best < 0) {
            break;
        }

        auto &g = g_ghosts[static_cast<size_t>(best)];
        const auto &lane = g_lanes[static_cast<size_t>(g.lane)];
        if (this_call<uint8_t>(0x005C8380, lane.lane, lane.graph) == 0 ||
            reinterpret_cast<uint8_t(__cdecl *)(const float *, int)>(0x006C49B0)(g.at, 3) != 0) {
            g.wait = 1.0f;
            continue;
        }

        int chosen = -1;
        bool same = false;
        for (int i = 0; i < list.size && !same; ++i) {
            void *ped = list.begin[i];
            if (ped != nullptr && is_free(ped) && actor_of(ped) != nullptr) {
                same = g_peds[i].look == g.look;
                chosen = same || chosen < 0 ? i : chosen;
            }
        }
        if (chosen < 0) {
            ++g_count.no_model;
            break;
        }
        // Another look only if it is not seen, or if the real one is needed because the hero comes close
        const auto sight = sight_of(g.at);
        if (!same && sight.seen && sight.distance > 35.0f && !g_covered) {
            g.wait = 0.3f;
            ++g_count.no_model;
            continue;
        }
        g_count.look_changed += !same;

        void *ped = list.begin[chosen];
        virtual_call<void>(ped, 0, g.at[0], g.at[1], g.at[2], g.dir[0], 0.0f, g.dir[2], lane.lane, -1, 0, 1);
        if (void *actor = actor_of(ped); actor != nullptr) {
            show_at_once(ped, actor, false);
        }
        g.dead = true;
        g_peds[chosen].active = false;
        ++g_count.ped_to_real;
        g_count.ped_to_real_near = std::min(g_count.ped_to_real_near, distance);
        ++placed;
    }
    return placed;
}

void graph_released(void *graph)
{
    for (auto &lane : g_lanes) {
        if (lane.graph == graph) {
            g_lane_of.erase(lane.lane);
            lane.lane = lane.graph = nullptr;
        }
    }
    std::replace(g_scanned.begin(), g_scanned.end(), graph, static_cast<void *>(nullptr));
    g_pick = -1;
}

void observe(float seconds, bool full)
{
    if (g_cfg.cars || !(g_cfg.keep || g_cfg.test)) {
        return;
    }
    seconds = std::clamp(seconds, 0.0f, 0.1f);
    void *game = var<void *>(0x009682E0);
    void *view = game == nullptr ? nullptr : this_call<void *>(0x00514A50, game, 0);
    if (view == nullptr || cars().size == 0) {
        g_keeping = false;
        g_boxes.clear();
        return;
    }
    const float *eye = placement(view);
    std::memcpy(g_eye, eye + 12, sizeof(g_eye));
    std::memcpy(g_front, eye + 8, sizeof(g_front));
    g_presence = 1.0f;
    g_keeping = g_cfg.keep && full;
    scan_lanes();
    look_at_cars(seconds);
    const int64_t start = ticks();
    build_boxes();
    if (g_keeping) {
        sort_lanes();
        safety_net(seconds);
    }
    g_space_ticks += ticks() - start;
    ++g_space_calls;
    if (g_cfg.test) {
        write_overlaps(seconds);
    }
}

void step(float seconds, const circle_t &circle, bool full, bool covered, bool jumped)
{
    if (!g_cfg.cars) {
        observe(seconds, full);
        return;
    }
    const int64_t start = ticks();
    g_circle = circle;
    g_covered = covered;
    g_hidden = covered || jumped;
    seconds = std::clamp(seconds, 0.0f, 0.1f);
    g_clock = std::fmod(g_clock + seconds, 3200.0f);
    if (g_pick >= 0 && g_pick < static_cast<int>(g_ghosts.size())) {
        g_ghosts[static_cast<size_t>(g_pick)].wait = 0.5f;
        ++g_count.refused;
    }
    g_pick = -1;

    void *game = var<void *>(0x009682E0);
    void *view = game == nullptr ? nullptr : this_call<void *>(0x00514A50, game, 0);
    if (view == nullptr || cars().size == 0) {
        g_running = g_keeping = false;
        g_presence = 0;
        g_ghosts.clear();
        g_boxes.clear();
        return;
    }
    const float *eye = placement(view);
    std::memcpy(g_eye, eye + 12, sizeof(g_eye));
    std::memcpy(g_front, eye + 8, sizeof(g_front));

    // 0x00937FF4: switch of the game for its traffic
    const bool running = full && var<bool>(0x00937FF4);
    const bool began = running && g_presence <= 0.0f;
    g_running = running;
    scan_lanes();
    look_at_cars(seconds);
    look_at_peds(seconds);

    g_ghosts.erase(std::remove_if(g_ghosts.begin(), g_ghosts.end(), [](const ghost &g) { return g.dead; }),
                   g_ghosts.end());
    g_presence = std::clamp(g_presence + (running && !g_ghosts.empty() ? seconds : -seconds) / 1.5f, 0.0f, 1.0f);
    g_keeping = running && g_cfg.keep;
    if (!running && g_presence <= 0.0f) {
        g_ghosts.clear();
        build_boxes();
        if (g_cfg.test) {
            write_overlaps(seconds);
        }
        g_count.move_ticks += ticks() - start;
        ++g_count.moves;
        return;
    }
    if (g_cfg.parked) {
        scan_spots(seconds);
    }

    if (g_cfg.parked) {
        check_spots();
    }
    mark_all();
    const int64_t space = ticks();
    build_boxes();
    if (g_keeping) {
        sort_lanes();
        look_around_ghosts(seconds);
        safety_net(seconds);
    }
    g_space_ticks += ticks() - space;
    ++g_space_calls;
    if (g_cfg.test) {
        write_overlaps(seconds);
    }
    for (auto &g : g_ghosts) {
        g.wait = std::max(g.wait - seconds, 0.0f);
        if (g.kind == DRIVES) {
            drive(g, seconds);
        } else if (g.kind == WALKS) {
            walk(g, seconds);
        }
        update_place(g, seconds);
    }

    static float pause = 0;
    pause -= seconds;
    const bool everywhere = covered || jumped || began;
    if (pause <= (everywhere ? 0.3f : 0.0f) || began) {
        pause = 0.4f;
        look_around(g_car_area, false, g_cfg.car_distance + 15.0f, circle.car_radius, circle.cars);
        if (g_cfg.peds) {
            look_around(g_ped_area, true, g_cfg.ped_distance + 15.0f, circle.ped_radius, circle.peds);
        }
        remove_far();
    }
    if (running) {
        const bool dressed = std::any_of(std::begin(g_cars), std::end(g_cars), [](const real_car &car) {
            return car.model >= 0 && car.seed >= 0;
        });
        // The first ones come when the lists of the game are complete, a look for everybody.
        static float settled = 0;
        settled = dressed ? settled + seconds : 0.0f;
        const bool first = dressed && g_ghosts.empty();
        if (dressed && (settled > 2.0f || covered)) {
            populate(g_car_area, false, everywhere || first);
            if (g_cfg.peds) {
                populate(g_ped_area, true, everywhere || first);
            }
            release_cars();
        }
    }
    g_count.move_ticks += ticks() - start;
    ++g_count.moves;
}

void write_log()
{
    if (!g_cfg.cars) {
        return;
    }
    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    const double ms = 1000.0 / static_cast<double>(frequency.QuadPart);
    int kinds[3]{};
    for (const auto &g : g_ghosts) {
        ++kinds[g.kind];
    }
    int used = 0;
    int real = 0;
    for (const auto &spot : g_spots) {
        used += spot.used && spot.slot >= 0;
        real += spot.car != nullptr;
    }
    const auto &c = g_count;
    const auto least = [](float v) { return v > 1.0e8f ? 0.0 : static_cast<double>(v); };
    log_line("  far: cars %d standing %d peds %d parking %d (%d real) | drawn cars %d peds %d from %.0f to %.0f m (%d below 40 m), %d meshes, "
             "%d captures | move %.2f ms draw %.2f ms%s",
             kinds[DRIVES], kinds[STANDS], kinds[WALKS], used, real, c.drawn_cars, c.drawn_peds, least(c.nearest),
             static_cast<double>(c.farthest), c.close, c.meshes, c.draws == 0 ? 0 : c.captures / c.draws,
             c.moves == 0 ? 0.0 : static_cast<double>(c.move_ticks) * ms / c.moves,
             c.draws == 0 ? 0.0 : static_cast<double>(c.draw_ticks) * ms / c.draws, c.list_full ? " | LIST FULL" : "");
    log_line("  far: became real: cars %d (%.0f-%.0f m) parked %d peds %d (from %.0f m) | became drawn: cars %d peds %d | "
             "new %d removed %d | NEW IN VIEW %d (%.0f m) | refused %d no model %d other look %d released %d",
             c.car_to_real, least(c.car_to_real_near), static_cast<double>(c.car_to_real_far), c.parked_to_real,
             c.ped_to_real, least(c.ped_to_real_near), c.car_to_drawn, c.ped_to_drawn, c.made, c.removed, c.new_seen,
             least(c.new_seen_near), c.refused, c.no_model, c.look_changed, c.released);
    log_line("  far: lanes known %d, around %d for cars (every %.0f m) %d for peds (every %.0f m) | height car %.2f parked %.2f "
             "ped %.2f | walk %.2f m/s | presence %.1f",
             static_cast<int>(g_lanes.size()), static_cast<int>(g_car_area.lanes.size()),
             static_cast<double>(g_car_area.spacing), static_cast<int>(g_ped_area.lanes.size()),
             static_cast<double>(g_ped_area.spacing), static_cast<double>(g_car_height[PARKABLE].value),
             static_cast<double>(g_parked_height.value), static_cast<double>(g_ped_height.value),
             static_cast<double>(g_ped_speed), static_cast<double>(g_presence));
    if (auto &h = hidden::g_count; h.pictures > 0) {
        log_line("  far: behind houses %d of %d in the picture, %d questions, %.2f ms | missing while a point of its box was visible: %.2f per picture, "
                 "%d points on average, %d at most",
                 h.away / h.pictures, (h.away + h.shown) / h.pictures, h.asked / h.pictures, static_cast<double>(h.ticks) * ms / h.pictures,
                 static_cast<double>(h.late) / h.pictures, h.late == 0 ? 0 : h.late_points / h.late, h.late_most);
        h = {};
    }
    g_count = {};
}

void read_values()
{
    using modern_ini::get_float;
    using modern_ini::get_int;
    constexpr const char *S = "Crowd";
    g_cfg.car_distance = std::clamp(get_float(S, "FarCarDistance", 450.0f), 180.0f, 700.0f);
    g_cfg.ped_distance = std::clamp(get_float(S, "FarPedestrianDistance", 180.0f), 0.0f, 300.0f);
    g_cfg.max_cars = std::clamp(get_int(S, "MaxFarCars", 700), 50, 1500);
    g_cfg.max_peds = std::clamp(get_int(S, "MaxFarPedestrians", 250), 0, 600);
    g_cfg.max_drawn = std::clamp(get_int(S, "MaxFarDrawn", 260), 20, 1000);
    g_cfg.parked = get_int(S, "FarParkedCars", 1) != 0;
    g_cfg.keep = get_int(S, "KeepDistance", 1) != 0;
    g_cfg.hide = get_int(S, "HideBehindHouses", 1) != 0;
}

bool install_space(bool crowd)
{
    using modern_ini::get_int;
    constexpr const char *S = "Crowd";
    g_cfg.test = get_int(S, "TestOverlap", 0) != 0;
    g_cfg.keep = crowd && get_int(S, "KeepDistance", 1) != 0;
    if (crowd) {
        if (call_target(0x006D5F1D) == 0x006D4C40) {
            REDIRECT(0x006D5F1D, move_car);
        } else {
            log_line("0x006D5F1D: unexpected call, real cars do not keep their distance");
        }
    }
    if (g_cfg.test || g_cfg.keep) {
        log_line("distance between cars %s, test of overlaps %s", g_cfg.keep ? "kept" : "as in the game",
                 g_cfg.test ? "on" : "off");
    }
    return g_cfg.test || g_cfg.keep;
}

void install(bool with_cars, bool with_peds)
{
    using modern_ini::get_float;
    using modern_ini::get_int;
    constexpr const char *S = "Crowd";
    if (get_int(S, "FarTraffic", 1) == 0 || !with_cars) {
        return;
    }
    read_values();
    g_cfg.log = get_int(S, "Log", 0) != 0;

    struct call_t {
        uint32_t address;
        uint32_t original;
    };
    for (const auto &call : {call_t{0x006D8FFC, 0x006D88F0}, call_t{0x006D9139, 0x006D88F0}, call_t{0x006D9804, 0x006BC150},
                             call_t{0x006D981F, 0x006DA630}, call_t{0x006D982E, 0x006D8F20}, call_t{0x004E3857, 0x00770360},
                             call_t{0x004E35A6, 0x00507690}, call_t{0x0054B22C, 0x00547250}, call_t{0x0054B428, 0x00547250}}) {
        if (call_target(call.address) != call.original) {
            log_line("0x%08X: unexpected call, no far traffic", static_cast<unsigned>(call.address));
            return;
        }
    }
    static constexpr uint8_t ADD_MESH[] = {0x83, 0xEC, 0x64, 0x53};
    static constexpr uint8_t ADD_QUICK[] = {0x83, 0xEC, 0x60, 0x55};
    static constexpr uint8_t CULL[] = {0xF6, 0x44, 0x24, 0x18, 0x40};
    if (call_target(0x004F9BB3) == 0 || !modern_ini::bytes_match(0x00770360, ADD_MESH, sizeof(ADD_MESH)) ||
        !modern_ini::bytes_match(0x00507690, ADD_QUICK, sizeof(ADD_QUICK)) ||
        !modern_ini::bytes_match(0x0076F3E0, CULL, sizeof(CULL)) || var<uint32_t>(0x008A5CF8) != 0x006D9070 ||
        var<uint32_t>(0x008A5CFC) != 0x006D1DB0 || var<uint32_t>(0x008A5B74) != 0x006CA8F0) {
        log_line("unexpected code for drawing or figures, no far traffic");
        return;
    }

    // rand of the game and its partner in the same library
    HMODULE library = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           var<const char *>(0x0086F2E8), &library)) {
        const FARPROC found = GetProcAddress(library, "srand");
        std::memcpy(&g_srand, &found, sizeof(g_srand));
    }
    if (g_srand == nullptr) {
        log_line("no srand, no far traffic");
        return;
    }

    swap_entry(0x008A5CF8, 0x006D9070, car_appears);
    swap_entry(0x008A5CFC, 0x006D1DB0, car_leaves);
    if (with_peds && g_cfg.ped_distance > 60.0f && g_cfg.max_peds > 0) {
        g_cfg.peds = swap_entry(0x008A5B74, 0x006CA8F0, ped_leaves);
    }
    REDIRECT(0x006D8FFC, dress_car);
    REDIRECT(0x006D9139, dress_car);
    REDIRECT(0x006D9804, find_parking);
    REDIRECT(0x006D981F, parking_in_view);
    REDIRECT(0x006D982E, park_car);

    g_add_figure = reinterpret_cast<add_t>(call_target(0x004F9BB3));
    REDIRECT(0x004F9BB3, add_figure);
    g_add_other = reinterpret_cast<add_t>(0x00770360);
    REDIRECT(0x004E3857, add_other);
    g_add_quick = reinterpret_cast<add_t>(0x00507690);
    REDIRECT(0x004E35A6, add_quick);
    g_entities[0] = reinterpret_cast<entities_t>(0x00547250);
    g_entities[1] = reinterpret_cast<entities_t>(0x00547250);
    REDIRECT(0x0054B22C, draw_entities<0>);
    REDIRECT(0x0054B428, draw_entities<1>);
    g_cfg.cars = true;
    log_line("far traffic: cars to %.0f m, pedestrians to %.0f m (%s), parked cars %s",
             static_cast<double>(g_cfg.car_distance), static_cast<double>(g_cfg.ped_distance), g_cfg.peds ? "on" : "off",
             g_cfg.parked ? "on" : "off");
}

}  // namespace far_traffic

void reload::crowd()
{
    if (far_traffic::g_cfg.cars) {
        far_traffic::read_values();
    }
}
