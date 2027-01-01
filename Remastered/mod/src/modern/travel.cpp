// City map, fast travel, waypoint
//
// While the map is open or a district is loading, the simulation step of the game (game::frame_advance) is left out,
// like in the photo mode. Loading goes on: the packs are read outside of the step, and the choice of the districts
// (terrain::frame_advance) is called from here. The hero is put down only on ground that a ray has found.

#include "travel.h"

#include "arena.h"

#include "controller.h"
#include "controller_ini.h"
#include "custom_jobs.h"
#include "pad_names.h"
#include "menu_shared.h"
#include "storm_race.h"
#include "hero_menu.h"
#include "func_wrapper.h"
#include "language.h"
#include "main_menu_entry.h"
#include "liberty.h"
#include "ui_canvas.h"
#include "utility.h"
#include "variable.h"
#include "world_map.h"
#include "settings_reload.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace {

using ui::vec2;

constexpr const char *SECTION = "Travel";
constexpr float PI = 3.14159265f;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Travel] ", GetTickCount());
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

float flat_distance(vec3 a, vec3 b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

double precise(float f)
{
    return static_cast<double>(f);
}

// ---------------------------------------------------------------------------------------------
// Destinations. The positions come from the warp points of the districts (CITY_ARENA, district graph) and from the
// respawn points of the city script, so they are in streets, parks or, for the Bugle, on the roof.

struct place_t {
    language::phrase name;
    language::phrase area;
    vec3 at;
    bool roof;  // looks for a flat roof nearby, otherwise for the ground
};

constexpr place_t PLACES[] = {
    {words<"NORTH END", "POINTE NORD", "NORDSPITZE", "EXTREMO NORTE", "PUNTA NORD">,
     same_words<"UPTOWN">, {97, 20, -1390}, true},
    {words<"EMPIRE STATE UNIVERSITY", "EMPIRE STATE UNIVERSITY", "EMPIRE STATE UNIVERSITY", "UNIVERSIDAD EMPIRE STATE", "EMPIRE STATE UNIVERSITY">,
     same_words<"UPTOWN">, {237, 6, -1222.5f}, false},
    {same_words<"UPTOWN HEIGHTS">, same_words<"UPTOWN">, {-303, 20, -990}, true},
    {words<"CENTRAL PARK NORTH", "CENTRAL PARK NORD", "CENTRAL PARK NORD", "CENTRAL PARK NORTE", "CENTRAL PARK NORD">,
     same_words<"UPTOWN">, {5, 20, -790}, false},
    {same_words<"UPPER WEST SIDE">, same_words<"UPTOWN">, {297, 20, -590}, true},
    {same_words<"UPPER EAST SIDE">, same_words<"UPTOWN">, {-303, 20, -590}, true},
    {words<"EMPIRE STATE ART MUSEUM", "EMPIRE STATE ART MUSEUM", "EMPIRE STATE ART MUSEUM", "MUSEO DE ARTE DEL EMPIRE STATE", "EMPIRE STATE ART MUSEUM">,
     same_words<"UPTOWN">, {20, 20, -390}, false},
    {same_words<"CENTRAL PARK">, same_words<"MIDTOWN">, {103, -6.8f, -254.6f}, false},
    {words<"QUEENSBOROUGH BRIDGE", "PONT DE QUEENSBOROUGH", "QUEENSBOROUGH-BRÜCKE", "PUENTE DE QUEENSBOROUGH", "PONTE DI QUEENSBORO">,
     same_words<"MIDTOWN">, {-303, 47, -182}, false},
    {words<"THE BAXTER BUILDING", "L'IMMEUBLE BAXTER", "DAS BAXTER BUILDING", "EDIFICIO BAXTER", "BAXTER BUILDING">,
     same_words<"MIDTOWN">, {-211, 20, 10}, true},
    {words<"WEST SIDE PIERS", "QUAIS DU WEST SIDE", "PIERS AN DER WEST SIDE", "MUELLES DEL WEST SIDE", "MOLI DEL WEST SIDE">,
     same_words<"MIDTOWN">, {370, 20, 10}, false},
    {same_words<"MIDTOWN">, same_words<"MIDTOWN">, {97, 20, 210}, true},
    {words<"DAILY BUGLE", "LE DAILY BUGLE", "DAILY BUGLE", "DAILY BUGLE", "DAILY BUGLE">,
     same_words<"MIDTOWN">, {128, 106, 353}, false},
    {words<"CITY HOSPITAL", "HÔPITAL", "KRANKENHAUS", "HOSPITAL", "OSPEDALE">,
     same_words<"DOWNTOWN">, {330, 20, 610}, true},
    {same_words<"EAST VILLAGE">, same_words<"DOWNTOWN">, {-189, 20, 810}, true},
    {same_words<"LOWER EAST SIDE">, same_words<"DOWNTOWN">, {-495, 20, 1010}, true},
    {words<"FINANCIAL DISTRICT", "QUARTIER FINANCIER", "FINANZVIERTEL", "DISTRITO FINANCIERO", "QUARTIERE FINANZIARIO">,
     same_words<"DOWNTOWN">, {-45, 20, 1410}, true},
    {words<"SOUTH TIP", "POINTE SUD", "SÜDSPITZE", "EXTREMO SUR", "PUNTA SUD">,
     same_words<"DOWNTOWN">, {-80, 20, 1600}, false},
    {words<"QUEENS NORTH", "QUEENS NORD", "QUEENS NORD", "QUEENS NORTE", "QUEENS NORD">,
     same_words<"QUEENS">, {-1103, 20, -981}, true},
    {words<"MIDTOWN HIGH SCHOOL", "LYCÉE DE MIDTOWN", "MIDTOWN HIGH SCHOOL", "INSTITUTO DEL CENTRO", "MIDTOWN HIGH SCHOOL">,
     same_words<"QUEENS">, {-1003, 20, -838}, false},
    {words<"PETER'S HOUSE", "MAISON DES PARKER", "PARKER-HAUS", "CASA DE PARKER", "CASA DI PARKER">,
     same_words<"QUEENS">, {-1280, 17.8f, -788}, false},
    {words<"QUEENS CENTER", "CENTRE DU QUEENS", "QUEENS MITTE", "CENTRO DE QUEENS", "CENTRO DEL QUEENS">,
     same_words<"QUEENS">, {-1189, 20, -390}, true},
    {same_words<"QUEENS BRIDGE PLAZA">, same_words<"QUEENS">, {-903, 20, -183}, true},
    {words<"QUEENS SOUTH", "QUEENS SUD", "QUEENS SÜD", "QUEENS SUR", "QUEENS SUD">,
     same_words<"QUEENS">, {-1103, 20, -190}, true},
    {words<"STATUE OF LIBERTY", "STATUE DE LA LIBERTÉ", "FREIHEITSSTATUE", "ESTATUA DE LA LIBERTAD", "STATUA DELLA LIBERTÀ">,
     same_words<"LIBERTY ISLAND">, {250, 8, 1687}, false},
};
constexpr int PLACE_COUNT = static_cast<int>(std::size(PLACES));
constexpr int LIBERTY = PLACE_COUNT - 1;  // see liberty.h

bool is_offered(int place)
{
    return place != LIBERTY || liberty::has_island();
}

// ---------------------------------------------------------------------------------------------

struct settings {
    bool travel = true;
    bool waypoint = true;
    bool pause = true;
    bool during_events = false;
    bool tokens = true;
    int key = 'M';
    float mouse = 1;
    float stick = 1;
    float arrive = 20;
    float timeout = 25;
    bool roofs = true;
    int test_key = 0;
    bool test_tour = false;
};

settings g_cfg;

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
    const int number = std::atoi(text.c_str());
    return number > 0 && number < 256 ? number : 0;
}

void read_config()
{
    using namespace modern_ini;
    const auto range = [](const char *key, float def, float low, float high) {
        return std::clamp(get_float(SECTION, key, def), low, high);
    };
    const auto flag = [](const char *key, int def) { return get_int(SECTION, key, def) != 0; };
    g_cfg.travel = flag("FastTravel", 1);
    g_cfg.waypoint = flag("Waypoint", 1);
    g_cfg.pause = flag("PauseMenu", 1);
    g_cfg.during_events = flag("DuringEvents", 0);
    g_cfg.tokens = flag("Tokens", 1);
    g_cfg.roofs = flag("Roofs", 1);
    g_cfg.key = parse_key(get_string(SECTION, "Key", "M"));
    g_cfg.mouse = range("MouseSpeed", 1, 0.1f, 5);
    g_cfg.stick = range("StickSpeed", 1, 0.2f, 4);
    g_cfg.arrive = range("WaypointReached", 20, 0, 200);
    g_cfg.timeout = range("LoadTimeout", 25, 5, 90);
    g_cfg.test_key = parse_key(get_string(SECTION, "TestKey", "0"));
    g_cfg.test_tour = flag("TestTour", 0);
}

// ---------------------------------------------------------------------------------------------
// State of the game, see photo.cpp

uint32_t game()
{
    return var<uint32_t>(0x009682E0);
}

uint32_t world()
{
    return var<uint32_t>(0x0095C770);
}

uint32_t terrain()
{
    return world() != 0 ? mem<uint32_t>(world() + 0x1AC) : 0;
}

uint32_t hero()
{
    return world() != 0 ? mem<uint32_t>(world() + 0x230) : 0;
}

uint32_t chase_camera()
{
    return var<uint32_t>(0x00959A70);
}

uint32_t matrix_of(uint32_t entity)
{
    // The flag tells that the absolute matrix is out of date
    if ((mem<uint32_t>(entity + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    return mem<uint32_t>(entity + 0x14);
}

vec3 hero_position()
{
    return mem<vec3>(matrix_of(hero()) + 0x30);
}

uint32_t region_at(vec3 position)
{
    return terrain() != 0 ? tcall<uint32_t>(0x0052DFF0, terrain(), &position, 0u) : 0;
}

bool is_loaded(uint32_t region)
{
    return region != 0 && (mem<uint32_t>(region + 0x50) & 0x10) != 0;
}

bool is_locked(uint32_t region)
{
    return region == 0 || (mem<uint32_t>(region + 0x50) & 1) != 0;
}

bool is_undiscovered(int place)
{
    return place == LIBERTY && !liberty::visited();
}

bool is_interior(uint32_t region)
{
    return region == 0 || (mem<uint32_t>(region + 0x50) & 0x40100u) != 0;
}

bool in_normal_play()
{
    const auto g = game();
    if (g == 0 || !mem<bool>(g + 0x168) || mem<bool>(g + 0x16C) || mem<bool>(g + 0x16D) || mem<bool>(g + 0x172)) {
        return false;
    }
    for (const uint32_t flag : {0x161u, 0x162u, 0x164u, 0x165u, 0x166u, 0x167u}) {
        if (mem<bool>(g + flag)) {
            return false;
        }
    }

    const auto last = mem<uint32_t>(g + 0x74);  // end of the list of processes
    if (last == 0 || last == mem<uint32_t>(g + 0x70)) {
        return false;
    }
    const auto table = mem<uint32_t>(last - 0x14);
    const auto index = mem<int>(last - 0x10);
    if (table == 0 || index < 0 || index >= mem<int>(last - 0x0C) || mem<int>(table + static_cast<uint32_t>(index) * 4) != 6) {
        return false;
    }

    const auto scene = ccall<uint32_t>(0x007411C0);
    if (scene == 0 || mem<bool>(scene + 0xE1) || mem<bool>(scene + 0xE2) || ccall<uint32_t>(0x00731150, 0) != 0) {
        return false;
    }
    if (hero() == 0 || mem<uint32_t>(hero() + 0x14) == 0 || terrain() == 0) {
        return false;
    }

    if (const auto menu = var<uint32_t>(0x00937B1C); menu != 0 && mem<int>(menu + 0x0C) >= 0) {
        return false;
    }
    if (const auto menu = var<uint32_t>(0x00937B20); menu != 0 && tcall<bool>(0x0060C230, menu)) {
        return false;
    }
    if (const auto front = var<uint32_t>(0x00937B18); front != 0) {
        const auto map = mem<uint32_t>(front + 0x44);
        if (map != 0 && (mem<bool>(map + 0x5C3) || mem<bool>(map + 0x5C4))) {
            return false;
        }
    }
    if (const auto missions = var<uint32_t>(0x00968518); missions != 0 && mem<float>(missions + 0xF4) > 0.01f) {
        return false;  // black picture of a mission
    }

    const auto camera = chase_camera();
    return camera != 0 && tcall<uint32_t>(0x00514A50, g, 0) == camera && mem<uint32_t>(camera + 0x14) != 0;
}

// Script variable g_mission_type: 1 = event in the city, 3 = race, 4 = mission; -1 = no script
int mission_type()
{
    const auto missions = var<uint32_t>(0x00968518);
    return missions != 0 ? tcall<int>(0x005BAFF0, missions) : -1;
}

// nullptr = travelling is possible
const char *find_reason()
{
    if (arena::is_session()) {
        return tr<"NOT IN THE ARENA", "PAS DANS L'ARÈNE", "NICHT IN DER ARENA", "NO EN LA ARENA", "NON NELL'ARENA">();
    }
    if (const int type = mission_type(); type > 1) {
        return type == 3 ? tr<"NOT DURING A RACE", "PAS PENDANT UNE COURSE", "NICHT WÄHREND EINES RENNENS", "NO DURANTE UNA CARRERA", "NON DURANTE UNA GARA">()
                         : tr<"NOT DURING A MISSION", "PAS PENDANT UNE MISSION", "NICHT WÄHREND EINER MISSION", "NO DURANTE UNA MISIÓN", "NON DURANTE UNA MISSIONE">();
    } else if (type == 1 && !g_cfg.during_events) {
        return tr<"NOT WHILE SOMEONE NEEDS HELP", "QUELQU'UN A BESOIN D'AIDE", "JEMAND BRAUCHT GERADE HILFE", "ALGUIEN NECESITA AYUDA", "QUALCUNO HA BISOGNO DI AIUTO">();
    }
    if (mem<int>(chase_camera() + 0x1C0) == 2) {
        return tr<"NOT DURING A FIGHT", "PAS PENDANT UN COMBAT", "NICHT WÄHREND EINES KAMPFES", "NO DURANTE UN COMBATE", "NON DURANTE UNO SCONTRO">();
    }
    if (is_interior(tcall<uint32_t>(0x00523EC0, terrain(), matrix_of(hero()) + 0x30))) {
        return tr<"NOT INSIDE OF A BUILDING", "PAS À L'INTÉRIEUR D'UN BÂTIMENT", "NICHT IN EINEM GEBÄUDE", "NO DENTRO DE UN EDIFICIO", "NON DENTRO UN EDIFICIO">();
    }

    // Thrown or knocked down: the body belongs to the physics
    using get_t = uint32_t(__fastcall *)(uint32_t, uint32_t);
    const auto body = reinterpret_cast<get_t>(mem<uint32_t>(mem<uint32_t>(hero()) + 0x128))(hero(), 0);
    if (body == 0 || (mem<uint32_t>(body + 0x0C) & 0x80000) != 0) {
        return tr<"NOT RIGHT NOW", "PAS MAINTENANT", "GERADE NICHT", "AHORA NO", "NON ADESSO">();
    }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------
// Ground below a point

struct hit_t {
    vec3 point;
    vec3 normal;
};

bool ray_down(vec3 from, float depth, hit_t &hit)
{
    if (var<uint32_t>(0x00960070) == 0 || var<uint32_t>(0x00960064) == 0) {
        return false;
    }
    const vec3 to{from.x, from.y - depth, from.z};
    uint32_t region = 0;
    uint32_t entity = 0;
    uint32_t box = 0;
    return ccall<bool>(0x005C4DD0, &from, &to, var<uint32_t>(0x00960070), var<uint32_t>(0x00960064), &hit.point, &hit.normal,
                       &region, &entity, &box, false);
}

bool is_flat(vec3 middle, float reach)
{
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * PI / 4;
        const float r = reach * ((i & 1) != 0 ? 0.6f : 1.0f);
        hit_t hit;
        const vec3 from{middle.x + std::cos(angle) * r, middle.y + 2.5f, middle.z + std::sin(angle) * r};
        if (!ray_down(from, 5, hit) || std::abs(hit.point.y - middle.y) > 0.4f) {
            return false;
        }
    }
    return true;
}

// The city has invisible borders (glass_house_manager), behind them houses are only a backdrop without walls
bool is_in_city(vec3 position)
{
    const auto options = var<uint32_t>(0x0096858C);
    const bool limited = var<bool>(0x00921D78) && options != 0 && tcall<bool>(0x005B87E0, options, 0x7A);
    return !limited || ccall<uint32_t>(0x00532FF0, &position) != 0;
}

// The picture is covered meanwhile, so some hundred rays do no harm.
bool find_ground(const place_t &place, vec3 &result, bool &on_roof)
{
    constexpr float SKY = 420;
    on_roof = place.roof && g_cfg.roofs;
    if (on_roof) {
        float best = 1e9f;
        for (int ring = 0; ring <= 12; ++ring) {
            const float r = static_cast<float>(ring) * 5;
            const int steps = ring == 0 ? 1 : 6 + ring * 2;
            for (int i = 0; i < steps; ++i) {
                const float angle = 2 * PI * static_cast<float>(i) / static_cast<float>(steps);
                const vec3 from{place.at.x + std::cos(angle) * r, SKY, place.at.z + std::sin(angle) * r};
                hit_t hit;
                if (!ray_down(from, SKY + 30, hit) || hit.normal.y < 0.95f || hit.point.y < 12 || hit.point.y > 130) {
                    continue;
                }
                const float cost = r + std::abs(hit.point.y - 45) * 0.4f;
                if (cost < best && is_loaded(region_at(hit.point)) && is_in_city(hit.point) && is_flat(hit.point, 2.5f)) {
                    best = cost;
                    result = hit.point;
                }
            }
        }
        if (best < 1e8f) {
            return true;
        }
        on_roof = false;
    }

    // Straight below the known point first, then around it. In the first pass only below the open sky: a ray that
    // starts inside of a house finds a floor, too.
    float best = 1e9f;
    for (int round = 0; round < 22; ++round) {
        const bool open = round < 13;
        const int ring = open ? round : round - 13;
        const float r = static_cast<float>(ring) * 2.5f;
        const int steps = ring == 0 ? 1 : 8;
        for (int i = 0; i < steps; ++i) {
            const float angle = 2 * PI * static_cast<float>(i) / static_cast<float>(steps);
            const vec3 from{place.at.x + std::cos(angle) * r, place.at.y + 2, place.at.z + std::sin(angle) * r};
            hit_t hit;
            hit_t sky;
            if (ray_down(from, 60, hit) && hit.normal.y > 0.85f && r < best && is_flat(hit.point, 1) &&
                (!open || (ray_down({from.x, SKY, from.z}, SKY + 60, sky) && std::abs(sky.point.y - hit.point.y) < 0.5f))) {
                best = r;
                result = hit.point;
            }
        }
        if (best < 1e8f) {
            return true;
        }
    }

    hit_t hit;
    if (ray_down({place.at.x, place.at.y + 2, place.at.z}, 80, hit)) {
        result = hit.point;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------
// Sequence

enum class phase { off, map, cover, load, settle, uncover, letting_go };

constexpr float COVER_TIME = 0.45f;
constexpr float HERO_HEIGHT = 1.1f;  // of the origin above the soles, he drops the rest

struct item_t {
    enum kind_t { place, marker, waypoint } kind = marker;
    int index = 0;  // place: number, marker: type for the drawing
    vec2 at;        // metres east, north
    const char *name = "";
};

struct travel_t {
    phase now = phase::off;
    float time = 0;     // in this phase
    float waiting = 0;  // letting_go
    bool request = false;
    float pause_request = 0;  // seconds left to open the map after the pause menu
    bool muted = false;

    // Map
    vec2 view;     // metres east, north
    vec2 cursor;
    float scale = 0;  // pixels per metre, 0 = first picture
    float wanted_scale = 0;
    bool pointing = false;  // the mouse moves the cursor
    int hovered = -1;       // items
    std::vector<item_t> items;
    const char *reason = nullptr;
    float reason_age = 0;
    std::string note;
    float note_time = 0;
    bool pad_last = false;

    // Travel
    int target = -1;
    bool going_back = false;
    vec3 start;
    vec3 destination;
    float load_time = 0;
    int calm = 0;      // frames in which everything was loaded
    bool placed = false;
    bool on_roof = false;
    bool failed = false;

    // Waypoint
    bool waypoint = false;
    vec3 waypoint_at;
};

travel_t g;

struct tour_t {
    bool active = false;
    bool started = false;  // by the ini, only once
    int next = 0;
    int good = 0;
    float wait = 0;
    vec3 home;
};

tour_t g_tour;

void change(phase next)
{
    g.now = next;
    g.time = 0;
}

void stop_rumble()
{
    if (const auto manager = var<uint32_t>(0x009685DC); manager != 0) {
        const auto rumble = mem<uint32_t>(manager + 4);
        if (rumble != 0 && mem<bool>(rumble + 0x5C)) {
            tcall<void>(0x005BA4E0, rumble);
        }
    }
}

void mute()
{
    if (!g.muted) {
        g.muted = true;
        stop_rumble();
        ccall<void>(0x0050FA50, 0x7F, 0.0f, 0.13333334f, 1);
    }
}

void unmute()
{
    // The pause menu keeps the sounds stopped and starts them itself.
    if (g.muted && !mem<bool>(game() + 0x16C)) {
        ccall<void>(0x00520520);
        ccall<void>(0x0050FA50, 0xFF, 1.0f, 0.5f, 0);
    }
    g.muted = false;
}

void refresh_camera()
{
    if (const auto camera = chase_camera(); camera != 0) {
        using correct_t = void(__fastcall *)(uint32_t, uint32_t, float);
        reinterpret_cast<correct_t>(mem<uint32_t>(mem<uint32_t>(camera) + 0x2D0))(camera, 0, 0.0f);
    }
}

// The script function malor(vector3d,num): ends the moves of the hero, places him and lets the streamer look again
void put_hero(vec3 position)
{
    ccall<void>(0x0064D280, &position, 1);
    refresh_camera();
}

void set_waypoint(vec2 at)
{
    g.waypoint = true;
    g.waypoint_at = {-at.x, 0, -at.y};
}

void begin_travel(int target)
{
    g.target = target;
    g.start = hero_position();
    g.going_back = g.failed = g.placed = false;
    g.load_time = 0;
    mute();
    change(phase::cover);
    log_line("to '%s' from %.1f %.1f %.1f", target >= 0 ? PLACES[target].name.in_english() : "start", precise(g.start.x), precise(g.start.y),
             precise(g.start.z));
}

void go_back()
{
    log_line("no safe place at '%s' after %.1f s, back to the start", g.target >= 0 ? PLACES[g.target].name.in_english() : "start",
             precise(g.load_time));
    g.failed = true;
    g.going_back = true;
    g.placed = false;
    g.calm = 0;
    g.destination = g.start;
    put_hero(g.start);
    change(phase::load);
}

// Both streamers are idle, the script function wait_for_streamer_to_reach_equilibrium() asks the same
bool everything_is_loaded()
{
    return tcall<bool>(0x0053A850, terrain());
}

void advance_loading(float dt)
{
    g.load_time += dt;
    tcall<void>(0x00556FF0, terrain(), dt);

    const auto region = region_at(g.destination);
    g.calm = is_loaded(region) && everything_is_loaded() ? g.calm + 1 : 0;
    // The neighbours may take longer, the place itself is enough after a while
    const bool enough = g.calm >= 4 || (is_loaded(region) && g.time > g_cfg.timeout * 0.5f);

    if (g.placed) {
        if (g.calm >= 2 || g.time > 2) {
            change(phase::settle);
        }
        return;
    }
    if (enough) {
        if (g.going_back || g.target < 0) {
            put_hero(g.destination);
            g.placed = true;
            change(phase::load);
            return;
        }
        vec3 ground;
        if (find_ground(PLACES[g.target], ground, g.on_roof)) {
            ground.y += HERO_HEIGHT;
            g.destination = ground;
            put_hero(ground);
            g.placed = true;
            g.calm = 0;
            change(phase::load);
            return;
        }
        // The packs are there, the walls perhaps not yet
        if (g.time > 3) {
            go_back();
        }
    } else if (g.time > g_cfg.timeout) {
        if (!g.going_back) {
            go_back();
        } else {
            g.placed = true;
            put_hero(g.destination);
            change(phase::settle);
        }
    }
}

void report_arrival()
{
    const auto at = hero_position();
    hit_t hit;
    const bool ground = ray_down({at.x, at.y + 0.5f, at.z}, 80, hit);
    const auto region = region_at(at);
    const bool ok = !g.failed && ground && is_loaded(region) && flat_distance(at, g.destination) < 15 && at.y - hit.point.y < 4;
    log_line("%s '%s': hero %.1f %.1f %.1f, wanted %.1f %.1f %.1f, %s, %.2f above the ground, district %s, %.1f s",
             ok ? "OK" : "FAILED", g.target >= 0 ? PLACES[g.target].name.in_english() : "start", precise(at.x), precise(at.y), precise(at.z),
             precise(g.destination.x), precise(g.destination.y), precise(g.destination.z), g.on_roof ? "roof" : "ground",
             ground ? precise(at.y - hit.point.y) : -1.0, is_loaded(region) ? "loaded" : "missing", precise(g.load_time));
    g_tour.good += ok ? 1 : 0;
}

// ---------------------------------------------------------------------------------------------
// Items on the map

struct look_t {
    ui::symbol_id symbol;
    uint32_t color;
    float size;
    const char *name;
};

// Own numbers: the dots of the minimap (1 to 19) and the tokens of the game, by their kind
enum { TOKEN_PICKUP = 100, TOKEN_RACE = 104, TOKEN_VENOM_RACE = 105, TOKEN_TOUR = 106, TOKEN_TORCH = 108, CUSTOM_JOB = 120 };

look_t look_of(int type)
{
    switch (type) {
    case TOKEN_RACE: return {ui::SYM_FLAG, 0xFFFFFFFF, 15, tr<"WEB RACE", "COURSE", "RENNEN", "CARRERA", "GARA">()};
    case TOKEN_VENOM_RACE: return {ui::SYM_VENOM, 0xFFFFFFFF, 15, tr<"VENOM RACE", "COURSE DE VENOM", "VENOM-RENNEN", "CARRERA DE VENENO", "GARA DI VENOM">()};
    case TOKEN_TOUR: return {ui::SYM_CROSS, 0xFFFF8A2A, 14, tr<"COMBAT TOUR", "SESSION DE COMBAT", "KAMPFTOUR", "GIRA DE COMBATE", "TOUR VIGILANTE">()};
    case TOKEN_TORCH: return {ui::SYM_FLAG, 0xFFFFFFFF, 18, tr<"JOHNNY STORM RACE", "COURSE DE JOHNNY STORM", "JOHNNY-STORM-RENNEN", "CARRERA DE JOHNNY STORM", "GARA JOHNNY STORM">()};
    case CUSTOM_JOB: return {ui::SYM_DOT, ui::YELLOW, 14, tr<"CUSTOM JOB", "BOULOT PERSO", "EIGENER AUFTRAG", "ENCARGO PROPIO", "LAVORETTO EXTRA">()};
    case TOKEN_PICKUP: return {ui::SYM_GEM, 0xFFB18CFF, 10, tr<"TOKEN", "BONUS", "SYMBOL", "FICHA", "GETTONE">()};
    case 1: return {ui::SYM_GEM, ui::YELLOW, 21, tr<"MISSION", "MISSION", "MISSION", "MISIÓN", "MISSIONE">()};
    case 15:
    case 16: return {ui::SYM_DOT, ui::RED, 16, tr<"SOMEONE NEEDS HELP", "QUELQU'UN A BESOIN D'AIDE", "JEMAND BRAUCHT HILFE", "ALGUIEN NECESITA AYUDA", "QUALCUNO HA BISOGNO DI AIUTO">()};
    default: return {ui::SYM_DOT, 0xFF35E037, 11, tr<"POINT OF INTEREST", "LIEU À VOIR", "INTERESSANTER ORT", "PUNTO DE INTERÉS", "PUNTO DI INTERESSE">()};
    }
}

void collect_items()
{
    auto &items = g.items;
    items.clear();
    const auto add = [&items](int type, vec3 at) {
        items.push_back({item_t::marker, type, {-at.x, -at.z}, look_of(type).name});
    };

    // Tokens: races and combat tours have a dot on the minimap as long as they are open. Those to pick up are only
    // known while their district is loaded, so the map does not give away more than the surroundings.
    std::vector<uint32_t> dots;
    const auto manager = world() + 0x188;
    if (const auto list = mem<uint32_t>(manager); list != 0) {
        const int count = mem<int>(list + 4);
        const auto data = mem<uint32_t>(list + 8);
        for (int i = 0; data != 0 && i < count && i < 2000; ++i) {
            const auto token = mem<uint32_t>(data + static_cast<uint32_t>(i) * 4);
            const auto dot = token != 0 ? mem<uint32_t>(token + 0x2C) : 0;
            if (dot != 0) {
                dots.push_back(dot);
                if (mem<bool>(dot + 0x24)) {
                    add(100 + mem<int>(token + 0x1C), mem<vec3>(token + 0x10));
                }
            }
        }
    }
    if (const auto head = mem<uint32_t>(manager + 0x18 + 4); g_cfg.tokens && head != 0) {
        int limit = 500;
        for (auto node = mem<uint32_t>(head); node != head && node != 0 && limit > 0; node = mem<uint32_t>(node), --limit) {
            const auto token = mem<uint32_t>(node + 8);
            if (token != 0 && mem<int>(token + 0x1C) >= 0 && mem<int>(token + 0x1C) < 4) {
                add(TOKEN_PICKUP, mem<vec3>(token + 0x10));
            }
        }
    }

    // The jobs of the players
    float jobs[CUSTOM_JOB_MARKERS][2];
    for (int i = 0, count = custom_jobs_markers(jobs); i < count; ++i) {
        add(CUSTOM_JOB, {jobs[i][0], 0, jobs[i][1]});
    }

    // The free races against Johnny Storm
    float storm[4][2];
    for (int i = 0, count = storm_race_markers(storm); i < count; ++i) {
        add(TOKEN_TORCH, {storm[i][0], 0, storm[i][1]});
    }

    // Everything else from the minimap, inside of the front end of the game
    if (const auto front = var<uint32_t>(0x00937B18); front != 0) {
        const auto widget = mem<uint32_t>(front + 4);
        const auto first = widget != 0 ? mem<uint32_t>(widget + 0x368) : 0;
        const auto last = widget != 0 ? mem<uint32_t>(widget + 0x36C) : 0;
        for (auto i = first; first != 0 && i < last; i += 4) {
            const auto dot = mem<uint32_t>(i);
            const int type = mem<int>(dot + 0x20);
            if (mem<bool>(dot + 0x24) && !mem<bool>(dot + 0x26) && type > 0 && type < 20 && type != 2 &&
                mem<float>(dot + 0x18) <= mem<float>(widget + 0x3AC) && std::find(dots.begin(), dots.end(), dot) == dots.end()) {
                add(type, mem<vec3>(dot + 0x14));
            }
        }
    }

    // Large ones above small ones, the own ones on top
    std::stable_sort(items.begin(), items.end(), [](const item_t &a, const item_t &b) { return look_of(a.index).size < look_of(b.index).size; });
    if (g_cfg.travel) {
        for (int i = 0; i < PLACE_COUNT; ++i) {
            if (is_offered(i)) {
                items.push_back({item_t::place, i, {-PLACES[i].at.x, -PLACES[i].at.z}, PLACES[i].name.get()});
            }
        }
    }
    if (g.waypoint) {
        items.push_back({item_t::waypoint, 0, {-g.waypoint_at.x, -g.waypoint_at.z}, tr<"WAYPOINT", "REPÈRE", "WEGPUNKT", "MARCADOR", "SEGNALE">()});
    }
}

// ---------------------------------------------------------------------------------------------
// Input

enum command { CMD_OPEN, CMD_CLOSE, CMD_SELECT, CMD_WAYPOINT, CMD_NEXT, CMD_PREVIOUS, CMD_CENTER, CMD_TEST, CMD_COUNT };

struct input_t {
    bool down[CMD_COUNT]{};
    bool pressed[CMD_COUNT]{};
    vec2 move;    // units of the picture, right and up
    vec2 drag;    // of the map
    bool mouse = false;
    float zoom = 0;
};

bool g_down[CMD_COUNT]{};

bool window_is_active()
{
    const auto window = var<HWND>(0x00971F98);
    return window != nullptr && GetForegroundWindow() == window;
}

bool mouse_is_scaled()
{
    // render.cpp (MouseFix) turns the movement into "per 1/30 s"
    int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void *>(0x0081D24B), 4);
    return 0x0081D24Fu + static_cast<uint32_t>(rel) != 0x00820C70u;
}

input_t read_input(float dt)
{
    input_t in;
    const bool front = window_is_active();
    const auto key = [front](int code) { return front && code != 0 && (GetAsyncKeyState(code) & 0x8000) != 0; };
    const auto pad = [](const char *name) { return gamepad_button_down(name); };

    in.down[CMD_OPEN] = key(g_cfg.key) || gamepad_action_down("BackButton");
    in.down[CMD_TEST] = key(g_cfg.test_key);
    if (g.now != phase::off) {
        const auto axis = [](bool less, bool more) { return (more ? 1.0f : 0.0f) - (less ? 1.0f : 0.0f); };
        const bool circle_back = gamepad_circle_is_back();
        in.down[CMD_CLOSE] = key(VK_ESCAPE);
        in.down[CMD_SELECT] = key(VK_RETURN) || key(VK_LBUTTON);
        in.down[CMD_WAYPOINT] = key(VK_SPACE) || key(VK_MBUTTON);
        in.down[CMD_NEXT] = key('E') || (key(VK_TAB) && !key(VK_MENU));
        in.down[CMD_PREVIOUS] = key('Q');
        in.down[CMD_CENTER] = key(VK_BACK) || key('C');
        bool keys_used = std::any_of(std::begin(in.down) + 1, std::end(in.down), [](bool b) { return b; });

        const vec2 arrows{axis(key('A') || key(VK_LEFT), key('D') || key(VK_RIGHT)), axis(key('S') || key(VK_DOWN), key('W') || key(VK_UP))};
        in.move = {arrows.x * 700 * dt, arrows.y * 700 * dt};
        in.zoom = axis(key(VK_NEXT) || key(VK_SUBTRACT) || key(VK_OEM_MINUS), key(VK_PRIOR) || key(VK_ADD) || key(VK_OEM_PLUS)) * dt * 7;
        keys_used = keys_used || std::abs(arrows.x) + std::abs(arrows.y) + std::abs(in.zoom) > 0;

        if (const auto device = var<uint32_t>(0x00987948); front && device != 0) {
            const float unit = 0.9f * g_cfg.mouse * (mouse_is_scaled() ? 30 * dt : 1.0f);
            const vec2 way{static_cast<float>(mem<LONG>(device + 0x4C4)) * unit, -static_cast<float>(mem<LONG>(device + 0x4C8)) * unit};
            if (std::abs(way.x) + std::abs(way.y) > 0.01f) {
                keys_used = in.mouse = true;
                if (key(VK_RBUTTON)) {
                    in.drag = way;
                } else {
                    in.move = {in.move.x + way.x, in.move.y + way.y};
                }
            }
            in.zoom += static_cast<float>(mem<LONG>(device + 0x4CC)) / 120.0f;
        }

        float s[4]{};
        float l2 = 0;
        float r2 = 0;
        if (gamepad_axes(s, l2, r2)) {
            const float cross_x = axis(pad("dpad_left"), pad("dpad_right"));
            const float cross_y = axis(pad("dpad_down"), pad("dpad_up"));
            const float strength = std::min(std::hypot(s[0], s[1]), 1.0f) * 950 * g_cfg.stick * dt;
            in.move.x += s[0] * strength + cross_x * 450 * dt;
            in.move.y += s[1] * strength + cross_y * 450 * dt;
            in.drag.x -= s[2] * 1100 * g_cfg.stick * dt;
            in.drag.y -= s[3] * 1100 * g_cfg.stick * dt;
            in.zoom += (r2 - l2) * dt * 7;
            in.down[CMD_CLOSE] = in.down[CMD_CLOSE] || pad(circle_back ? "circle" : "triangle");
            in.down[CMD_SELECT] = in.down[CMD_SELECT] || pad("cross");
            in.down[CMD_WAYPOINT] = in.down[CMD_WAYPOINT] || pad("square");
            in.down[CMD_NEXT] = in.down[CMD_NEXT] || pad("r1");
            in.down[CMD_PREVIOUS] = in.down[CMD_PREVIOUS] || pad("l1");
            in.down[CMD_CENTER] = in.down[CMD_CENTER] || pad("r3");
            const float used = std::abs(s[0]) + std::abs(s[1]) + std::abs(s[2]) + std::abs(s[3]) + l2 + r2 + std::abs(cross_x) + std::abs(cross_y);
            if (keys_used) {
                g.pad_last = false;
            } else if (used > 0.3f || pad("cross") || pad("square") || pad("l1") || pad("r1")) {
                g.pad_last = true;
            }
        } else {
            g.pad_last = false;
        }
    }

    for (int i = 0; i < CMD_COUNT; ++i) {
        in.pressed[i] = in.down[i] && !g_down[i];
        g_down[i] = in.down[i];
    }
    return in;
}

// ---------------------------------------------------------------------------------------------
// Map

// Land, metres east and north
constexpr float WEST = -650, EAST = 1600, SOUTH = -1780, NORTH = 1650;
constexpr float DEFAULT_SCALE = 0.75f;  // units per metre

float unit()
{
    return ui::screen_size().y / 1080;
}

float smallest_scale()
{
    return ui::screen_size().y / 3700;
}

void show_note(const char *text)
{
    g.note = text;
    g.note_time = 2.2f;
}

void open_map()
{
    const auto at = hero_position();
    g.view = g.cursor = {-at.x, -at.z};
    g.scale = g.wanted_scale = DEFAULT_SCALE * unit();
    g.hovered = -1;
    g.note_time = 0;
    g.reason = find_reason();
    g.reason_age = 0;
    gamepad_usage usage{};
    g.pad_last = gamepad_last_used(usage) && usage.idle_seconds < 1;
    std::fill(std::begin(g_down), std::end(g_down), true);  // keys that are held already do not count
    world_map::prepare();
    collect_items();
    mute();
    change(phase::map);
    log_line("map open, mission type %d, %s, %d items", mission_type(), g.reason != nullptr ? g.reason : "travel possible",
             static_cast<int>(g.items.size()));
}

void close_map()
{
    unmute();
    g.waiting = 1.5f;
    change(phase::letting_go);
}

void select_place(int step)
{
    if (!g_cfg.travel) {
        return;
    }
    static int s_current = -1;
    if (g.hovered >= 0 && g.items[static_cast<size_t>(g.hovered)].kind == item_t::place) {
        s_current = g.items[static_cast<size_t>(g.hovered)].index;
    } else if (s_current < 0) {
        s_current = step > 0 ? PLACE_COUNT - 1 : 0;
    }
    do {
        s_current = (s_current + step + PLACE_COUNT) % PLACE_COUNT;
    } while (!is_offered(s_current));
    g.cursor = {-PLACES[s_current].at.x, -PLACES[s_current].at.z};
    g.pointing = false;
}

void advance_map(const input_t &in, float dt)
{
    const auto screen = ui::screen_size();
    const float u = unit();

    g.reason_age += dt;
    if (g.reason_age > 0.5f) {
        g.reason_age = 0;
        g.reason = find_reason();
    }
    g.note_time = std::max(g.note_time - dt, 0.0f);

    if (in.pressed[CMD_NEXT] || in.pressed[CMD_PREVIOUS]) {
        select_place(in.pressed[CMD_NEXT] ? 1 : -1);
    }
    if (in.pressed[CMD_CENTER]) {
        const auto at = hero_position();
        g.view = g.cursor = {-at.x, -at.z};
        g.wanted_scale = DEFAULT_SCALE * u;
    }

    // Zoom towards the cursor
    g.wanted_scale = std::clamp(g.wanted_scale * std::pow(1.18f, in.zoom), smallest_scale(), 2.6f * u);
    const float scale = g.scale + (g.wanted_scale - g.scale) * (1 - std::exp(-dt * 14));
    g.view = {g.cursor.x + (g.view.x - g.cursor.x) * g.scale / scale, g.cursor.y + (g.view.y - g.cursor.y) * g.scale / scale};
    g.scale = scale;

    const float metres = u / g.scale;
    const bool moved = std::abs(in.move.x) + std::abs(in.move.y) > 1e-3f;
    if (moved) {
        g.pointing = in.mouse;
    }
    g.cursor.x = std::clamp(g.cursor.x + (in.move.x - in.drag.x) * metres, WEST - 200, EAST + 200);
    g.cursor.y = std::clamp(g.cursor.y + (in.move.y - in.drag.y) * metres, SOUTH - 200, NORTH + 200);
    g.view.x -= in.drag.x * metres;
    g.view.y -= in.drag.y * metres;

    // The view follows when the cursor comes near the edge
    const vec2 half{screen.x * 0.5f / g.scale, screen.y * 0.5f / g.scale};
    const vec2 inner{half.x * 0.72f, half.y * 0.6f};
    const float follow = 1 - std::exp(-dt * 10);
    g.view.x += (std::clamp(g.view.x, g.cursor.x - inner.x, g.cursor.x + inner.x) - g.view.x) * follow;
    g.view.y += (std::clamp(g.view.y, g.cursor.y - inner.y, g.cursor.y + inner.y) - g.view.y) * follow;
    // A mouse is faster than that, the cursor stays in the picture
    if (g.pointing) {
        g.cursor.x = std::clamp(g.cursor.x, g.view.x - half.x * 0.98f, g.view.x + half.x * 0.98f);
        g.cursor.y = std::clamp(g.cursor.y, g.view.y - half.y * 0.98f, g.view.y + half.y * 0.98f);
    }

    // Nearest item, destinations are preferred
    g.hovered = -1;
    float best = 30 * metres;
    for (size_t i = 0; i < g.items.size(); ++i) {
        const auto &item = g.items[i];
        const float distance = std::hypot(item.at.x - g.cursor.x, item.at.y - g.cursor.y) * (item.kind == item_t::marker ? 1.0f : 0.6f);
        if (distance < best) {
            best = distance;
            g.hovered = static_cast<int>(i);
        }
    }
    if (g.hovered >= 0 && !moved && !g.pointing) {
        const auto &item = g.items[static_cast<size_t>(g.hovered)];
        const float pull = 1 - std::exp(-dt * 9);
        g.cursor.x += (item.at.x - g.cursor.x) * pull;
        g.cursor.y += (item.at.y - g.cursor.y) * pull;
    }

    if (in.pressed[CMD_CLOSE] || in.pressed[CMD_OPEN]) {
        close_map();
        return;
    }

    const auto *item = g.hovered >= 0 ? &g.items[static_cast<size_t>(g.hovered)] : nullptr;
    if (in.pressed[CMD_SELECT] && item != nullptr && item->kind == item_t::place) {
        g.reason = find_reason();
        if (g.reason != nullptr) {
            show_note(g.reason);
        } else if (is_locked(region_at(PLACES[item->index].at))) {
            show_note(tr<"THIS PART OF THE CITY IS STILL CLOSED", "CE QUARTIER EST ENCORE FERMÉ", "DIESER STADTTEIL IST NOCH GESPERRT", "ESTA ZONA AÚN ESTÁ CERRADA", "QUESTA ZONA È ANCORA CHIUSA">());
        } else if (is_undiscovered(item->index)) {
            show_note(tr<"GET THERE ON YOUR OWN ONCE, THE SHIPS SHOW THE WAY", "VAS-Y D'ABORD PAR TES PROPRES MOYENS, LES BATEAUX MONTRENT LE CHEMIN", "KOMM ERST EINMAL SELBST DORTHIN, DIE SCHIFFE ZEIGEN DEN WEG", "LLEGA ANTES POR TU CUENTA, LOS BARCOS MARCAN EL CAMINO", "ARRIVACI PRIMA DA SOLO, LE NAVI INDICANO LA STRADA">());
        } else {
            begin_travel(item->index);
        }
    } else if (g_cfg.waypoint && (in.pressed[CMD_WAYPOINT] || in.pressed[CMD_SELECT])) {
        if (item != nullptr && item->kind == item_t::waypoint) {
            g.waypoint = false;
        } else {
            set_waypoint(item != nullptr ? item->at : g.cursor);
        }
        collect_items();
        g.hovered = -1;
    }
}

// ---------------------------------------------------------------------------------------------
// Test: travels to every place and writes the result into usm_modern.log

void advance_tour(float dt, bool started)
{
    auto &t = g_tour;
    if (started && !t.active) {
        t.active = true;
        t.next = t.good = 0;
        t.wait = 1;
        t.home = hero_position();
        log_line("test: %d places", PLACE_COUNT);
    }
    if (!t.active || g.now != phase::off || !in_normal_play()) {
        return;
    }
    t.wait -= dt;
    if (t.wait > 0) {
        return;
    }

    t.wait = 2.5f;
    if (t.next == PLACE_COUNT) {
        log_line("test finished: %d of %d places are good", t.good, PLACE_COUNT);
        t.active = false;
        g.destination = t.home;
        begin_travel(-1);
        return;
    }
    const auto &place = PLACES[t.next];
    if (const char *reason = find_reason(); reason != nullptr) {
        log_line("test: '%s' waits, %s", place.name.in_english(), reason);
        t.wait = 5;
        return;
    }
    if (!is_offered(t.next) || is_locked(region_at(place.at))) {
        log_line("SKIPPED '%s': district is locked", place.name.in_english());
        ++t.next;
        return;
    }
    begin_travel(t.next++);
}

// ---------------------------------------------------------------------------------------------
// Step of the game

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_original_step = 0x0055D780;

// The first page of the pause menu without a question. nullptr = other page or no pause
uint32_t pause_page()
{
    const auto system = var<uint32_t>(0x00937B1C);
    if (main_menu_entry::is_asking() || hero_menu_is_open() || system == 0 || mem<int>(system + 0x0C) != 2 || mem<uint32_t>(system + 4) == 0) {
        return 0;
    }
    const auto page = mem<uint32_t>(mem<uint32_t>(system + 4) + 8);
    return page != 0 && mem<uint32_t>(page) == 0x00893F38 && !mem<bool>(page + 0xF8) && !mem<bool>(page + 0x2C) &&
                   mem<int>(page + 0x30) == 0
               ? page
               : 0;
}

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    const float passed = std::clamp(dt, 0.0f, 0.1f);
    const auto in = read_input(std::max(passed, 0.001f));
    const auto run = [&] { reinterpret_cast<step_t>(g_original_step)(self, 0, dt); };
    g.time += passed;

    if (g.now == phase::off) {
        // From the pause menu: continue like with its own button, then open the map
        if (g_cfg.pause && in.pressed[CMD_OPEN] && travel_available()) {
            if (const auto page = pause_page(); page != 0) {
                tcall<void>(0x00630390, page, 0);
                g.pause_request = 3;
            }
        }
        g.pause_request -= passed;
        if (g.pause_request > 0 && in_normal_play()) {
            g.pause_request = 0;
            g.request = true;
        }

        static float s_playing = 0;
        s_playing = in_normal_play() ? s_playing + passed : 0;
        const bool by_ini = g_cfg.test_tour && !g_tour.started && s_playing > 6;
        g_tour.started = g_tour.started || by_ini;
        advance_tour(passed, by_ini || (in.pressed[CMD_TEST] && s_playing > 1));

        if (g.now == phase::off && g.request && s_playing > 0) {
            open_map();
        }
        g.request = false;

        if (g.waypoint && hero() != 0 && mem<uint32_t>(hero() + 0x14) != 0 && flat_distance(hero_position(), g.waypoint_at) < g_cfg.arrive) {
            g.waypoint = false;
        }
        if (g.now == phase::off) {
            run();
            return;
        }
    }

    switch (g.now) {
    case phase::map:
        if (!in_normal_play()) {
            unmute();
            change(phase::off);
            run();
            return;
        }
        advance_map(in, std::max(passed, 0.001f));
        break;

    case phase::cover:
        if (g.time >= COVER_TIME) {
            g.calm = 0;
            if (g.target >= 0) {
                g.destination = PLACES[g.target].at;
            }
            put_hero(g.destination);
            change(phase::load);
        }
        break;

    case phase::load:
        // Should loading ever need the rest of the step, it gets it, with the hero held in place
        if (g.time > 8 && !g.placed) {
            run();
            tcall<void>(0x00530460, world(), &g.destination, 0, 1);
        }
        advance_loading(passed);
        break;

    case phase::settle:
        run();
        if (hero() != 0 && hero_position().y < g.destination.y - 8 && !g.going_back) {
            log_line("fell to %.1f below '%s'", precise(hero_position().y), g.target >= 0 ? PLACES[g.target].name.in_english() : "start");
            go_back();
            return;
        }
        if (g.time > 0.7f) {
            report_arrival();
            unmute();
            change(phase::uncover);
        }
        return;

    case phase::uncover:
        run();
        if (g.time >= COVER_TIME) {
            change(phase::off);
        }
        return;

    case phase::letting_go:
        // The game must not see the keys that closed the map: Esc would open the pause menu
        g.waiting -= passed;
        if (g.waiting <= 0 || !std::any_of(std::begin(in.down), std::end(in.down), [](bool b) { return b; })) {
            change(phase::off);
        }
        break;

    case phase::off:
        break;
    }
    ccall<void>(0x00551C20, dt);  // the sounds fade out and in
}

// The key of the original map (action BackButton) was pressed
void __fastcall open_original_map(uint32_t map)
{
    if (g.now == phase::off && !arena::is_session() && !mem<bool>(map + 0x5C6) && in_normal_play() && ui::ready(ui::device()) &&
        !is_interior(tcall<uint32_t>(0x00523EC0, terrain(), matrix_of(hero()) + 0x30))) {
        g.request = true;
        return;
    }
    tcall<void>(0x00638570, map);
}

// ---------------------------------------------------------------------------------------------
// Picture

constexpr uint32_t WATER = 0xFF1C3A5E;

enum class hint_id { always, waypoint, places };

struct hint_t {
    const char *keys;
    std::string pad;
    const char *label;
    hint_id id = hint_id::always;
};

float hint_width(const ui::canvas &c, const char *key, const char *label)
{
    return c.text_width(ui::FONT_NARROW, key, 24 * c.u) + c.text_width(ui::FONT_TEXT, label, 24 * c.u) + 66 * c.u;
}

// scale: smaller when all of them together do not fit
float draw_hint(ui::canvas &c, const char *key, const char *label, float x, float y, float scale = 1, uint32_t color = ui::PAPER)
{
    const float u = c.u * scale;
    const float w = c.text_width(ui::FONT_NARROW, key, 24 * u) + 20 * u;
    c.box(x, y - 25 * u, w, 34 * u, 0, ui::PAPER);
    c.frame(x, y - 25 * u, w, 34 * u, 0, 3 * u, ui::INK);
    c.text(ui::FONT_NARROW, key, x + w * 0.5f, y, 24 * u, ui::INK, 0.5f);
    c.text(ui::FONT_TEXT, label, x + w + 12 * u, y, 24 * u, color);
    return x + w + 12 * u + c.text_width(ui::FONT_TEXT, label, 24 * u) + 34 * u;
}

void draw_banner(ui::canvas &c, const char *text, float y, uint32_t color)
{
    const float u = c.u;
    const float w = c.text_width(ui::FONT_TEXT, text, 30 * u) + 64 * u;
    const float x = (c.width - w) * 0.5f;
    c.panel(x, y, w, 52 * u, ui::TILT, color);
    c.text(ui::FONT_TEXT, text, c.width * 0.5f + 4 * u, y + 37 * u, 30 * u, ui::PAPER, 0.5f);
}

std::string distance_text(vec2 at)
{
    const auto from = hero_position();
    const float metres = std::hypot(at.x + from.x, at.y + from.z);
    char text[24];
    if (metres < 1000) {
        std::snprintf(text, sizeof(text), "%d m", static_cast<int>(metres + 0.5f));
    } else {
        std::snprintf(text, sizeof(text), "%.1f km", precise(metres * 0.001f));
    }
    return text;
}

// Name, distance and what happens on a click, next to the item
void draw_card(ui::canvas &c, const item_t &item, vec2 at, bool closed)
{
    const float u = c.u;
    std::string second = distance_text(item.at);
    if (item.kind == item_t::place) {
        second = std::string{PLACES[item.index].area.get()} + "  \x95  " + second;
    }
    // The last line is a key with its effect or, in red, why nothing happens
    const char *third = tr<"SET WAYPOINT", "PLACER UN REPÈRE", "WEGPUNKT SETZEN", "PONER MARCADOR", "METTI SEGNALE">();
    uint32_t color = ui::CYAN;
    bool possible = item.kind == item_t::place || g_cfg.waypoint;
    if (item.kind == item_t::waypoint) {
        third = tr<"REMOVE WAYPOINT", "RETIRER LE REPÈRE", "WEGPUNKT ENTFERNEN", "QUITAR MARCADOR", "TOGLI SEGNALE">();
    } else if (item.kind == item_t::place) {
        third = is_undiscovered(item.index) ? tr<"NOT VISITED YET", "PAS ENCORE VISITÉ", "NOCH NICHT BESUCHT", "AÚN SIN VISITAR", "NON ANCORA VISITATO">()
                : closed              ? tr<"STILL CLOSED", "ENCORE FERMÉ", "NOCH GESPERRT", "AÚN CERRADO", "ANCORA CHIUSO">()
                : g.reason != nullptr ? g.reason
                                      : tr<"TRAVEL", "VOYAGER", "REISEN", "VIAJAR", "VIAGGIA">();
        possible = !closed && g.reason == nullptr;
        color = possible ? ui::YELLOW : ui::RED;
    } else if (!g_cfg.waypoint) {
        third = "";
    }

    const char *key = !g.pad_last ? "ENTER" : pad_button_name("cross", menu_shared::current_style(true));
    const float cap = possible ? c.text_width(ui::FONT_NARROW, key, 24 * u) + 32 * u : 0;

    const float w = std::max({c.text_width(ui::FONT_TEXT, item.name, 32 * u), c.text_width(ui::FONT_TEXT, second.c_str(), 22 * u),
                              cap + c.text_width(ui::FONT_TEXT, third, 24 * u)}) + 44 * u;
    const float h = (possible ? 134 : (third[0] == 0 ? 88 : 118)) * u;
    float x = at.x + 40 * u;
    float y = at.y - h * 0.5f;
    if (x + w > c.width - 24 * u) {
        x = at.x - 40 * u - w;
    }
    y = std::clamp(y, 24 * u, c.height - h - 100 * u);
    c.panel(x, y, w, h, 0, ui::with_alpha(ui::NIGHT, 0.95f));
    c.keyline(x, y, w, h, 0);
    c.text(ui::FONT_TEXT, item.name, x + 22 * u, y + 40 * u, 32 * u, ui::PAPER);
    c.text(ui::FONT_TEXT, second.c_str(), x + 22 * u, y + 68 * u, 22 * u, ui::MUTED);
    if (possible) {
        draw_hint(c, key, third, x + 22 * u, y + 109 * u, 1, color);
    } else {
        c.text(ui::FONT_TEXT, third, x + 22 * u, y + 99 * u, 24 * u, color);
    }
}

void draw_map(ui::canvas &c, float share)
{
    const float u = c.u;
    c.box(-2, -2, c.width + 4, c.height + 4, 0, WATER);
    const auto place = [&](vec2 at) -> vec2 {
        return {c.width * 0.5f + (at.x - g.view.x) * g.scale, c.height * 0.5f - (at.y - g.view.y) * g.scale};
    };
    const auto outside = [&](vec2 at, float edge) {
        return at.x < -edge || at.y < -edge || at.x > c.width + edge || at.y > c.height + edge;
    };

    const auto draw_tile = [&](const world_map::tile &t) {
        // Half a pixel more, so there are no gaps. u runs from the highest x to the lowest, v from the lowest z up.
        const auto a = place({-t.x1, -t.z0});
        const auto b = place({-t.x0, -t.z1});
        if (b.x < 0 || b.y < 0 || a.x > c.width || a.y > c.height) {
            return;
        }
        const float x0 = a.x - 0.5f, y0 = a.y - 0.5f, x1 = b.x + 0.5f, y1 = b.y + 0.5f;
        // Colours of the minimap, without its round edge
        c.map_tile(t.texture, {{x0, y0}, {x1, y0}, {x0, y1}, {x1, y1}}, {{0.002f, 0.002f}, {0.998f, 0.002f}, {0.002f, 0.998f}, {0.998f, 0.998f}},
                   {0, 0}, 1e5f, WATER);
    };
    for (const auto &t : world_map::tiles()) {
        draw_tile(t);
    }
    if (const auto *own = liberty::map_picture(); own != nullptr) {
        draw_tile({own->texture, own->x0, own->z0, own->x1, own->z1});
    }

    for (const auto &item : g.items) {
        const auto at = place(item.at);
        if (item.kind != item_t::marker || outside(at, 30 * u)) {
            continue;
        }
        const auto look = look_of(item.index);
        c.disc(at, (look.size + 3) * u, ui::with_alpha(ui::INK, 0.55f));
        c.symbol(look.symbol, at, look.size * u, look.color);
    }
    std::vector<bool> closed(static_cast<size_t>(PLACE_COUNT));
    for (const auto &item : g.items) {
        const auto at = place(item.at);
        if (item.kind != item_t::place) {
            continue;
        }
        const auto index = static_cast<size_t>(item.index);
        closed[index] = is_locked(region_at(PLACES[index].at)) || is_undiscovered(item.index);
        if (outside(at, 30 * u)) {
            continue;
        }
        const bool can = !closed[index] && g.reason == nullptr;
        c.disc(at, 22 * u, ui::INK);
        c.disc(at, 18.5f * u, ui::PAPER);
        c.disc(at, 15.5f * u, can ? ui::RED : ui::INACTIVE);
        c.symbol(ui::SYM_WEB, at, 14 * u, 0xFFFFFFFF);
    }
    if (g.waypoint) {
        const auto at = place({-g.waypoint_at.x, -g.waypoint_at.z});
        c.disc(at, 20 * u, ui::INK);
        c.disc(at, 16 * u, ui::CYAN);
        c.symbol(ui::SYM_FLAG, at, 13 * u, 0xFFFFFFFF);
    }

    // The hero
    const auto matrix = matrix_of(hero());
    const auto me = place({-mem<float>(matrix + 0x30), -mem<float>(matrix + 0x38)});
    const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(GetTickCount() % 6283) * 0.004f);
    c.disc(me, (26 + 10 * pulse) * u, ui::with_alpha(ui::YELLOW, 0.5f - 0.3f * pulse), (22 + 10 * pulse) * u);
    c.symbol(ui::SYM_ARROW, me, 24 * u, 0xFFFFFFFF, std::atan2(-mem<float>(matrix + 0x20), mem<float>(matrix + 0x28) * -1.0f));

    // Cursor
    const auto m = place(g.cursor);
    const float gap = (g.hovered >= 0 ? 30.0f : 12.0f) * u;
    for (int i = 0; i < 2; ++i) {
        const float t = (i == 0 ? 7.0f : 3.0f) * u;
        const uint32_t color = i == 0 ? ui::INK : (g.hovered >= 0 ? ui::YELLOW : ui::PAPER);
        const float l = (i == 0 ? 20.0f : 16.0f) * u;
        const float s = gap - (i == 0 ? 0.0f : -2.0f) * u;
        c.box(m.x - s - l, m.y - t * 0.5f, l, t, 0, color);
        c.box(m.x + s, m.y - t * 0.5f, l, t, 0, color);
        c.box(m.x - t * 0.5f, m.y - s - l, t, l, 0, color);
        c.box(m.x - t * 0.5f, m.y + s, t, l, 0, color);
    }

    const float margin = ui::standard_margin(c.width, c.height);

    // Title
    const char *title = tr<"CITY MAP", "PLAN DE LA VILLE", "STADTPLAN", "MAPA DE LA CIUDAD", "MAPPA DELLA CITTÀ">();
    const float title_width = std::max(c.text_width(ui::FONT_NARROW, title, 62 * u) + 100 * u, 400 * u);
    c.panel(margin, margin * 0.75f, title_width, 84 * u, ui::TILT, ui::RED);
    c.dots(margin, margin * 0.75f, title_width, 84 * u, ui::TILT, ui::RED, ui::RED_DARK, 13 * u, true);
    c.title(title, margin + 44 * u, margin * 0.75f + 63 * u, 62 * u, 4 * u);
    if (share < 1) {
        char text[64];
        std::snprintf(text, sizeof(text), tr<"LOADING MAP  %d%%", "CHARGEMENT DE LA CARTE  %d%%", "KARTE WIRD GELADEN  %d%%", "CARGANDO MAPA  %d%%", "CARICAMENTO MAPPA  %d%%">(), static_cast<int>(share * 100));
        c.text(ui::FONT_TEXT, text, margin + 12 * u, margin * 0.75f + 122 * u, 24 * u, ui::PAPER);
    }

    // Legend, only what there is
    struct entry {
        int type;
        const char *name;
    };
    std::vector<entry> legend;
    for (const int type : {1, 15, static_cast<int>(TOKEN_RACE), static_cast<int>(TOKEN_VENOM_RACE), static_cast<int>(TOKEN_TORCH),
                           static_cast<int>(TOKEN_TOUR), static_cast<int>(CUSTOM_JOB), static_cast<int>(TOKEN_PICKUP), 13}) {
        const char *name = look_of(type).name;
        if (std::any_of(g.items.begin(), g.items.end(), [name](const item_t &i) { return i.kind == item_t::marker && std::strcmp(i.name, name) == 0; })) {
            legend.push_back({type, name});
        }
    }
    const float strip = 74 * u;
    const float rows = static_cast<float>(legend.size() + (g_cfg.travel ? 1 : 0));
    if (rows > 0) {
        const float h = rows * 38 * u + 26 * u;
        const float x = margin;
        float y = c.height - strip - h - 28 * u;
        const char *travel = tr<"FAST TRAVEL", "VOYAGE RAPIDE", "SCHNELLREISE", "VIAJE RÁPIDO", "VIAGGIO RAPIDO">();
        float w = std::max(330 * u, g_cfg.travel ? c.text_width(ui::FONT_TEXT, travel, 23 * u) + 84 * u : 0);
        for (const auto &e : legend) {
            w = std::max(w, c.text_width(ui::FONT_TEXT, e.name, 23 * u) + 84 * u);
        }
        c.panel(x, y, w, h, 0, ui::with_alpha(ui::NIGHT, 0.9f));
        y += 32 * u;
        if (g_cfg.travel) {
            c.disc({x + 30 * u, y}, 14 * u, ui::PAPER);
            c.disc({x + 30 * u, y}, 12 * u, ui::RED);
            c.symbol(ui::SYM_WEB, {x + 30 * u, y}, 11 * u);
            c.text(ui::FONT_TEXT, travel, x + 58 * u, y + 8 * u, 23 * u, ui::PAPER);
            y += 38 * u;
        }
        for (const auto &e : legend) {
            const auto look = look_of(e.type);
            c.symbol(look.symbol, {x + 30 * u, y}, std::min(look.size, 15.0f) * u, look.color);
            c.text(ui::FONT_TEXT, e.name, x + 58 * u, y + 8 * u, 23 * u, ui::PAPER);
            y += 38 * u;
        }
    }

    // Hints
    const auto pad_name = [style = menu_shared::current_style(true)](const char *button) {
        return std::string{pad_button_name(button, style)};
    };
    c.box(0, c.height - strip, c.width, strip, 0, ui::with_alpha(ui::NIGHT, 0.92f));
    c.box(0, c.height - strip, c.width, 4 * u, 0, ui::INK);
    const bool circle = gamepad_circle_is_back();
    const char *stick = tr<"R STICK", "STICK D", "R-STICK", "STICK DER", "LEV. DX">();
    const hint_t hints[] = {
        {buttons::ENTER.get(), pad_name("cross"), tr<"SELECT", "VALIDER", "AUSWAHL", "SELECCIONAR", "SELEZIONA">()},
        {buttons::SPACE.get(), pad_name("square"), tr<"WAYPOINT", "REPÈRE", "WEGPUNKT", "MARCADOR", "SEGNALE">(),
         hint_id::waypoint},
        {"Q / E", pad_name("l1") + " / " + pad_name("r1"), tr<"PLACES", "LIEUX", "ORTE", "LUGARES", "LUOGHI">(), hint_id::places},
        {tr<"WHEEL", "MOLETTE", "MAUSRAD", "RUEDA", "ROTELLA">(), pad_name("l2") + " / " + pad_name("r2"), tr<"ZOOM", "ZOOM", "ZOOM", "ZOOM", "ZOOM">()},
        {tr<"RIGHT MOUSE", "CLIC DROIT", "RECHTE MAUS", "CLIC DERECHO", "CLIC DESTRO">(), stick,
         tr<"MOVE MAP", "DÉPLACER", "KARTE BEWEGEN", "MOVER MAPA", "SCORRI MAPPA">()},
        {"C", pad_name("r3"), tr<"MY POSITION", "MA POSITION", "MEINE POSITION", "MI POSICIÓN", "MIA POSIZIONE">()},
        {buttons::ESC.get(), pad_name(circle ? "circle" : "triangle"),
         tr<"BACK", "RETOUR", "ZURÜCK", "ATRÁS", "INDIETRO">()}};
    const auto key_of = [](const hint_t &h) { return g.pad_last ? h.pad.c_str() : h.keys; };
    const auto is_used = [](const hint_t &h) {
        return (g_cfg.waypoint || h.id != hint_id::waypoint) && (g_cfg.travel || h.id != hint_id::places);
    };
    float all = -34 * u;
    for (const auto &h : hints) {
        all += is_used(h) ? hint_width(c, key_of(h), h.label) : 0;
    }
    const float scale = std::min(1.0f, (c.width - 2 * margin) / std::max(all, 1.0f));
    float x = margin;
    for (const auto &h : hints) {
        if (is_used(h)) {
            x = draw_hint(c, key_of(h), h.label, x, c.height - strip * 0.5f + 10 * u * scale, scale);
        }
    }

    if (g.hovered >= 0) {
        const auto &item = g.items[static_cast<size_t>(g.hovered)];
        draw_card(c, item, place(item.at), item.kind == item_t::place && closed[static_cast<size_t>(item.index)]);
    }
    if (g.note_time > 0) {
        c.alpha = std::min(g.note_time * 3, 1.0f);
        draw_banner(c, g.note.c_str(), c.height * 0.2f, ui::RED_DARK);
        c.alpha = 1;
    }
}

// Strips from both sides, k = 0 open to 1 covered
void draw_cover(ui::canvas &c, float k, bool leaving)
{
    constexpr int STRIPS = 6;
    const float u = c.u;
    const float h = c.height / STRIPS;
    const float reach = h * ui::TILT + 60 * u;
    const float whole = c.width + 2 * reach;
    for (int i = 0; i < STRIPS; ++i) {
        const float late = 0.07f * static_cast<float>(i);
        float t = std::clamp((k - late) / (1 - 0.07f * (STRIPS - 1)), 0.0f, 1.0f);
        t = t * t * (3 - 2 * t);
        if (t <= 0) {
            continue;
        }
        const bool from_left = ((i & 1) == 0) != leaving;
        const float y = h * static_cast<float>(i);
        const float w = whole * t;
        const float edge = t < 1 ? 26 * u : 0;
        const float x = from_left ? -reach : c.width + reach - w;
        c.box(from_left ? x : x - edge, y - 1, w + edge, h + 2, ui::TILT, (i & 1) == 0 ? ui::RED : ui::CYAN);
        c.box(x, y - 1, w, h + 2, ui::TILT, ui::NIGHT);
        c.dots(x, y - 1, w, h + 2, ui::TILT, ui::NIGHT, ui::NIGHT_DOTS, 20 * u, true);
    }

    const float a = std::clamp((k - 0.75f) * 4, 0.0f, 1.0f);
    if (a <= 0) {
        return;
    }
    c.alpha = a;
    const vec2 m{c.width * 0.5f, c.height * 0.5f};
    const char *name = g.going_back || g.target < 0 ? tr<"BACK AGAIN", "DE RETOUR", "ZURÜCK", "DE VUELTA", "DI NUOVO QUI">() : PLACES[g.target].name.get();
    const char *area = g.going_back || g.target < 0 ? "" : PLACES[g.target].area.get();
    const float size = 84 * u * std::min(1.0f, (c.width - 320 * u) / c.text_width(ui::FONT_TEXT, name, 84 * u));
    const float w = std::max(c.text_width(ui::FONT_TEXT, name, size) + 130 * u, 560 * u);
    c.misprint(m.x - w * 0.5f, m.y - 70 * u, w, 140 * u, ui::TILT, 10 * u);
    c.panel(m.x - w * 0.5f, m.y - 70 * u, w, 140 * u, ui::TILT, ui::RED);
    c.dots(m.x - w * 0.5f, m.y - 70 * u, w, 140 * u, ui::TILT, ui::RED, ui::RED_DARK, 16 * u, true);
    c.title(name, m.x, m.y + 30 * u, size, 5 * u, 0.5f);
    c.text(ui::FONT_TEXT, area, m.x, m.y - 100 * u, 36 * u, ui::YELLOW, 0.5f);
    const float turn = static_cast<float>(GetTickCount() % 3000) / 3000 * 2 * PI;
    c.symbol(ui::SYM_WEB, {m.x, m.y + 150 * u}, 36 * u, ui::PAPER, turn);
    c.alpha = 1;
}

void draw_overlay(ui::canvas &c, float share)
{
    switch (g.now) {
    case phase::map: draw_map(c, share); break;
    case phase::cover: draw_cover(c, std::min(g.time / COVER_TIME, 1.0f), false); break;
    case phase::load:
    case phase::settle: draw_cover(c, 1, false); break;
    case phase::uncover: draw_cover(c, 1 - std::min(g.time / COVER_TIME, 1.0f), true); break;
    case phase::off:
    case phase::letting_go: break;
    }
}

uint32_t g_original_picture = 0x00781EA0;

// Called between BeginScene and EndScene, the picture is complete
void __cdecl finish_picture()
{
    ccall<void>(g_original_picture);

    auto *dev = ui::device();
    if (g.now == phase::off || g.now == phase::letting_go || dev == nullptr || !ui::ready(dev) || hero() == 0) {
        return;
    }
    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }

    static ui::canvas canvas;
    canvas.begin();
    draw_overlay(canvas, world_map::update(dev));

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
    if (old_target != nullptr) {
        IDirect3DSurface9_Release(old_target);
    }
    if (old_depth != nullptr) {
        IDirect3DSurface9_Release(old_depth);
    }
    IDirect3DSurface9_Release(back);
}

bool g_installed = false;

// Target of the call instruction at the address
uint32_t call_target(uint32_t address)
{
    int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void *>(address + 1), 4);
    return address + 5 + static_cast<uint32_t>(rel);
}

}  // namespace

// ---------------------------------------------------------------------------------------------

bool travel_waypoint(float &x, float &z)
{
    x = g.waypoint_at.x;
    z = g.waypoint_at.z;
    return g.waypoint;
}

bool travel_available()
{
    // The page of the pause menu is only drawn in the city or in a mission, both have this script lock
    const auto front = g_installed && g_cfg.pause ? var<uint32_t>(0x00937B18) : 0;
    const auto map = front != 0 ? mem<uint32_t>(front + 0x44) : 0;
    return map != 0 && !mem<bool>(map + 0x5C6) && hero() != 0 && terrain() != 0 && mem<uint32_t>(hero() + 0x14) != 0 &&
           !is_interior(tcall<uint32_t>(0x00523EC0, terrain(), matrix_of(hero()) + 0x30));
}

bool travel_covered()
{
    return g.now == phase::load || g.now == phase::settle;
}

std::wstring travel_hint_key(pad_style style)
{
    std::string name;
    if (style != pad_style::keyboard) {
        const char *button = gamepad_binding("BackButton");
        name = button == nullptr ? "" : pad_button_name(button, style);
    } else if (g_cfg.key >= VK_F1 && g_cfg.key <= VK_F24) {
        name = "F" + std::to_string(g_cfg.key - VK_F1 + 1);
    } else {
        name = std::string(1, static_cast<char>(g_cfg.key));
    }
    std::wstring result;
    for (const char c : name) {
        result += static_cast<wchar_t>(std::toupper(static_cast<unsigned char>(c)));
    }
    return result;
}

const char *travel_area_near(float x, float z)
{
    const auto *nearest = &PLACES[0];
    for (const auto &p : PLACES) {
        if (std::hypot(p.at.x - x, p.at.z - z) < std::hypot(nearest->at.x - x, nearest->at.z - z)) {
            nearest = &p;
        }
    }
    return nearest->name.in_english();
}

void travel_patch()
{
    if (modern_ini::get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }
    read_config();

    // Around the calls: mov ecx, [edi + 0x30]; add esp, 8; push esi  /  mov eax, [0x971F94]  /  mov [esi + 0x5BC], 1.
    // Other modules may have redirected the first two calls already, they stay in the chain.
    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    constexpr uint8_t PICTURE[] = {0xA1, 0x94, 0x1F, 0x97, 0x00};
    constexpr uint8_t OPEN[] = {0xC6, 0x86, 0xBC, 0x05, 0x00, 0x00, 0x01, 0xE8};
    constexpr uint8_t TELEPORT[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF};
    using modern_ini::bytes_match;
    if (!bytes_match(0x005D70B1, STEP, sizeof(STEP)) || mem<uint8_t>(0x0076E999) != 0xE8 ||
        !bytes_match(0x0076E99E, PICTURE, sizeof(PICTURE)) || !bytes_match(0x0063870D, OPEN, sizeof(OPEN)) ||
        call_target(0x00638714) != 0x00638570 || !bytes_match(0x0064D280, TELEPORT, sizeof(TELEPORT))) {
        log_line("unexpected code, map and fast travel are off");
        return;
    }

    g_original_step = call_target(0x005D70B8);
    g_original_picture = call_target(0x0076E999);
    ui::prepare();
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);
    REDIRECT(0x00638714, open_original_map);
    g_installed = true;
}

void reload::travel()
{
    read_config();
}
