#include "side_jobs.h"

#include "arena.h"
#include "city_people.h"
#include "controller_ini.h"
#include "crimes.h"
#include "dialog.h"
#include "custom_jobs.h"
#include "focus.h"
#include "hud.h"
#include "job_tools.h"
#include "language.h"
#include "photo.h"
#include "pizza.h"
#include "pizza_texts.h"
#include "side_jobs_texts.h"
#include "rewards.h"
#include "suits.h"
#include "travel.h"
#include "ui_canvas.h"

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
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Course of a job: a pack with a passer-by (and props) is loaded, the passer-by stands on a pavement nearby and waves,
// the player talks to him and accepts, does the task, comes back or not, the passer-by is happy. Then everything is
// taken away again.
//
// The packs lie on the same stack as those of the missions. A mission can only start when ours are gone, see
// get_script(). Everything is done from the thread of the game, in mission_manager::frame_advance.

namespace {

using namespace side_jobs_texts;
using namespace job_tools;

constexpr const char *SECTION = "SideJobs";

// ---------------------------------------------------------------------------------------------
// Settings, log and counters

struct config_t {
    bool log = false;
    float pause_min = 90;
    float pause_max = 180;
    float patience = 75;      // seconds the passer-by waves
    int weights[TYPE_COUNT]{};
    float reward = 1;
    float time = 1;           // factor for all time limits
    bool carried = true;
    bool voices = true;
    bool stands = true;
    talk_keys talk;
    int test_key = 0;
    int test_type = -1;
    bool test_near = false;
    float test_start = 0;     // seconds in the open city until a job starts by itself, 0 = never
    bool test_auto = false;   // accepts by itself and is put next to each target
    int warp_key = 0;
};
config_t g_cfg;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_cfg.log) {
        return;
    }
    va_list args;
    va_start(args, format);
    write_log(SECTION, format, args);
    va_end(args);
}

struct stats_t {
    uint32_t playthrough = 0;  // see playthrough_records.h
    int done[TYPE_COUNT]{};
    int failed = 0;
    int last = -1;
};
constexpr int UNSAVED = -1;
stats_t g_stats{};                   // of the running game
std::map<int, stats_t> g_records;    // savegame slot -> numbers
stats_t g_old_total{};               // from before there was one record per savegame
bool g_has_old_total = false;
int g_slot = UNSAVED;                // new game: nothing is written before it is saved

stats_t read_stats(const std::string &total, const std::string &done)
{
    const auto path = modern_ini::exe_dir() + "usm_side_jobs.ini";
    const auto get = [&](const std::string &section, const char *key) {
        return std::max(static_cast<int>(GetPrivateProfileIntA(section.c_str(), key, 0, path.c_str())), 0);
    };
    stats_t s;
    for (int i = 0; i < TYPE_COUNT; ++i) {
        s.done[i] = get(done, KEYS[i]);
    }
    s.failed = get(total, "Failed");
    return s;
}

void load_stats()
{
    const auto path = modern_ini::exe_dir() + "usm_side_jobs.ini";
    std::string names(16 * 1024, '\0');
    names.resize(GetPrivateProfileSectionNamesA(names.data(), static_cast<DWORD>(names.size()), path.c_str()));
    for (size_t at = 0; at < names.size();) {
        const std::string name = names.c_str() + at;
        at += name.size() + 1;
        int slot = 0;
        if (name == "Total") {
            g_old_total = read_stats("Total", "Done");
            g_has_old_total = true;
        } else if (std::sscanf(name.c_str(), "Slot%d", &slot) == 1 && playthrough_records::is_key(slot)) {
            g_records[slot] = read_stats(name, name);
            g_records[slot].playthrough = GetPrivateProfileIntA(name.c_str(), "Playthrough", 0, path.c_str());
        }
    }
}

std::string text_of(const stats_t &s, const std::string &total, const std::string &done)
{
    std::string text = "[" + total + "]\n";
    if (s.playthrough != 0) {
        text += "Playthrough=" + std::to_string(s.playthrough) + "\n";
    }
    text += "Failed=" + std::to_string(s.failed) + "\n";
    text += done != total ? "[" + done + "]\n" : "";
    for (int i = 0; i < TYPE_COUNT; ++i) {
        text += std::string{KEYS[i]} + "=" + std::to_string(s.done[i]) + "\n";
    }
    return text;
}

void write_stats()
{
    std::string text = "; Side jobs done so far (usm_modern.ini, [SideJobs]) of each savegame slot. Deleting this file only resets these counters.\n";
    if (g_has_old_total) {
        text += text_of(g_old_total, "Total", "Done");
    }
    for (const auto &[slot, s] : g_records) {
        const auto name = "Slot" + std::to_string(slot);
        text += text_of(s, name, name);
    }
    replace_file("usm_side_jobs.ini", std::move(text));
}

void save_stats()
{
    if (g_slot != UNSAVED) {
        const auto run = g_records[g_slot].playthrough;
        g_records[g_slot] = g_stats;
        g_records[g_slot].playthrough = run;
        write_stats();
    }
}

void on_savegame_loaded(void *, const void *data)
{
    const auto &save = *static_cast<const usm_event_save *>(data);
    const auto first = mod_events::first_playthrough_of(save.slot);
    const bool is_new = playthrough_records::take(g_records, save.slot, save.playthrough, first);
    g_slot = save.slot;
    if (g_has_old_total && is_new && save.playthrough == first) {  // not to a new game that was begun without the mod
        g_has_old_total = false;
        g_records[g_slot] = g_old_total;
        g_records[g_slot].playthrough = save.playthrough;
        write_stats();
    }
    g_stats = g_records[g_slot];
    log_line("savegame %d, playthrough %u", g_slot, static_cast<unsigned>(save.playthrough));
}

void on_savegame_written(void *, const void *data)
{
    const auto &save = *static_cast<const usm_event_save *>(data);
    g_slot = save.slot;
    playthrough_records::put(g_records, g_slot, stats_t{g_stats}, save.playthrough, mod_events::first_playthrough_of(g_slot));
    write_stats();
}

void on_main_menu(void *, const void *)
{
    g_slot = UNSAVED;
    g_stats = {};
}

void follow_savegames()
{
    mod_events::subscribe(USM_EVENT_SAVE_LOADED, 0, on_savegame_loaded, nullptr, "remastered");
    mod_events::subscribe(USM_EVENT_SAVE_WRITTEN, 0, on_savegame_written, nullptr, "remastered");
    mod_events::subscribe(USM_EVENT_MENU_OPENED, 0, on_main_menu, nullptr, "remastered");
}

// ---------------------------------------------------------------------------------------------
// Places

struct list_t {
    uint32_t *begin;
    uint32_t *end;
};

// Pedestrians and cars of the traffic: the actor belonging to a spawner, 0 = not in the world
uint32_t traffic_actor(uint32_t spawner)
{
    if (spawner == 0 || mem<uint8_t>(spawner + 5) != 0) {
        return 0;
    }
    const auto actor = tcall<uint32_t>(mem<uint32_t>(mem<uint32_t>(spawner) + 0xC), spawner);
    return actor != 0 && mem<uint32_t>(actor + 0x14) != 0 ? actor : 0;
}

list_t peds()
{
    return {var<uint32_t *>(0x0096D274), var<uint32_t *>(0x0096D278)};
}

list_t cars()
{
    return {var<uint32_t *>(0x0096D2AC), var<uint32_t *>(0x0096D2B0)};
}

// Where pedestrians have walked: ground points on pavements
constexpr size_t MOST_SPOTS = 600;
std::vector<vec3> g_spots;
size_t g_next_spot = 0;

void collect_spots()
{
    static DWORD s_last = 0;
    if (GetTickCount() - s_last < 700) {
        return;
    }
    s_last = GetTickCount();
    int rays = 0;
    const auto list = peds();
    for (auto *p = list.begin; p != nullptr && p < list.end && rays < 4; ++p) {
        const auto actor = traffic_actor(*p);
        if (actor == 0) {
            continue;
        }
        const auto at = position_of(actor);
        const bool known = std::any_of(g_spots.begin(), g_spots.end(), [at](vec3 s) { return std::hypot(s.x - at.x, s.z - at.z) < 12; });
        hit_t hit;
        if (known || at.y < -500) {
            continue;
        }
        ++rays;
        if (ray_down(at + vec3{0, 0.5f, 0}, 3, hit) && hit.normal.y > 0.95f && is_usable(hit.point)) {
            if (g_spots.size() < MOST_SPOTS) {
                g_spots.push_back(hit.point);
            } else {
                g_spots[g_next_spot++ % MOST_SPOTS] = hit.point;
            }
        }
    }
}

// Ground under the open sky with a wall right beside it: a pavement, not a street
bool is_pavement(vec3 around, float level, vec3 &result)
{
    hit_t hit;
    if (!ray_down({around.x, level + 200, around.z}, 215, hit) || hit.normal.y < 0.95f || std::abs(hit.point.y - level) > 7 ||
        !is_usable(hit.point)) {
        return false;
    }
    const auto ground = hit.point;
    float nearest = 9;
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * PI / 4;
        hit_t wall;
        const vec3 from = ground + vec3{0, 1.2f, 0};
        if (ray(from, from + vec3{std::cos(angle) * 4, 0, std::sin(angle) * 4}, wall)) {
            nearest = std::min(nearest, length(wall.point - from));
        }
    }
    if (nearest < 1.2f || nearest > 3.8f || !is_flat(ground, 0.8f)) {
        return false;
    }
    result = ground;
    return true;
}

// Pavement at a distance from a point; a few tries per call, the caller repeats it in the next picture
bool find_pavement(vec3 from, float level, float low, float high, bool hidden, vec3 &result)
{
    const auto fits = [&](vec3 at) {
        const float d = flat(at - from);
        return d >= low && d <= high && (!hidden || d > 90 || !in_picture(at + vec3{0, 1, 0}));
    };
    if (!g_spots.empty()) {
        for (int i = 0; i < 25; ++i) {
            const auto spot = g_spots[static_cast<size_t>(dice(static_cast<int>(g_spots.size())))];
            hit_t hit;
            if (fits(spot) && is_usable(spot) && ray_down(spot + vec3{0, 1.5f, 0}, 3, hit) && std::abs(hit.point.y - spot.y) < 0.3f) {
                result = hit.point;
                return true;
            }
        }
    }
    for (int i = 0; i < 5; ++i) {
        const float angle = between(0, 2 * PI);
        const float d = between(low, high);
        const vec3 at{from.x + std::cos(angle) * d, level, from.z + std::sin(angle) * d};
        if (fits(at) && is_pavement(at, level, result)) {
            return true;
        }
    }
    return false;
}

bool find_roof(vec3 from, float low, float high, vec3 &result)
{
    for (int i = 0; i < 6; ++i) {
        const float angle = between(0, 2 * PI);
        const float d = between(low, high);
        hit_t hit;
        if (ray_down({from.x + std::cos(angle) * d, from.y + 220, from.z + std::sin(angle) * d}, 230, hit) && hit.normal.y > 0.97f) {
            const float up = hit.point.y - from.y;
            if (up > 14 && up < 75 && is_usable(hit.point) && is_flat(hit.point, 1.6f)) {
                result = hit.point;
                return true;
            }
        }
    }
    return false;
}

// ---------------------------------------------------------------------------------------------
// The job

enum class phase { idle, loading, placing, waiting, talking, running, thanks, leaving };

constexpr const char *PHASES[] = {"idle", "loading", "placing", "waiting", "talking", "running", "thanks", "leaving"};

enum photo_t { PHOTO_PLACE, PHOTO_CITY, PHOTO_US };

constexpr float TALK_DISTANCE = 4.5f;

packs_t g_packs;

struct job_t {
    phase now = phase::idle;
    float in_phase = 0;
    int type = -1;
    bool test = false;
    const figure_kind *client_kind = nullptr;
    const figure_kind *other_kind = nullptr;
    int prop_kind = NO_PROP;
    int ask = 0;
    bool lunch = false;
    actor_t client;
    actor_t other;
    uint32_t prop = 0;
    int stand_kind = -1;  // of STANDS
    uint32_t stand = 0;
    bool greeted = false;
    vec3 client_at;       // ground
    vec3 place;           // target: second person, roof, balloon
    bool place_known = false;
    bool has_prop = false;  // the player carries it
    int step = 0;         // 0 on the way, 1 bring it back
    float left = 0;       // seconds, below 0 = no limit
    float whole = 0;
    float far_away = 0;
    int search = 0;       // pictures without a result
    // Tricks
    int tricks[2]{};
    int trick_size[2]{};
    float still = 0;
    // Photo
    int photo = 0;
    int subject = 0;
    int height = 0;
    uint32_t shots = 0;
    int wrong = -1;
    float wrong_left = 0;
    // Balloon
    float phase_x = 0;
    // Ride
    uint32_t car = 0;     // spawner
    float roof = 1.4f;
    bool fell = false;
    // Lap
    std::vector<vec3> marks;
    size_t mark = 0;
    // Pizza: mark = delivered, boxes of the whole tour
    int boxes = 1;
    vec3 shop;            // neon sign, only with at_shop
    bool at_shop = false;
    bool searching = false;  // for the next customer
    int customers = 0;    // of other_kinds
    const figure_kind *other_kinds[2]{};
    actor_t past;         // the customer before
    float quality = 0;    // sum, 0 to 1 for each
    int tips = 0;
    const char *quip = nullptr;
    float quip_left = 0;
    float test_wait = 0;
    // Result
    bool won = false;
    int tokens = 0;
};
job_t g_job;

float g_pause = 40;      // seconds until the next offer
bool g_fresh = true;
bool g_evict = false;    // a mission wants to start
int g_test_next = 0;
int g_last_client = -1;
int g_last_subject = -1;
float g_shop_pause = 60;  // seconds until a pizza baker calls again
float g_auto_start = 0;

vec3 g_hero;
bool g_hero_known = false;
bool g_warped = false;
float g_speed = 0;       // m/s
float g_peak = 0;        // highest point of the last seconds
float g_peak_age = 0;

banner_t g_banner;
DWORD g_drawn = 0;       // last picture with our layer

void go(phase next)
{
    log_line("%s -> %s (%s)", PHASES[static_cast<int>(g_job.now)], PHASES[static_cast<int>(next)],
             g_job.type >= 0 ? KEYS[g_job.type] : "-");
    g_job.now = next;
    g_job.in_phase = 0;
}

void banner(bool good, const char *title, const char *text)
{
    g_banner = {};
    std::snprintf(g_banner.title, sizeof(g_banner.title), "%s", title);
    std::snprintf(g_banner.text, sizeof(g_banner.text), "%s", text);
    g_banner.good = good;
    g_banner.left = 5;
}

// Test help, see side_jobs_show_pizza. Lives beside the jobs: only while none is there
struct {
    bool wanted = false;
    bool failed = false;
    actor_t man;
    vec3 ground;
    float yaw = 0;
} g_exhibit;

void remove_all()
{
    remove(g_exhibit.man.handle);
    g_exhibit.wanted = false;
    remove(g_job.prop);
    remove(g_job.stand);
    remove(g_job.client.handle);
    remove(g_job.other.handle);
    remove(g_job.past.handle);
    pizza::clear();
    g_job.has_prop = false;
}

float next_pause()
{
    return between(g_cfg.pause_min, g_cfg.pause_max);
}

// Puts everything away without a word: a mission starts, another figure, too far away
void cancel(const char *why)
{
    if (g_job.now == phase::idle || g_job.now == phase::leaving) {
        return;
    }
    log_line("ended: %s", why);
    remove_all();
    go(phase::leaving);
}

// The pizzas come from real pizzerias
bool shop_near(float reach, vec3 &sign)
{
    const float from[3] = {g_hero.x, g_hero.y, g_hero.z};
    float at[3];
    if (!g_hero_known || !pizza::nearest_shop(from, reach, at)) {
        return false;
    }
    sign = {at[0], at[1], at[2]};
    return true;
}

int choose_type(bool test)
{
    if (test && g_cfg.test_type >= 0) {
        return g_cfg.test_type;
    }
    if (test) {
        const int type = g_test_next;
        g_test_next = (g_test_next + 1) % TYPE_COUNT;
        return type;
    }
    vec3 sign;
    const auto weight = [bakes = shop_near(170, sign)](int i) { return i == PIZZA && !bakes ? 0 : g_cfg.weights[i]; };
    int sum = 0;
    for (int i = 0; i < TYPE_COUNT; ++i) {
        sum += i == g_stats.last ? 0 : weight(i);
    }
    int hit = dice(sum);
    for (int i = 0; i < TYPE_COUNT && sum > 0; ++i) {
        hit -= i == g_stats.last ? 0 : weight(i);
        if (hit < 0) {
            return i;
        }
    }
    return g_stats.last >= 0 && weight(g_stats.last) > 0 ? g_stats.last : -1;
}

void begin(int type, bool test)
{
    static constexpr int ADULTS[] = {MAN, WOMAN, BUSINESSMAN, JOGGER, OWNER, STUDENT_F, STUDENT_M, WORKER};
    const auto someone = [](std::initializer_list<int> choice) {
        int who = 0;
        for (int i = 0; i < 6; ++i) {
            who = *(choice.begin() + dice(static_cast<int>(choice.size())));
            if (who != g_last_client) {
                break;
            }
        }
        return who;
    };

    g_job = {};
    g_job.type = type;
    g_job.test = test;
    g_job.ask = dice(2);
    g_job.phase_x = between(0, 6);
    int client = ADULTS[dice(static_cast<int>(std::size(ADULTS)))];
    int other = -1;
    switch (type) {
    case PARCEL:
        g_job.lunch = dice(3) == 0;
        client = g_job.lunch ? static_cast<int>(VENDER) : someone({BUSINESSMAN, OWNER, WOMAN});
        g_job.prop_kind = g_job.lunch ? SHOPPING : BRIEFCASE;
        other = g_job.lunch ? someone({WORKER, STUDENT_M, STUDENT_F}) : someone({MAN, BUSINESSMAN});
        if (other == client) {
            other = client == MAN ? BUSINESSMAN : MAN;
        }
        break;
    case ROOF:
        client = someone({WOMAN, STUDENT_F, JOGGER, OWNER});
        g_job.prop_kind = dice(2) == 0 ? PURSE : SHOPPING;
        break;
    case TRICKS:
        client = someone({STUDENT_M, STUDENT_F, WORKER, MAN});
        break;
    case PHOTO:
        client = someone({STUDENT_F, STUDENT_M, WOMAN, MAN});
        break;
    case BALLOON:
        client = VENDER;
        g_job.prop_kind = dice(2) == 0 ? BALLOON_SPIDEY : BALLOON_RED;
        break;
    case RIDE:
        client = someone({OWNER, BUSINESSMAN, WOMAN, MAN});
        g_job.prop_kind = MONEYBAG;
        break;
    case MISSING:
        client = someone({MAN, WOMAN, OWNER, WORKER});
        other = CHILD;
        break;
    case LAP:
        client = JOGGER;
        break;
    case PIZZA: {
        client = OWNER;
        other = someone({STUDENT_M, STUDENT_F, WORKER, BUSINESSMAN, WOMAN, JOGGER, MAN});
        int second = someone({STUDENT_M, STUDENT_F, WORKER, BUSINESSMAN, WOMAN, JOGGER, MAN});
        second = second == other ? (other == WORKER ? STUDENT_F : WORKER) : second;
        g_job.other_kinds[0] = &FIGURES[other];
        g_job.other_kinds[1] = &FIGURES[second];
        // One box at first, later up to three
        const int level = pizza::level();
        g_job.boxes = std::clamp(1 + dice(level / 2 + 2), 1, std::min(1 + (level + 1) / 2, pizza::MOST_BOXES));
        g_job.at_shop = shop_near(test ? 170.0f : 230.0f, g_job.shop) && !(test && g_cfg.test_near);
        break;
    }
    default:
        break;
    }
    g_last_client = client;
    g_job.client_kind = &FIGURES[client];
    g_packs.clear();
    g_packs.push_back({FIGURES[client].pack});
    if (other >= 0) {
        g_job.other_kind = &FIGURES[other];
        g_packs.push_back({FIGURES[other].pack});
    }
    if (g_job.boxes > 1) {
        g_packs.push_back({g_job.other_kinds[1]->pack, true});
    }
    if (g_job.prop_kind != NO_PROP) {
        g_packs.push_back({PROPS[g_job.prop_kind].pack});
    }
    if (client == VENDER && g_cfg.stands) {
        g_job.stand_kind = type == BALLOON ? 1 : 0;
        g_packs.push_back({STANDS[g_job.stand_kind][0], true});
    }
    crimes_set_hold(true);
    go(phase::loading);
    log_line("offer: %s, %s", KEYS[type], FIGURES[client].entity);
}

void speak(const actor_t &a, const char *line)
{
    if (g_cfg.voices) {
        say(a, line);
    }
}

void speak_group(const actor_t &a, const char *group)
{
    if (g_cfg.voices) {
        say_group(a, group);
    }
}

// Lines that were recorded for the city and never used
void greet()
{
    static constexpr const char *BALLOONS[] = {"CIT_BLN_VEND01_Balloons", "CIT_BLN_VEND03_AnyColor", "CIT_BLN_VEND04_AnyShape",
                                               "CIT_BLN_VEND02_GetYourBal", "CIT_BLN_VEND14_BuyABalloo"};
    static constexpr const char *HOTDOGS[] = {"CIT_HTD_VEND01_IGotYourHo", "CIT_HTD_VEND03_DogAndACok", "CIT_HTD_VEND06_GetYourDog"};
    static constexpr const char *MEN[] = {"CIT_MB1_SEES04_Greet", "CIT_MB1_SEES07_Greet", "CIT_MB1_SEES13_Greet"};
    static constexpr const char *WOMEN[] = {"CIT_FW2_SEES08_ThatCostum", "CIT_FC1_SEES08_ThatCostum"};
    const auto one_of = [](const auto &list) { return list[dice(static_cast<int>(std::size(list)))]; };
    const auto *who = g_job.client_kind;
    if (who == &FIGURES[VENDER]) {
        speak(g_job.client, g_job.type == BALLOON ? one_of(BALLOONS) : one_of(HOTDOGS));
    } else if (who == &FIGURES[WOMAN] || who == &FIGURES[JOGGER] || who == &FIGURES[STUDENT_F]) {
        speak(g_job.client, one_of(WOMEN));
    } else {
        speak(g_job.client, one_of(MEN));
    }
}

// The stand is 1.3 m in front of the vendor, as in ca05_venders. It has to fit on the pavement; otherwise there is none.
void place_stand(float &yaw)
{
    auto &j = g_job;
    if (j.stand_kind < 0 || slot_of(STANDS[j.stand_kind][0]) == nullptr) {
        return;
    }
    const float half = j.stand_kind == 0 ? 2.3f : 2.1f;
    for (int i = 0; i < 16; ++i) {
        const float a = yaw + static_cast<float>(i) * PI / 8;
        const vec3 forward{std::sin(a), 0, std::cos(a)};
        const vec3 side{forward.z, 0, -forward.x};
        const vec3 middle = j.client_at + forward * 1.3f;
        const vec3 up{0, 0.9f, 0};
        bool fits = is_free_between(middle + up - side * half, middle + up + side * half) &&
                    is_free_between(j.client_at + up, middle + up + forward * 1.0f);
        for (int k = 0; k < 6 && fits; ++k) {
            const vec3 corner = middle + side * (half * static_cast<float>(k % 3 - 1)) + forward * (k < 3 ? 0.9f : -0.9f);
            hit_t hit;
            fits = ray_down(corner + vec3{0, 2, 0}, 4, hit) && std::abs(hit.point.y - j.client_at.y) < 0.09f;
        }
        if (!fits) {
            continue;
        }
        j.stand = create(STANDS[j.stand_kind][0], STANDS[j.stand_kind][1], middle + vec3{0, STAND_LIFT, 0});
        if (j.stand != 0) {
            script_call{}.entity(j.stand).vector(forward).run(SET_XZ_FACING);
            script_call{}.entity(j.stand).run(ENABLE_COLLISIONS);
            yaw = a;
        }
        return;
    }
    log_line("no room for the stand");
}

const char *client_idle()
{
    return g_job.stand == 0 ? nullptr : (g_job.type == BALLOON ? "Balloon_Idle" : "Hotdog_Idle");
}

bool find_marks()
{
    // A course around the passer-by above the streets, each point can be seen from the one before
    auto &marks = g_job.marks;
    if (marks.empty()) {
        marks.push_back(g_job.client_at + vec3{0, 22, 0});
        hit_t hit;
        if (ray(g_job.client_at + vec3{0, 2, 0}, marks[0], hit)) {
            return false;
        }
    }
    for (int i = 0; i < 6; ++i) {
        const auto last = marks.back();
        const float angle = marks.size() < 2 ? between(0, 2 * PI)
                                             : std::atan2(last.z - marks[marks.size() - 2].z, last.x - marks[marks.size() - 2].x) +
                                                   between(-1.7f, 1.7f);
        const float d = between(55, 85);
        const vec3 at{last.x + std::cos(angle) * d, g_job.client_at.y + between(14, 42), last.z + std::sin(angle) * d};
        hit_t hit;
        if (!ray_down(at, at.y - g_job.client_at.y + 8, hit) || std::abs(hit.point.y - g_job.client_at.y) > 8 || !is_usable(at)) {
            continue;  // above a roof or the water
        }
        bool open = is_free_between(last, at);
        for (int k = 0; k < 4 && open; ++k) {
            const float side = static_cast<float>(k) * PI / 2;
            open = is_free_between(at, at + vec3{std::cos(side) * 4, 0, std::sin(side) * 4});
        }
        if (open) {
            marks.push_back(at);
            break;
        }
    }
    return marks.size() >= 7;
}

// A customer on the street or, sometimes, on a roof. The further the baker trusts the hero, the longer the way
bool find_customer(vec3 from, vec3 &result)
{
    auto &j = g_job;
    const float more = static_cast<float>(pizza::level()) * 12;
    const float low = j.search < 240 ? 140 + more : 80.0f;
    if (j.customers % 3 == 2 && j.search < 200) {
        return find_roof({from.x, j.client_at.y, from.z}, 80, 230, result) && std::abs(result.y - j.client_at.y) > 14;
    }
    return find_pavement(from, j.client_at.y, low, 280 + more, false, result);
}

// Everything the job needs besides the passer-by. true = ready
bool find_target()
{
    auto &j = g_job;
    switch (j.type) {
    case PARCEL:
        // Longer ways first; the districts further away may not be loaded
        return find_pavement(j.client_at, j.client_at.y, j.search < 240 ? 220.0f : 120.0f, 420, false, j.place);
    case ROOF:
        return find_roof(j.client_at, 25, 100, j.place);
    case PIZZA:
        return find_customer(j.client_at, j.place);
    case MISSING:
        return find_pavement(j.client_at, j.client_at.y, j.search < 240 ? 110.0f : 70.0f, 230, false, j.place);
    case BALLOON: {
        const float angle = between(0, 2 * PI);
        const vec3 at = j.client_at + vec3{std::cos(angle) * 9, 20, std::sin(angle) * 9};
        if (!is_free_between(j.client_at + vec3{0, 2, 0}, at) || !is_free_between(at, at + vec3{0, 45, 0})) {
            return false;
        }
        for (int k = 0; k < 6; ++k) {
            const float side = static_cast<float>(k) * PI / 3;
            if (!is_free_between(at, at + vec3{std::cos(side) * 4, 0, std::sin(side) * 4})) {
                return false;
            }
        }
        j.place = at;
        return true;
    }
    case LAP:
        if (j.search % 120 == 119) {
            j.marks.clear();
        }
        return find_marks();
    case TRICKS: {
        constexpr int SIZES[TRICK_COUNT] = {35, 10, 20};
        j.tricks[0] = dice(TRICK_COUNT);
        j.tricks[1] = (j.tricks[0] + 1 + dice(TRICK_COUNT - 1)) % TRICK_COUNT;
        for (int i = 0; i < 2; ++i) {
            j.trick_size[i] = SIZES[j.tricks[i]] + (j.tricks[i] == DIVE ? dice(3) * 5 : j.tricks[i] == PERCH ? dice(3) * 5 : 0);
        }
        return true;
    }
    case PHOTO: {
        std::vector<int> choices;
        for (int i = 0; i < static_cast<int>(std::size(SUBJECTS)); ++i) {
            const float d = std::hypot(SUBJECTS[i].at[0] - j.client_at.x, SUBJECTS[i].at[2] - j.client_at.z);
            if (d < 900 && i != g_last_subject) {
                choices.push_back(i);
            }
        }
        const int choice = dice(4);
        if (choice < 2 && !choices.empty()) {
            j.photo = PHOTO_PLACE;
            j.subject = choices[static_cast<size_t>(dice(static_cast<int>(choices.size())))];
            g_last_subject = j.subject;
            const auto &at = SUBJECTS[j.subject].at;
            j.place = {at[0], at[1], at[2]};
        } else if (choice == 3) {
            j.photo = PHOTO_US;
        } else {
            j.photo = PHOTO_CITY;
            j.height = 50 + dice(4) * 10;
        }
        return true;
    }
    default:
        return true;  // the car is looked for when the player has accepted
    }
}

uint32_t find_car()
{
    std::vector<uint32_t> found;
    const auto list = cars();
    for (auto *p = list.begin; p != nullptr && p < list.end; ++p) {
        const auto actor = traffic_actor(*p);
        if (actor == 0) {
            continue;
        }
        const float d = length(position_of(actor) - g_hero);
        if (d > 25 && d < 90) {
            found.push_back(*p);
        }
    }
    return found.empty() ? 0 : found[static_cast<size_t>(dice(static_cast<int>(found.size())))];
}

void place_prop(vec3 ground)
{
    const auto &kind = PROPS[g_job.prop_kind];
    const vec3 at = ground + vec3{0, kind.lift, 0};
    if (g_job.prop == 0) {
        g_job.prop = create(kind.pack, kind.entity, at);
    } else {
        script_call{}.entity(g_job.prop).vector(at).run(SET_POSITION);
    }
}

// The player takes it onto his back
void take_prop()
{
    g_job.has_prop = true;
    if (!g_cfg.carried || g_job.prop_kind == NO_PROP) {
        remove(g_job.prop);
        return;
    }
    if (g_job.prop == 0) {
        place_prop(g_hero);
    }
    if (g_job.prop == 0 || hero() == 0) {
        return;
    }
    const bool balloon = g_job.prop_kind == BALLOON_RED || g_job.prop_kind == BALLOON_SPIDEY;
    script_call{}.entity(g_job.prop).entity(mem<uint32_t>(hero() + 0x1C)).run(SET_PARENT);
    script_call{}.entity(g_job.prop).vector(balloon ? vec3{0, 1.0f, -0.35f} : vec3{0, 0.35f, -0.28f}).run(SET_POSITION);
}

float seconds_to(vec3 from, vec3 to)
{
    // A straight way at first with 8 metres per second, later with 11
    const float speed = 8 + 0.4f * static_cast<float>(pizza::level());
    return (16 + length(to - from) / speed) * g_cfg.time;
}

bool next_customer()
{
    auto &j = g_job;
    const auto *kind = j.other_kinds[j.customers % 2];
    if (slot_of(kind->pack) == nullptr) {
        kind = j.other_kinds[0];  // the second figure had no room
    }
    if (!create(j.other, *kind, j.place, between(0, 2 * PI))) {
        return false;
    }
    play(j.other, "Wave1", true);
    ++j.customers;
    log_line("customer %d of %d at %.0f %.0f %.0f", j.customers, j.boxes, precise(j.place.x), precise(j.place.y), precise(j.place.z));
    return true;
}

void start_task()
{
    auto &j = g_job;
    float seconds = 120;
    switch (j.type) {
    case PARCEL: seconds = 22 + length(j.place - j.client_at) / 9; break;
    case ROOF: seconds = 150; break;
    case TRICKS: seconds = 120; break;
    case PHOTO: seconds = 240; break;
    case BALLOON: seconds = 90; break;
    case RIDE: seconds = 120; break;
    case MISSING: seconds = 180; break;
    case LAP: {
        float way = 0;
        for (size_t i = 1; i < j.marks.size(); ++i) {
            way += length(j.marks[i] - j.marks[i - 1]);
        }
        seconds = 22 + way / 13;
        break;
    }
    default: break;
    }
    j.left = j.whole = j.type == PIZZA ? seconds_to(j.client_at, j.place) : seconds * g_cfg.time;
    j.shots = photo_shots();
    g_peak = g_hero.y;
    play(j.client, j.type == MISSING ? "worry" : client_idle(), true);

    switch (j.type) {
    case PARCEL:
        take_prop();
        if (!create(j.other, *j.other_kind, j.place, between(0, 2 * PI))) {
            cancel("second person");
            return;
        }
        play(j.other, "Wave1", true);
        break;
    case PIZZA:
        pizza::pick_up(j.boxes);
        if (!next_customer()) {
            cancel("customer");
            return;
        }
        break;
    case ROOF:
        place_prop(j.place);
        break;
    case BALLOON:
        break;  // it has been there since the beginning
    case RIDE:
        j.car = find_car();
        if (j.car == 0) {
            // Nothing drives here: it lies on the street a bit further
            if (!find_pavement(j.client_at, j.client_at.y, 25, 120, false, j.place)) {
                cancel("no car and no place");
                return;
            }
            j.fell = true;
            place_prop(j.place);
        } else {
            const auto at = position_of(traffic_actor(j.car));
            hit_t hit;
            const bool roof = ray_down(at + vec3{0, 5, 0}, 6, hit) && hit.point.y - at.y > 0.6f && hit.point.y - at.y < 4.0f;
            j.roof = roof ? hit.point.y - at.y : 1.0f;
            log_line("car roof %.2f m above its origin%s", precise(j.roof), roof ? "" : " (assumed)");
            j.place = at + vec3{0, j.roof, 0};
            place_prop(j.place);
        }
        break;
    case MISSING:
        if (!create(j.other, *j.other_kind, j.place, between(0, 2 * PI))) {
            cancel("boy");
            return;
        }
        break;
    default:
        break;
    }
    if ((j.type == ROOF || j.type == RIDE) && j.prop == 0) {
        cancel("prop");
        return;
    }
    go(phase::running);
}

void finish(bool won);

// The end of a tour, also one that went wrong half way: what was delivered is paid
void finish_tour(bool complete)
{
    using namespace pizza_texts;
    auto &j = g_job;
    const int done = static_cast<int>(j.mark);
    pizza::throw_away();
    if (done == 0) {
        const bool squashed = pizza::state().condition <= 0;
        finish(false);
        if (squashed) {
            std::snprintf(g_banner.text, sizeof(g_banner.text), "%s", SQUASHED.get());
        }
        return;
    }
    finish(complete);
    const int rating = std::clamp(static_cast<int>(std::lround(j.quality / static_cast<float>(j.boxes) * 100)), 0, 100);
    if (!complete) {
        j.tokens = suits::job_done(std::max(static_cast<int>(std::lround(static_cast<float>(j.tips) * g_cfg.reward)), 0));
        g_banner.tokens = j.tokens;
        std::snprintf(g_banner.text, sizeof(g_banner.text), PARTLY.get(), done, j.boxes);
        return;
    }
    const bool record = pizza::count_tour(j.boxes, rating);
    std::snprintf(g_banner.title, sizeof(g_banner.title), "%s", RESULTS[rating >= 90 ? 0 : (rating >= 45 ? 1 : 2)].get());
    if (record) {
        std::snprintf(g_banner.text, sizeof(g_banner.text), RECORD.get(), rating);
    } else {
        std::snprintf(g_banner.text, sizeof(g_banner.text), RATING.get(), rating, pizza::best(j.boxes));
    }
    log_line("pizza tour: %d boxes, rating %d%%%s", j.boxes, rating, record ? ", record" : "");
}

void finish(bool won)
{
    static constexpr int REWARDS[TYPE_COUNT] = {4, 4, 4, 3, 4, 5, 5, 5, 1};
    auto &j = g_job;
    j.won = won;
    if (won) {
        const bool quick = j.type != PHOTO && j.left > j.whole * 0.4f;
        const int fee = REWARDS[j.type] + (j.type == PIZZA ? j.tips : (quick ? 1 : 0));
        const int wanted = std::max(static_cast<int>(std::lround(static_cast<float>(fee) * g_cfg.reward)), 0);
        j.tokens = suits::job_done(wanted);
        rewards::side_job_done();
        banner(true, quick ? QUICK.get() : JOB_DONE.get(), TEXTS[j.type].thanks.get());
        g_banner.tokens = j.tokens;
        ++g_stats.done[j.type];
        remove(j.prop);
        if (j.type == PARCEL) {
            speak_group(j.other, "PN12_CIVTHANKS");
        } else if (j.type == ROOF && j.prop_kind == PURSE && hero() != 0) {
            // Recorded for the purse snatchers and never used there
            static constexpr const char *LINES[] = {"CIT_PURS50_SPI_HeraYaGo", "CIT_PURS51_SPI_IThinkThis", "CIT_PURS52_SPI_IThinkYouL",
                                                    "CIT_PURS53_SPI_HeresYourP"};
            actor_t player;
            player.handle = mem<uint32_t>(hero() + 0x1C);
            speak(player, LINES[dice(4)]);
        } else if (j.type != MISSING && j.type != PIZZA) {
            speak_group(j.client, "PN12_CIVTHANKS");
        }
        play(j.client, std::array{"Thanks", "Thanks2", "cheer"}[static_cast<size_t>(dice(3))], false);
        if (j.other.exists() && (j.type == PARCEL || j.type == PIZZA)) {
            play(j.other, "Thanks", false);
        } else if (j.other.exists()) {
            play(j.other, nullptr, true);
        }
    } else {
        banner(false, JOB_LOST.get(), TEXTS[j.type].failed.get());
        ++g_stats.failed;
        if (j.type != BALLOON || j.step == 1) {  // otherwise it flies away
            remove(j.prop);
        }
        play(j.client, "worry", false);
        if (j.other.exists()) {
            play(j.other, nullptr, true);
        }
    }
    j.has_prop = false;
    g_stats.last = j.type;
    save_stats();
    log_line("%s: %s, %.0f s left, %d tokens", KEYS[j.type], won ? "done" : "failed", precise(j.left), j.tokens);
    go(phase::thanks);
}

// 0 = right, otherwise 1 + number of PHOTO_WRONG
int judge(const photo_shot &shot)
{
    const auto &j = g_job;
    camera_t c;
    c.position = {shot.position[0], shot.position[1], shot.position[2]};
    c.right = {shot.right[0], shot.right[1], shot.right[2]};
    c.up = {shot.up[0], shot.up[1], shot.up[2]};
    c.forward = {shot.forward[0], shot.forward[1], shot.forward[2]};
    c.tan_x = shot.tan_x;
    c.tan_y = shot.tan_y;
    const auto seen = [&c](vec3 point, float border) {
        vec2 at;
        return project(c, point, at) && std::abs(at.x) < border && std::abs(at.y) < border;
    };

    if (j.photo == PHOTO_CITY) {
        if (c.position.y - j.client_at.y < static_cast<float>(j.height)) {
            return 4;
        }
        return c.forward.y > 0.35f ? 1 : 0;
    }
    if (j.photo == PHOTO_US) {
        const auto client = find(j.client.handle);
        if (client == 0) {
            return 1;
        }
        const auto at = position_of(client);
        if (!seen(at + vec3{0, 0.5f, 0}, 0.95f) || !seen(g_hero + vec3{0, 0.3f, 0}, 0.95f)) {
            return 1;
        }
        return length(at - c.position) > 20 || length(at - g_hero) > 12 ? 3 : 0;
    }

    const auto &subject = SUBJECTS[j.subject];
    if (length(j.place - c.position) > subject.most) {
        return 3;
    }
    if (!seen(j.place, 0.85f)) {
        return 1;
    }
    hit_t hit;
    return ray(c.position + c.forward * 0.5f, j.place, hit) && length(hit.point - j.place) > subject.size ? 2 : 0;
}

bool trick_done(int trick, int size, float dt)
{
    const auto way = g_hero - g_job.client_at;
    const float metres = static_cast<float>(size);
    switch (trick) {
    case DIVE:
        return flat(way) < 14 && way.y < 3.5f && g_peak - g_hero.y > metres;
    case FLYBY:
        return length(way) < metres && g_speed > 17;
    default:
        g_job.still = way.y > metres && flat(way) < 60 && g_speed < 0.4f ? g_job.still + dt : 0;
        return g_job.still > 2.5f;
    }
}

void fly_balloon(float dt)
{
    auto &j = g_job;
    j.phase_x += dt;
    if (j.now == phase::thanks) {
        j.place.y += 2.5f * dt;
    } else if (j.now == phase::running) {
        j.place.y = std::min(j.place.y + 0.45f * dt, j.client_at.y + 62);
    }
    const vec3 sway{std::sin(j.phase_x * 0.7f) * 1.6f, std::sin(j.phase_x * 1.3f) * 0.5f, std::cos(j.phase_x * 0.45f) * 1.6f};
    const vec3 at = j.place + sway;
    if (j.prop == 0) {
        const auto &kind = PROPS[j.prop_kind];
        j.prop = create(kind.pack, kind.entity, at);
    } else {
        script_call{}.entity(j.prop).vector(at).run(SET_POSITION);
    }
}

vec3 balloon_at()
{
    const auto entity = find(g_job.prop);
    return entity != 0 ? position_of(entity) : g_job.place;
}

void ride(float)
{
    auto &j = g_job;
    if (j.fell || j.has_prop) {
        return;
    }
    // The spawner is only good to read while the traffic still has it
    const auto list = cars();
    const bool there = list.begin != nullptr && std::find(list.begin, list.end, j.car) != list.end;
    const auto actor = there ? traffic_actor(j.car) : 0;
    const vec3 at = actor != 0 ? position_of(actor) + vec3{0, j.roof, 0} : vec3{};
    if (actor == 0 || length(at - j.place) > 12) {
        // The traffic took the car away
        hit_t hit;
        if (ray_down(j.place + vec3{0, 1, 0}, 12, hit)) {
            j.place = hit.point;
        }
        j.fell = true;
        place_prop(j.place);
        log_line("car gone, the bag lies at %.0f %.0f", precise(j.place.x), precise(j.place.z));
        return;
    }
    j.place = at;
    place_prop(at);
}

// Where the last customer stood until the next one is found; then on the way to him
void run_pizza(float dt)
{
    using namespace pizza_texts;
    auto &j = g_job;
    j.quip_left -= dt;
    const float before = pizza::state().condition;
    pizza::watch(hud_hero_health());
    if (before - pizza::state().condition > 0.01f) {
        log_line("pizza: %s, %.0f%% left", pizza_texts::TROUBLES[pizza::state().what].in_english(), precise(pizza::state().condition * 100));
    }
    if (pizza::state().condition <= 0) {
        log_line("pizza squashed");
        finish_tour(false);
        return;
    }
    if (j.past.exists() && find(j.past.handle) != 0) {
        const auto at = position_of(find(j.past.handle));
        const float d = length(at - g_hero);
        if (d > 90 || (d > 12 && !in_picture(at))) {
            remove(j.past.handle);
        }
    }
    if (j.searching) {
        ++j.search;
        const auto last = j.place;
        vec3 next;
        if (find_customer(last, next)) {
            if (j.past.exists()) {
                remove(j.past.handle);
            }
            j.past = std::exchange(j.other, actor_t{});
            j.place = next;
            if (!next_customer()) {
                cancel("next customer");
                return;
            }
            // A quarter of the time that was saved stays
            j.left = j.whole = seconds_to(g_hero, next) + std::clamp(j.left * 0.25f, 0.0f, 12.0f);
            j.searching = false;
            j.search = 0;
        } else if (j.search > 500) {
            log_line("no further customer around here");
            j.boxes = static_cast<int>(j.mark);
            finish_tour(true);
        }
        return;
    }
    const auto customer = find(j.other.handle);
    if (customer == 0) {
        cancel("customer is gone");
        return;
    }
    if (length(g_hero - j.place - vec3{0, 1, 0}) > 4.2f || g_speed > 9) {
        return;
    }

    const auto now = pizza::state().condition;
    const float warm = std::clamp(j.left / std::max(j.whole, 1.0f) / 0.4f, 0.0f, 1.0f);  // hot as long as 40 % are left
    const float quality = now * 0.6f + warm * 0.4f;
    const int tip = 1 + static_cast<int>(std::lround(quality * 2));
    j.quality += quality;
    j.tips += tip;
    ++j.mark;
    pizza::count_delivery(now > 0.95f && warm >= 1);
    const bool shown = pizza::hand_over(j.other.handle);
    j.quip = QUIPS[quality > 0.8f ? 0 : (quality > 0.45f ? 1 : 2)][dice(4)].get();
    j.quip_left = 4.5f;
    log_line("pizza %d of %d handed over: condition %.0f%%, %.0f of %.0f s left, tip %d%s", static_cast<int>(j.mark), j.boxes,
             precise(now * 100), precise(j.left), precise(j.whole), tip, shown ? "" : ", no box to see");
    speak_group(j.other, "PN12_CIVTHANKS");
    if (static_cast<int>(j.mark) >= j.boxes) {
        finish_tour(true);
        return;
    }
    play(j.other, "Thanks", false);
    j.searching = true;
    j.search = 0;
}

void run(float dt)
{
    auto &j = g_job;
    j.left -= j.searching ? 0 : dt;
    j.wrong_left -= dt;
    if (find(j.client.handle) == 0) {
        cancel("passer-by is gone");
        return;
    }
    if (j.left <= 0) {
        if (j.type == PIZZA) {
            finish_tour(false);
        } else {
            finish(false);
        }
        return;
    }
    if (j.type == PIZZA) {
        // The way back to the baker does not count
        j.far_away = length(g_hero - j.place) > 900 ? j.far_away + dt : 0;
        if (j.far_away > 8) {
            finish_tour(false);
        } else {
            run_pizza(dt);
        }
        return;
    }
    const float to_client = length(g_hero - j.client_at - vec3{0, 1, 0});
    const float limit = j.type == PHOTO ? 1500.0f : (j.type == PARCEL ? 900.0f : 500.0f);
    j.far_away = to_client > limit ? j.far_away + dt : 0;
    if (j.far_away > 8) {
        finish(false);
        return;
    }

    if (j.step == 1) {  // bring it back
        if (to_client < 4.5f) {
            finish(true);
        }
        return;
    }
    switch (j.type) {
    case PARCEL:
        if (find(j.other.handle) == 0) {
            cancel("receiver is gone");
        } else if (length(g_hero - j.place - vec3{0, 1, 0}) < 4.5f) {
            finish(true);
        }
        break;
    case ROOF:
        if (length(g_hero - j.place - vec3{0, 0.8f, 0}) < 3.2f) {
            take_prop();
            j.step = 1;
        }
        break;
    case BALLOON:
        fly_balloon(dt);
        if (length(g_hero - balloon_at()) < 3.8f) {
            take_prop();
            j.step = 1;
        }
        break;
    case RIDE:
        ride(dt);
        if (length(g_hero - j.place - vec3{0, 0.8f, 0}) < 3.0f) {
            take_prop();
            j.step = 1;
        }
        break;
    case MISSING:
        if (find(j.other.handle) == 0) {
            cancel("boy is gone");
        } else if (length(g_hero - j.place - vec3{0, 1, 0}) < 4.5f) {
            finish(true);
        }
        break;
    case TRICKS:
        if (trick_done(j.tricks[j.mark], j.trick_size[j.mark], dt)) {
            play(j.client, "Cheer1", false);
            j.still = 0;
            g_peak = g_hero.y;
            if (++j.mark >= 2) {
                finish(true);
            }
        }
        break;
    case PHOTO:
        if (photo_shot shot; photo_shots() != j.shots && photo_last(shot)) {
            j.shots = photo_shots();
            const int wrong = judge(shot);
            log_line("photo: %s", wrong == 0 ? "right" : PHOTO_WRONG[wrong - 1].in_english());
            if (wrong == 0) {
                finish(true);
            } else {
                j.wrong = wrong - 1;
                j.wrong_left = 4;
            }
        }
        break;
    case LAP:
        if (length(g_hero - j.marks[j.mark]) < 10 && ++j.mark >= j.marks.size()) {
            finish(true);
        }
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// Keys

button_t g_talk;
button_t g_test;
button_t g_warp;

// Test: next to what has to be done now
void warp()
{
    const auto &j = g_job;
    vec3 to = j.client_at + vec3{1.5f, 1.2f, 1.5f};
    if (j.now == phase::running && j.step == 0) {
        switch (j.type) {
        case PARCEL:
        case ROOF:
        case PIZZA:
        case MISSING:
        case RIDE: to = j.place + vec3{3, 1.5f, 0}; break;
        case BALLOON: to = balloon_at(); break;
        case LAP: to = j.marks[j.mark]; break;
        default: break;
        }
    }
    g_warped = true;
    pizza::jumped();
    ccall<void>(0x0064D280, &to, 1);
}

// ---------------------------------------------------------------------------------------------
// Each picture

void look_at_hero(float dt)
{
    const auto h = hero();
    if (h == 0) {
        g_hero_known = false;
        return;
    }
    const auto now = position_of(h);
    if (g_hero_known && dt <= 0) {
        return;
    }
    if (g_hero_known) {
        const float moved = length(now - g_hero);
        if (moved > 60) {
            if (!g_warped && g_job.now == phase::running && g_job.type != PHOTO) {
                cancel("player travelled");
            }
            g_warped = false;
            g_speed = 0;
            g_peak = now.y;
        } else {
            g_speed += (moved / dt - g_speed) * std::min(dt * 6, 1.0f);
        }
    }
    g_peak_age += dt;
    if (now.y > g_peak || g_peak_age > 7) {
        g_peak = now.y;
        g_peak_age = 0;
    }
    g_hero = now;
    g_hero_known = true;
}

void face_hero(actor_t &a)
{
    if (&a == &g_job.client && g_job.stand != 0) {
        return;  // stays behind his stand
    }
    if (const auto entity = find(a.handle); entity != 0) {
        const auto way = g_hero - position_of(entity);
        if (length(way) < 25 && flat(way) > 0.5f) {
            a.wanted_yaw = std::atan2(way.x, way.z);
        }
    }
}

void end_offer()
{
    crimes_set_hold(false);
    pizza::clear();
    g_shop_pause = std::max(g_shop_pause, g_job.type == PIZZA ? 300.0f : 45.0f);
    g_job = {};
    g_evict = false;
}

bool advance_exhibit(bool free, float dt);

void advance(uint32_t missions)
{
    static DWORD s_last = GetTickCount();
    const DWORD now = GetTickCount();
    const float dt = std::min(static_cast<float>(now - s_last) * 0.001f, 0.1f);
    s_last = now;
    auto &j = g_job;

    g_banner.left -= dt;
    g_banner.age += dt;
    j.in_phase += dt;

    const bool there = variable(0x00965EEC, 0) != nullptr && variable(0x00965EF0, 0) != nullptr && !arena::is_session();
    if (!there) {
        cancel("no city");
        g_fresh = true;
        g_hero_known = false;
        g_spots.clear();
    } else {
        look_at_hero(dt);
    }

    const bool front = is_foreground();
    const bool talk = g_talk.pressed(front && !focus::in_fight() && talk_is_down(g_cfg.talk));
    bool test = g_test.pressed(front && key_down(g_cfg.test_key));
    if (g_warp.pressed(front && key_down(g_cfg.warp_key)) && j.now >= phase::waiting && j.now <= phase::running) {
        warp();
    }

    const bool free = there && g_hero_known && is_free_roam(missions) && suits::playing() == suits::SPIDER;
    bool auto_go = false;
    if (g_cfg.test_start > 0 && free && j.now == phase::idle) {
        g_auto_start += dt;
        if (g_auto_start >= g_cfg.test_start) {
            g_auto_start = 0;
            test = true;
        }
    }
    if (g_cfg.test_auto && free && (j.now == phase::waiting || (j.now == phase::running && !j.searching))) {
        // Next to the passer-by, talks, accepts, next to the target. Time to look at everything in between
        j.test_wait += dt;
        const float d = length(g_hero - j.client_at - vec3{0, 1, 0});
        if (j.now == phase::waiting && j.test_wait > 4 && d > TALK_DISTANCE) {
            j.test_wait = 0;
            warp();
        } else if (j.now == phase::waiting && j.test_wait > 4) {
            j.test_wait = 0;
            auto_go = true;
        } else if (j.now == phase::running && j.test_wait > 12) {
            j.test_wait = 0;
            warp();
        }
    }
    if (j.now != phase::idle && j.now != phase::leaving) {
        if (!free) {
            cancel("city is not free");
        } else if (g_evict) {
            cancel("a mission starts");
        } else if (hud_hero_health() >= 0 && hud_hero_health() < 0.001f) {
            cancel("player is beaten");
        } else if (test && j.in_phase > 0.3f) {
            cancel("key");
        }
    }

    if (free && !g_evict) {
        collect_spots();
    }
    move(j.client, dt);
    move(j.other, dt);
    move(j.past, dt);

    // The same key greets passers-by: they are silent while it belongs to the job
    const auto near_hero = [](const actor_t &a) {
        const auto entity = find(a.handle);
        return entity != 0 && length(position_of(entity) - g_hero) < 8.0f;
    };
    city_people::block_hints(j.now == phase::talking ||
                             (j.now >= phase::waiting && j.now <= phase::thanks && (near_hero(j.client) || near_hero(j.other))));

    switch (j.now) {
    case phase::idle: {
        if ((g_exhibit.wanted || g_exhibit.man.exists() || any_pack(g_packs)) && advance_exhibit(free, dt)) {
            break;
        }
        if (!free) {
            g_pause = std::max(g_pause, 25.0f);
            break;
        }
        if (g_fresh) {
            g_fresh = false;
            g_pause = next_pause() * 0.5f;
        }
        const bool visible = now - g_drawn < 1500;
        g_pause -= visible ? dt : 0;
        g_shop_pause -= visible ? dt : 0;
        // Close to a pizzeria the baker calls, not often
        vec3 sign;
        const bool bakes = !test && g_pause > 0 && g_shop_pause <= 0 && g_cfg.weights[PIZZA] > 0 && shop_near(110, sign);
        if ((g_pause > 0 && !test && !bakes) || !crimes_idle() || !custom_jobs_idle() || stack_is_busy() || travel_covered()) {
            break;
        }
        if (const int type = bakes ? static_cast<int>(PIZZA) : choose_type(test); type >= 0) {
            begin(type, test);
        } else {
            g_pause = 60;
        }
        break;
    }
    case phase::loading:
        switch (load_packs(g_packs)) {
        case pack_state::done: go(phase::placing); break;
        case pack_state::failed: cancel("packs"); break;
        case pack_state::working:
            if (j.in_phase > 20) {
                cancel("packs take too long");
            }
            break;
        }
        break;
    case phase::placing: {
        // First a place for the passer-by, then the target of the job
        ++j.search;
        const bool close = j.test && g_cfg.test_near;
        if (j.in_phase > 30) {
            cancel("no place");
        } else if (j.place_known && j.search > 400) {
            j.place_known = false;  // nothing suitable around here, somewhere else
            j.search = 0;
            j.marks.clear();
        } else if (!j.place_known) {
            float level = g_hero.y - 1;
            for (const auto &spot : g_spots) {  // the player may be high above the street
                if (flat(spot - g_hero) < 80) {
                    level = spot.y;
                    break;
                }
            }
            if (j.at_shop) {
                // In front of the shop: from there the sign can be seen. It hangs about 4 m above the pavement
                hit_t hit;
                if (find_pavement(j.shop, j.shop.y - 4, 1.5f, j.search < 300 ? 9.0f : 18.0f, !j.test && flat(g_hero - j.shop) < 90,
                                  j.client_at) &&
                    (!ray(j.client_at + vec3{0, 1.6f, 0}, j.shop, hit) || length(hit.point - j.shop) < 2.5f)) {
                    j.place_known = true;
                    j.search = 0;
                }
            } else if (find_pavement(g_hero, level, close ? 6.0f : 35.0f, close ? 30.0f : 120.0f, !close, j.client_at)) {
                j.place_known = true;
                j.search = 0;
            }
        } else if (find_target()) {
            const auto way = g_hero - j.client_at;
            if (!close && !(j.test && g_cfg.test_auto) && flat(way) < 90 && in_picture(j.client_at + vec3{0, 1, 0})) {
                break;  // nobody appears before the eyes of the player
            }
            float yaw = std::atan2(way.x, way.z);
            place_stand(yaw);
            if (!create(j.client, *j.client_kind, j.client_at, yaw)) {
                cancel("passer-by");
                break;
            }
            play(j.client, "Wave1", true);
            if (j.type == PIZZA) {
                pizza::serve(j.client.handle, j.boxes);
            }
            log_line("waits at %.0f %.0f %.0f, target %.0f %.0f %.0f", precise(j.client_at.x), precise(j.client_at.y),
                     precise(j.client_at.z), precise(j.place.x), precise(j.place.y), precise(j.place.z));
            go(phase::waiting);
        }
        break;
    }
    case phase::waiting:
    case phase::talking: {
        if (find(j.client.handle) == 0) {
            cancel("passer-by is gone");
            break;
        }
        face_hero(j.client);
        if (j.type == BALLOON) {
            fly_balloon(dt);
        }
        const float d = length(g_hero - j.client_at - vec3{0, 1, 0});
        if (d < 22 && !j.greeted) {
            j.greeted = true;
            greet();
        }
        if (j.now == phase::waiting) {
            if (d < TALK_DISTANCE && talk) {
                play(j.client, client_idle(), true);
                go(phase::talking);
            } else if (auto_go) {
                play(j.client, client_idle(), true);
                start_task();
            } else if ((j.in_phase > g_cfg.patience && d > 15) || d > 260) {
                play(j.client, client_idle(), true);
                go(phase::thanks);  // gives up
            }
        } else if (d > 8) {
            play(j.client, "Wave1", true);
            go(phase::waiting);
        } else if (talk && j.in_phase > 0.4f) {
            start_task();
        }
        break;
    }
    case phase::running:
        run(dt);
        if (j.now == phase::running && j.type != MISSING) {
            face_hero(j.client);
            face_hero(j.other);
        }
        break;
    case phase::thanks: {
        // They stay until nobody looks. A mission does not have to wait for that.
        face_hero(j.client);
        face_hero(j.other);
        if (j.type == BALLOON && j.prop != 0) {
            fly_balloon(dt);
        }
        const auto gone = [&](const actor_t &a) {
            const auto entity = find(a.handle);
            if (entity == 0) {
                return true;
            }
            const auto at = position_of(entity);
            const float d = length(at - g_hero);
            return d > 80 || (d > 12 && !in_picture(at));
        };
        if (j.in_phase > 5 && j.client.wanted != client_idle()) {
            play(j.client, client_idle(), true);
            play(j.other, nullptr, true);
        }
        if (j.past.exists() && gone(j.past)) {
            remove(j.past.handle);
        }
        if (j.in_phase > 5) {
            if (gone(j.client)) {
                remove(j.client.handle);
                remove(j.stand);
            }
            if (gone(j.other)) {
                remove(j.other.handle);
            }
        }
        if ((!j.client.exists() && !j.other.exists() && !j.past.exists()) || j.in_phase > 60) {
            remove_all();
            go(phase::leaving);
        }
        break;
    }
    case phase::leaving:
        // The game needs a picture to let go of the figures
        if (j.in_phase > 0.1f && unload_packs(g_packs)) {
            g_pause = std::max(next_pause(), 5.0f);
            log_line("everything put away, next one in %.0f s", precise(g_pause));
            end_offer();
        }
        break;
    }
}

// true = it needs the packs, no job may begin
bool advance_exhibit(bool free, float dt)
{
    auto &e = g_exhibit;
    const bool wanted = e.wanted && free && !g_evict && !e.failed;
    if (!wanted) {
        if (e.man.handle != 0) {
            pizza::clear();
            remove(e.man.handle);
            return true;  // the game needs a picture to let go of the figure
        }
        if (any_pack(g_packs)) {
            unload_packs(g_packs);
            return true;
        }
        g_packs.clear();
        g_evict = false;
        return e.wanted && !e.failed;
    }
    if (e.man.handle != 0) {
        if (find(e.man.handle) == 0) {
            e.man.handle = 0;
        }
        move(e.man, dt);
        return true;
    }
    if (!any_pack(g_packs)) {
        if (!crimes_idle() || !custom_jobs_idle() || stack_is_busy() || travel_covered()) {
            return true;
        }
        g_packs.clear();
        g_packs.push_back({FIGURES[MAN].pack});
    }
    switch (load_packs(g_packs)) {
    case pack_state::done:
        if (create(e.man, FIGURES[MAN], e.ground, e.yaw)) {
            pizza::show_in_hands(e.man.handle);
        } else {
            e.failed = true;
        }
        break;
    case pack_state::failed: e.failed = true; break;
    case pack_state::working: break;
    }
    return true;
}

// At once, within this call: the world goes away or a script is about to be loaded on top
void put_away_now()
{
    if (g_job.now == phase::idle && !any_pack(g_packs)) {
        return;
    }
    log_line("put away at once");
    remove_all();
    unload_packs_now(g_packs);
    end_offer();
    g_pause = next_pause();
}

// ---------------------------------------------------------------------------------------------
// Hooks

using tick_t = void(__fastcall *)(void *, void *);
using get_script_t = bool(__fastcall *)(void *, void *, void *);
tick_t g_tick = nullptr;              // the game or crimes.cpp
get_script_t g_get_script = nullptr;

void __fastcall tick(void *missions, void *)
{
    const auto address = reinterpret_cast<uint32_t>(missions);
    if (mem<uint32_t>(address + 0x3C) != 0 && any_pack(g_packs)) {
        put_away_now();
    }
    advance(address);
    g_tick(missions, nullptr);
}

bool __fastcall get_script(void *missions, void *, void *result)
{
    if (g_job.now == phase::idle && !any_pack(g_packs)) {
        return g_get_script(missions, nullptr, result);
    }
    if (g_evict) {
        return false;
    }

    g_evict = mission_waits(missions, result);
    return false;
}

// ---------------------------------------------------------------------------------------------
// Drawing

const char *client_name()
{
    if (g_job.type == PIZZA) {
        return pizza_texts::BAKER.get();
    }
    return g_job.client_kind == &FIGURES[VENDER] ? VENDOR.get() : CLIENT.get();
}

// What has to be done now, one line
void describe(char (&text)[160])
{
    const auto &j = g_job;
    if (j.step == 1) {
        std::snprintf(text, sizeof(text), "%s", BRING_BACK.get());
        return;
    }
    switch (j.type) {
    case TRICKS:
        std::snprintf(text, sizeof(text), TRICK_TEXTS[j.tricks[j.mark]].get(), j.trick_size[j.mark]);
        break;
    case PHOTO:
        if (j.photo == PHOTO_PLACE) {
            std::snprintf(text, sizeof(text), PHOTO_OF.get(), SUBJECTS[j.subject].name.get());
        } else if (j.photo == PHOTO_CITY) {
            std::snprintf(text, sizeof(text), PHOTO_HIGH.get(), j.height);
        } else {
            std::snprintf(text, sizeof(text), "%s", PHOTO_BOTH.get());
        }
        break;
    case LAP:
        std::snprintf(text, sizeof(text), "%s  %d/%d", TEXTS[LAP].task.get(), static_cast<int>(j.mark), static_cast<int>(j.marks.size()));
        break;
    case PIZZA:
        if (j.boxes > 1) {
            std::snprintf(text, sizeof(text), "%s  %d/%d", TEXTS[PIZZA].task.get(), std::min(static_cast<int>(j.mark) + 1, j.boxes), j.boxes);
        } else {
            std::snprintf(text, sizeof(text), "%s", TEXTS[PIZZA].task.get());
        }
        break;
    default:
        std::snprintf(text, sizeof(text), "%s", (j.lunch ? TASK_LUNCH : TEXTS[j.type].task).get());
        break;
    }
}

// Condition of the pizza: a bar, a word and what has just happened to it
void draw_condition(ui::canvas &p, float &y)
{
    using namespace pizza_texts;
    const auto &j = g_job;
    const auto &s = pizza::state();
    const float u = p.u;
    const int step = s.condition > 0.95f ? 0 : (s.condition > 0.7f ? 1 : (s.condition > 0.35f ? 2 : 3));
    static constexpr uint32_t COLORS[4] = {0xFF1E9E5A, 0xFF9BBF2E, 0xFFE8912A, 0xFFD6222A};
    const bool blow = s.since < 0.9f && s.what != pizza::SHAKEN && s.what != pizza::FINE;
    const float shake = blow ? std::sin(s.since * 60) * 7 * (0.9f - s.since) * u : 0;
    const ui::text_style lean{0, ui::INK, ui::TILT, 1 * u};
    const float size = 21 * u, bar = 190 * u, h = 30 * u;
    const float label = p.text_width(ui::FONT_TEXT, BOX.get(), size, 1 * u) + 30 * u;
    float word = 0;
    for (const auto &c : CONDITION) {
        word = std::max(word, p.text_width(ui::FONT_TEXT, c.get(), size, 1 * u));
    }
    const float w = label + bar + word + 44 * u;
    const float x = (p.width - w) * 0.5f + shake;
    p.box(x, y, w, h, ui::TILT, ui::with_alpha(ui::NIGHT, 0.85f));
    p.box(x, y, label, h, ui::TILT, blow ? ui::RED : ui::PAPER);
    p.box(x + label + 8 * u, y + 7 * u, bar, h - 14 * u, ui::TILT, ui::with_alpha(ui::INK, 0.9f));
    p.box(x + label + 8 * u, y + 7 * u, std::max(bar * s.condition, 3 * u), h - 14 * u, ui::TILT, COLORS[step]);
    p.frame(x, y, w, h, ui::TILT, 4 * u, ui::INK);
    p.text(ui::FONT_TEXT, BOX.get(), x + label * 0.5f, y + 22 * u, size, blow ? ui::PAPER : ui::INK, 0.5f, lean);
    p.text(ui::FONT_TEXT, CONDITION[step].get(), x + label + bar + 26 * u, y + 22 * u, size, ui::PAPER, 0, lean);
    y += h + 12 * u;

    char line[160] = "";
    if (s.since < 2 && s.what != pizza::FINE) {
        if (s.loss > 0.005f) {
            std::snprintf(line, sizeof(line), "%s  -%d%%", TROUBLES[s.what].get(), std::max(static_cast<int>(std::lround(s.loss * 100)), 1));
        } else {
            std::snprintf(line, sizeof(line), "%s", TROUBLES[s.what].get());
        }
    } else if (j.quip_left > 0 && j.quip != nullptr) {
        std::snprintf(line, sizeof(line), "\"%s\"", j.quip);
    } else if (j.searching) {
        std::snprintf(line, sizeof(line), "%s", NEXT.get());
    } else if (g_speed > 9 && length(g_hero - j.place) < 14) {
        std::snprintf(line, sizeof(line), "%s", SLOW_DOWN.get());
    }
    if (line[0] != '\0') {
        p.text(ui::FONT_TEXT, line, p.width * 0.5f, y + 14 * u, 25 * u, ui::PAPER, 0.5f, over_picture(25 * u));
        y += 30 * u;
    }
}

void draw_task(ui::canvas &p, float &y)
{
    const auto &j = g_job;
    char text[160];
    describe(text);
    draw_order(p, text, std::max(j.left, 0.0f), y);
    if (j.type == PIZZA) {
        draw_condition(p, y);
        return;
    }

    // Second, smaller line
    char more[128] = "";
    if (j.type == PHOTO) {
        if (j.wrong_left > 0 && j.wrong >= 0) {
            std::snprintf(more, sizeof(more), "%s", PHOTO_WRONG[j.wrong].get());
        } else {
            static const std::string key = modern_ini::get_string("Photo", "Key", "F10");
            std::snprintf(more, sizeof(more), PHOTO_HOW.get(), key.c_str());
        }
    } else if (j.type == MISSING) {
        const auto way = j.place - j.client_at;
        // east = -x, north = -z, see hud.cpp
        const float bearing = std::atan2(-way.x, -way.z);
        const int direction = static_cast<int>(std::lround(bearing / (PI / 4)) + 8) % 8;
        const float d = length(j.place - g_hero);
        const int warm = d < 35 ? 3 : (d < 70 ? 2 : (d < 130 ? 1 : 0));
        const int used = std::snprintf(more, sizeof(more), RAN.get(), DIRECTIONS[direction].get());
        if (used > 0 && used < static_cast<int>(sizeof(more))) {
            std::snprintf(more + used, sizeof(more) - static_cast<size_t>(used), "  -  %s", WARMTH[warm].get());
        }
    } else if (j.type == RIDE && j.fell && j.step == 0) {
        std::snprintf(more, sizeof(more), "%s", FELL_OFF.get());
    }
    if (more[0] != '\0') {
        draw_note(p, more, y);
    }
}

void draw(ui::canvas &p, float y)
{
    g_drawn = GetTickCount();
    if (modern_dialog_visible() || photo_is_active()) {
        return;
    }
    const auto &j = g_job;
    const float u = p.u;
    if (g_banner.left > 0) {
        draw_banner(p, g_banner, y);
    }

    if (j.now == phase::waiting && find(j.client.handle) != 0) {
        draw_caller(p, head_of(j.client), g_hero, TALK_DISTANCE, talk_name(g_cfg.talk), WAVING.get());
    } else if (j.now == phase::talking) {
        const auto &phrase = j.lunch ? ASK_LUNCH : TEXTS[j.type].ask[j.ask];
        char order[256];
        std::snprintf(order, sizeof(order), pizza_texts::ASK_TOUR.get(), j.boxes, j.boxes);
        draw_speech(p, client_name(), j.type == PIZZA && j.boxes > 1 ? order : phrase.get(), talk_name(g_cfg.talk), std::clamp(j.in_phase * 6, 0.0f, 1.0f));
    } else if (j.now == phase::running) {
        if (j.in_phase < 3) {
            const float alpha = p.alpha;
            p.alpha = alpha * std::clamp((3 - j.in_phase) * 2, 0.0f, 1.0f);
            p.title(TEXTS[j.type].title.get(), p.width * 0.5f, p.height * 0.34f, 72 * u, 4 * u, 0.5f);
            p.alpha = alpha;
        }
        draw_task(p, y);
        const vec3 client = j.client_at + vec3{0, 2.4f, 0};
        if (j.step == 1) {
            draw_target(p, client, g_hero, ui::YELLOW, nullptr);
        } else {
            switch (j.type) {
            case PARCEL: draw_target(p, j.place + vec3{0, 2.4f, 0}, g_hero, ui::YELLOW, nullptr); break;
            case PIZZA:
                if (!j.searching) {
                    draw_target(p, j.place + vec3{0, 2.4f, 0}, g_hero, ui::YELLOW, nullptr);
                }
                break;
            case ROOF:
            case RIDE: draw_target(p, j.place + vec3{0, 0.9f, 0}, g_hero, ui::YELLOW, nullptr); break;
            case BALLOON: draw_target(p, balloon_at() + vec3{0, 0.9f, 0}, g_hero, ui::YELLOW, nullptr); break;
            case TRICKS: draw_target(p, client, g_hero, ui::CYAN, nullptr); break;
            case PHOTO:
                if (j.photo == PHOTO_PLACE) {
                    draw_target(p, j.place, g_hero, ui::CYAN, nullptr);
                } else if (j.photo == PHOTO_US) {
                    draw_target(p, client, g_hero, ui::CYAN, nullptr);
                }
                break;
            case MISSING:
                if (length(j.place - g_hero) < 28) {
                    draw_target(p, j.place + vec3{0, 1.7f, 0}, g_hero, ui::YELLOW, BOY.get());
                }
                break;
            case LAP: {
                const auto mark = j.marks[j.mark];
                draw_ring(p, mark, 7, ui::YELLOW);
                draw_target(p, mark, g_hero, ui::YELLOW, nullptr);
                break;
            }
            default: break;
            }
        }
    } else if (j.now == phase::thanks && j.type == PIZZA && j.quip != nullptr && j.in_phase < 4.5f) {
        char line[160];
        std::snprintf(line, sizeof(line), "\"%s\"", j.quip);
        p.text(ui::FONT_TEXT, line, p.width * 0.5f, y + 24 * u, 25 * u, ui::PAPER, 0.5f, over_picture(25 * u));
    }
}

// For the minimap
bool mark_on_map(float &x, float &z)
{
    const auto &j = g_job;
    if (j.now == phase::waiting || j.now == phase::talking || (j.now == phase::running && j.step == 1)) {
        x = j.client_at.x;
        z = j.client_at.z;
        return true;
    }
    if (j.now != phase::running) {
        return false;
    }
    vec3 at = j.client_at;
    switch (j.type) {
    case PIZZA:
        if (j.searching) {
            return false;
        }
        at = j.place;
        break;
    case PARCEL:
    case ROOF:
    case RIDE:
    case BALLOON: at = j.place; break;
    case LAP: at = j.marks[j.mark]; break;
    case PHOTO:
        if (j.photo == PHOTO_CITY) {
            return false;
        }
        at = j.photo == PHOTO_PLACE ? j.place : j.client_at;
        break;
    case MISSING:
        if (length(j.place - g_hero) > 28) {
            return false;
        }
        at = j.place;
        break;
    default: break;
    }
    x = at.x;
    z = at.z;
    return true;
}

// ---------------------------------------------------------------------------------------------

}  // namespace

void side_jobs_patch()
{
    using namespace modern_ini;
    if (get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }
    g_cfg.log = get_int(SECTION, "Log", 0) != 0;
    if (g_cfg.log) {
        log_shared();
    }
    g_cfg.pause_min = std::clamp(get_float(SECTION, "PauseMin", 90), 5.0f, 3600.0f);
    g_cfg.pause_max = std::clamp(get_float(SECTION, "PauseMax", 180), g_cfg.pause_min, 3600.0f);
    g_cfg.patience = std::clamp(get_float(SECTION, "Patience", 75), 15.0f, 600.0f);
    g_cfg.reward = std::clamp(get_float(SECTION, "Reward", 100), 0.0f, 1000.0f) * 0.01f;
    g_cfg.time = std::clamp(get_float(SECTION, "TimeLimit", 100), 50.0f, 1000.0f) * 0.01f;
    g_cfg.voices = get_int(SECTION, "Voices", 1) != 0;
    g_cfg.stands = get_int(SECTION, "Stands", 1) != 0;
    g_cfg.carried = get_int(SECTION, "ShowCarried", 1) != 0;
    g_cfg.talk = read_talk_keys();
    for (int i = 0; i < TYPE_COUNT; ++i) {
        g_cfg.weights[i] = std::clamp(get_int(SECTION, KEYS[i], 100), 0, 1000);
    }
    g_cfg.test_key = parse_key(get_string(SECTION, "TestKey", ""));
    g_cfg.warp_key = parse_key(get_string(SECTION, "TestWarpKey", ""));
    g_cfg.test_near = get_int(SECTION, "TestNear", 0) != 0;
    g_cfg.test_start = std::clamp(get_float(SECTION, "TestStart", 0), 0.0f, 600.0f);
    g_cfg.test_auto = get_int(SECTION, "TestAuto", 0) != 0;
    const auto wanted = get_string(SECTION, "TestType", "");
    for (int i = 0; i < TYPE_COUNT; ++i) {
        if (_stricmp(wanted.c_str(), KEYS[i]) == 0) {
            g_cfg.test_type = i;
        }
    }

    // crimes.cpp may have taken over both calls already
    const auto tick_target = call_target(0x005E1A65);
    const auto script_target = call_target(0x005E1B04);
    if (tick_target == 0 || script_target == 0 || !code_is_known()) {
        log_line("unexpected code, nothing changed");
        return;
    }
    g_tick = reinterpret_cast<tick_t>(tick_target);
    g_get_script = reinterpret_cast<get_script_t>(script_target);
    load_stats();
    follow_savegames();
    std::srand(GetTickCount());
    REDIRECT(0x005E1A65, tick);
    REDIRECT(0x005E1B04, get_script);
    if (g_cfg.weights[PIZZA] > 0 || g_cfg.test_type == PIZZA || g_cfg.test_key != 0) {
        log_line("pizza boxes: %s", pizza::install(g_cfg.carried) ? "ready" : "not shown");
    }
    hud_add_layer(draw);
    hud_set_job_marker(mark_on_map);
    log_line("ready");
}

void side_jobs_on_level_unload()
{
    put_away_now();
}

bool side_jobs_owns(const void *entity)
{
    if (entity == nullptr) {
        return false;
    }
    const auto address = reinterpret_cast<uint32_t>(entity);
    if (custom_jobs_own(address)) {
        return true;
    }
    if (g_exhibit.man.exists() && address == find(g_exhibit.man.handle)) {
        return true;
    }
    if (g_job.now == phase::idle) {
        return false;
    }
    return address == find(g_job.client.handle) || address == find(g_job.other.handle) || address == find(g_job.past.handle);
}

bool side_jobs_running()
{
    return g_job.now == phase::running || custom_jobs_running();
}

bool side_jobs_idle()
{
    return g_job.now == phase::idle && !any_pack(g_packs) && custom_jobs_idle();
}

uint32_t side_jobs_show_pizza(bool wanted, const float (&ground)[3], float yaw)
{
    auto &e = g_exhibit;
    if (wanted && !e.wanted) {
        e.failed = false;
    }
    e.wanted = wanted;
    if (!e.man.exists()) {
        e.ground = {ground[0], ground[1], ground[2]};
        e.yaw = yaw;
    }
    return find(e.man.handle);
}
