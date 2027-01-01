#include "crimes.h"

#if __has_include("arena.h")
#include "arena.h"
#define CRIMES_ARENA_AVAILABLE
#endif

#include "controller_ini.h"
#include "hud.h"
#include "rewards.h"
#include "stats.h"
#include "string_hash.h"
#include "suits.h"
#include "language.h"
#include "ui_canvas.h"
#include "utility.h"
#include "variable.h"
#include "settings_reload.h"
#include "../modapi/mod_events.h"
#include "../modapi/playthrough_records.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <string>
#include <utility>

namespace {

// ---------------------------------------------------------------------------------------------
// Script variables: offsets of the original scripts, all numbers are floats

namespace shared {  // not saved
constexpr int MISSION_STATUS = 0x84;  // 0 none, 1 running, 2 won, 3 lost
constexpr int HOOD_GANG = 0x1B0;      // 0 to 3, set by the script at its start
constexpr int MISSION_TYPE = 0x1B4;   // 1 = city event
constexpr int ENABLE_EVENTS = 0x1FC;  // g_enable_sh, 0 in missions, races, tours
constexpr int ENABLE_GETAWAYS = 0x210;
constexpr int NEXT_EVENT_TIME = 0x2E4;
constexpr int ENTITY_LIST = 0x194;       // object with all persons and cars of the event
constexpr int HERO_NOT_ACTIVE = 0x198;   // 0 = the event does not end because nobody came within 30 or 45 seconds
constexpr int ALL_ABOARD = 0x1B8;        // the car drives off as soon as this is 1
constexpr int SUPER_VILLAIN = 0x2F0;     // Shocker or Boomerang has joined
constexpr int TRACK_DISTANCE = 0x2F8;    // 1 = lost beyond 200 m
constexpr int ACTUAL_SCORE = 0x628;
constexpr int TRACK_SCORE = 0x62C;
constexpr int TOTAL_SCORE = 0x624;
constexpr int TRICK_RACE_RUNNING = 0x378;
constexpr int TOUR_ACTIVE = 0x630;
}  // namespace shared

namespace saved {  // only read
constexpr int CLOCK = 0x4;
constexpr int STORY_FINISHED = 0x3C;
}  // namespace saved

enum kind_t { FIGHT, ROBBERY, CAR, FOOT, RESCUE };

struct crime_t {
    const char *script;
    int force;           // offset of its g_force_ variable
    kind_t kind;
    language::phrase title;
    language::phrase task;
    int points;
    int seconds;         // for the bonus, 0 = no time bonus
    bool unhurt;         // bonus for no lost health
    bool guest;          // may be done by the gang of another quarter
    int weight;
    int weight_night;
};

constexpr crime_t CRIMES[] = {
    {"sh01_gang_war", 0x274, FIGHT,
     words<"GANG WAR", "GUERRE DES GANGS", "BANDENKRIEG", "GUERRA DE BANDAS", "GUERRA TRA BANDE">,
     words<"Two gangs are fighting. Break it up", "Deux gangs s'affrontent. Sépare-les", "Zwei Banden kämpfen. Geh dazwischen", "Dos bandas se pelean. Sepáralas", "Due bande si scontrano. Dividile">,
     200, 75, true, false, 12, 12},
    {"sh01_gang_war_rooftop", 0x25C, FIGHT,
     words<"ROOFTOP GANG WAR", "GUERRE SUR LES TOITS", "BANDENKRIEG AUF DEM DACH", "GUERRA EN LA AZOTEA", "GUERRA SUI TETTI">,
     words<"Clear the rooftop", "Nettoie le toit", "Räum auf dem Dach auf", "Despeja la azotea", "Ripulisci il tetto">,
     220, 75, true, false, 10, 10},
    {"pn04_beat_down", 0x228, FIGHT,
     words<"ASSAULT", "AGRESSION", "ÜBERFALL", "AGRESIÓN", "AGGRESSIONE">,
     words<"Protect the victim", "Protège la victime", "Beschütze das Opfer", "Protege a la víctima", "Proteggi la vittima">,
     120, 45, true, true, 10, 12},
    {"pn04_beat_down_rooftop", 0x258, FIGHT,
     words<"ROOFTOP ASSAULT", "AGRESSION SUR LE TOIT", "ÜBERFALL AUF DEM DACH", "AGRESIÓN EN LA AZOTEA", "AGGRESSIONE SUL TETTO">,
     words<"Protect the victim on the rooftop", "Protège la victime sur le toit", "Beschütze das Opfer auf dem Dach", "Protege a la víctima en la azotea", "Proteggi la vittima sul tetto">,
     140, 45, true, true, 8, 8},
    {"pn07_cop_shootout", 0x22C, FIGHT,
     words<"SHOOTOUT", "FUSILLADE", "SCHIESSEREI", "TIROTEO", "SPARATORIA">,
     words<"Help the police", "Aide la police", "Hilf der Polizei", "Ayuda a la policía", "Aiuta la polizia">,
     220, 75, true, false, 9, 9},
    {"pn07_nc_cop_shootout_roof", 0x260, FIGHT,
     words<"ROOFTOP SHOOTOUT", "FUSILLADE SUR LE TOIT", "SCHIESSEREI AUF DEM DACH", "TIROTEO EN LA AZOTEA", "SPARATORIA SUL TETTO">,
     words<"Help the police on the rooftop", "Aide la police sur le toit", "Hilf der Polizei auf dem Dach", "Ayuda a la policía en la azotea", "Aiuta la polizia sul tetto">,
     220, 75, true, false, 8, 8},
    {"pn07_nocar_cop_shootout", 0x230, FIGHT,
     words<"SHOOTOUT", "FUSILLADE", "SCHIESSEREI", "TIROTEO", "SPARATORIA">,
     words<"Help the police", "Aide la police", "Hilf der Polizei", "Ayuda a la policía", "Aiuta la polizia">,
     200, 75, true, false, 4, 4},
    {"pn17_robbery_sf", 0x248, ROBBERY,
     words<"STORE ROBBERY", "BRAQUAGE DE MAGASIN", "LADENÜBERFALL", "ATRACO A UNA TIENDA", "RAPINA AL NEGOZIO">,
     words<"Stop the robbers", "Arrête les braqueurs", "Halte die Räuber auf", "Detén a los atracadores", "Ferma i rapinatori">,
     200, 75, true, false, 9, 15},
    {"pn05_robbery_av", 0x244, ROBBERY,
     words<"ARMORED CAR HEIST", "ATTAQUE DE FOURGON BLINDÉ", "ÜBERFALL AUF GELDTRANSPORTER", "ASALTO AL FURGÓN BLINDADO", "ASSALTO AL PORTAVALORI">,
     words<"Stop the robbers", "Arrête les braqueurs", "Halte die Räuber auf", "Detén a los atracadores", "Ferma i rapinatori">,
     240, 90, true, false, 10, 12},
    {"sh02_breakin", 0x280, ROBBERY,
     words<"BREAK-IN", "CAMBRIOLAGE", "EINBRUCH", "ROBO", "FURTO CON SCASSO">,
     words<"Catch the burglars", "Attrape les cambrioleurs", "Schnapp dir die Einbrecher", "Atrapa a los ladrones", "Prendi i ladri">,
     140, 60, true, false, 7, 14},
    {"sh02_breakin_thugs", 0x284, ROBBERY,
     words<"ROOFTOP BREAK-IN", "CAMBRIOLAGE PAR LE TOIT", "EINBRUCH AUF DEM DACH", "ROBO EN LA AZOTEA", "FURTO SUL TETTO">,
     words<"Catch the burglars", "Attrape les cambrioleurs", "Schnapp dir die Einbrecher", "Atrapa a los ladrones", "Prendi i ladri">,
     160, 60, true, false, 7, 12},
    {"pn11_car_chase", 0x24C, CAR,
     words<"GETAWAY CAR", "VOITURE EN FUITE", "FLUCHTWAGEN", "COCHE A LA FUGA", "AUTO IN FUGA">,
     words<"Stop the car", "Arrête la voiture", "Halte das Auto an", "Detén el coche", "Ferma l'auto">,
     260, 90, false, false, 13, 13},
    {"pn06_cop_chase", 0x250, CAR,
     words<"POLICE CHASE", "COURSE-POURSUITE", "VERFOLGUNGSJAGD", "PERSECUCIÓN POLICIAL", "INSEGUIMENTO">,
     words<"Stop the car for the police", "Arrête la voiture pour la police", "Halte das Auto für die Polizei an", "Detén el coche para la policía", "Ferma l'auto per la polizia">,
     280, 90, false, false, 13, 13},
    {"sh07_road_rage", 0x28C, CAR,
     words<"RECKLESS DRIVER", "CHAUFFARD", "RASER", "CONDUCTOR TEMERARIO", "PIRATA DELLA STRADA">,
     words<"Stop the car", "Arrête la voiture", "Halte das Auto an", "Detén el coche", "Ferma l'auto">,
     200, 75, false, false, 9, 7},
    {"sh09_foot_chase", 0x290, FOOT,
     words<"CHASE ON FOOT", "POURSUITE À PIED", "VERFOLGUNG ZU FUSS", "PERSECUCIÓN A PIE", "INSEGUIMENTO A PIEDI">,
     words<"Catch the runner", "Attrape le fuyard", "Schnapp dir den Flüchtigen", "Atrapa al fugitivo", "Prendi il fuggitivo">,
     140, 45, false, true, 11, 10},
    {"sh03_purse_snatch", 0x278, FOOT,
     words<"PURSE SNATCHER", "VOL À L'ARRACHÉ", "HANDTASCHENRÄUBER", "TIRÓN DE BOLSO", "SCIPPO">,
     words<"Get the purse back", "Récupère le sac à main", "Hol die Handtasche zurück", "Recupera el bolso", "Recupera la borsa">,
     120, 45, false, false, 10, 8},
    {"pn12_med_emergency", 0x234, RESCUE,
     words<"MEDICAL EMERGENCY", "URGENCE MÉDICALE", "MEDIZINISCHER NOTFALL", "EMERGENCIA MÉDICA", "EMERGENZA MEDICA">,
     words<"Bring the victim to the hospital", "Emmène la victime à l'hôpital", "Bring das Opfer ins Krankenhaus", "Lleva a la víctima al hospital", "Porta la vittima all'ospedale">,
     160, 0, false, false, 5, 3},
    {"pn12_med_thug_emergency", 0x238, RESCUE,
     words<"WOUNDED VICTIM", "VICTIME BLESSÉE", "VERLETZTES OPFER", "VÍCTIMA HERIDA", "VITTIMA FERITA">,
     words<"Beat the thugs, then go to the hospital", "Bats les voyous, puis va à l'hôpital", "Besiege die Schläger, dann ab ins Krankenhaus", "Vence a los matones y ve al hospital", "Batti i teppisti, poi va' all'ospedale">,
     200, 0, true, false, 5, 4},
    {"pn12_med_twociv_emergency", 0x23C, RESCUE,
     words<"TRAFFIC ACCIDENT", "ACCIDENT DE LA ROUTE", "VERKEHRSUNFALL", "ACCIDENTE DE TRÁFICO", "INCIDENTE STRADALE">,
     words<"Bring the victim to the hospital", "Emmène la victime à l'hôpital", "Bring das Opfer ins Krankenhaus", "Lleva a la víctima al hospital", "Porta la vittima all'ospedale">,
     180, 0, false, false, 5, 3},
    {"pn12_med_amb_emergency", 0x240, RESCUE,
     words<"AMBULANCE IN TROUBLE", "AMBULANCE EN DÉTRESSE", "KRANKENWAGEN IN NOT", "AMBULANCIA EN APUROS", "AMBULANZA IN DIFFICOLTÀ">,
     words<"Bring the victim to the hospital", "Emmène la victime à l'hôpital", "Bring das Opfer ins Krankenhaus", "Lleva a la víctima al hospital", "Porta la vittima all'ospedale">,
     180, 0, false, false, 5, 3},
    {"pn01_hanger", 0x220, RESCUE,
     words<"HANGING ON", "SUSPENDU DANS LE VIDE", "AM ABGRUND", "AL BORDE DEL VACÍO", "APPESO NEL VUOTO">,
     words<"Save the person before the fall", "Sauve la personne avant sa chute", "Rette die Person vor dem Absturz", "Salva a la persona antes de que caiga", "Salva la persona prima che cada">,
     160, 0, false, false, 6, 4},
};
constexpr int CRIME_COUNT = static_cast<int>(std::size(CRIMES));

constexpr language::phrase RANKS[] = {
    words<"ROOKIE", "DÉBUTANT", "NEULING", "NOVATO", "NOVELLINO">,
    words<"WALL-CRAWLER", "GRIMPEUR DE MURS", "WANDKRABBLER", "TREPAMUROS", "ARRAMPICAMURI">,
    words<"NIGHT WATCH", "GARDE DE NUIT", "NACHTWACHE", "GUARDIA NOCTURNA", "GUARDIA NOTTURNA">,
    words<"WEB-SLINGER", "TISSEUR DE TOILE", "NETZSCHWINGER", "LANZARREDES", "TESSIRAGNATELE">,
    words<"STREET GUARDIAN", "GARDIEN DES RUES", "WÄCHTER DER STRASSE", "GUARDIÁN DE LAS CALLES", "GUARDIANO DELLE STRADE">,
    words<"GANG BREAKER", "BRISEUR DE GANGS", "BANDENSCHRECK", "AZOTE DE LAS BANDAS", "TERRORE DELLE BANDE">,
    words<"CITY HERO", "HÉROS DE LA VILLE", "HELD DER STADT", "HÉROE DE LA CIUDAD", "EROE DELLA CITTÀ">,
    words<"PROTECTOR OF NEW YORK", "PROTECTEUR DE NEW YORK", "BESCHÜTZER VON NEW YORK", "PROTECTOR DE NUEVA YORK", "PROTETTORE DI NEW YORK">,
    words<"SPECTACULAR", "SPECTACULAIRE", "SPEKTAKULÄR", "ESPECTACULAR", "SPETTACOLARE">,
    words<"ULTIMATE", "ULTIME", "ULTIMATIV", "SUPREMO", "STRAORDINARIO">};

constexpr auto GAIN = words<"+%d points  Streak x%d%s", "+%d points  Série x%d%s", "+%d Punkte  Serie x%d%s", "+%d puntos  Racha x%d%s", "+%d punti  Serie x%d%s">;

struct config_t {
    float wait_min, wait_max;
    int chases;        // 0 none, 1 when the story allows it or is finished, 2 always
    int weights[5];    // percent for each kind_t
    int follow_up;     // percent
    int spree;         // percent
    int guest_gang;    // percent
    float leave;       // metres
    float longest;     // seconds
    bool announce;
    int key;
    std::string test_type;
    bool test_near;    // the key only takes places up to 60 m away
    bool test_warp;    // puts the hero next to each crime
    float test_win;    // seconds until the crime counts as solved, 0 = off
    bool log;
};
config_t g_cfg{};

// Opening and closing a file can take half a second (seen: 469 ms between two lines of the log), so a thread of its own
// writes the log and the counters.
struct writer_t {
    SRWLOCK lock{};
    HANDLE wake = nullptr;
    bool failed = false;     // no thread: write at once
    std::string log;         // not written yet
    std::string stats;       // whole file, empty = nothing new
    std::string stats_path;
};
writer_t g_writer;

void write_waiting()
{
    AcquireSRWLockExclusive(&g_writer.lock);
    const std::string log = std::exchange(g_writer.log, {});
    const std::string stats = std::exchange(g_writer.stats, {});
    const std::string path = g_writer.stats_path;
    ReleaseSRWLockExclusive(&g_writer.lock);

    if (!log.empty()) {
        static const std::string log_path = modern_ini::exe_dir() + "usm_modern.log";
        if (FILE *file = std::fopen(log_path.c_str(), "a")) {
            std::fwrite(log.data(), 1, log.size(), file);
            std::fclose(file);
        }
    }
    if (!stats.empty()) {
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

// Only called by the game's own thread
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

void write_line(const char *format, va_list args)
{
    char line[512];
    const int start = std::snprintf(line, sizeof(line), "%10lu [Crimes] ", GetTickCount());
    std::vsnprintf(line + start, sizeof(line) - static_cast<size_t>(start), format, args);

    AcquireSRWLockExclusive(&g_writer.lock);
    g_writer.log.append(line).append("\n");
    ReleaseSRWLockExclusive(&g_writer.lock);
    wake_writer();
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (g_cfg.log) {
        va_list args;
        va_start(args, format);
        write_line(format, args);
        va_end(args);
    }
}

// Also without Log=1: rare things that nobody has explained yet
[[gnu::format(printf, 1, 2)]] void log_always(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    write_line(format, args);
    va_end(args);
}

// Time of the parts of a picture, with Log=1. The rest of the picture is the game itself, traffic and drawing.
enum part_t { OWN, STOP, UNLOAD, SEARCH, PART_COUNT };
constexpr float SLOW_PICTURE = 40;  // ms

struct times_t {
    int64_t last = 0;             // start of the picture
    float parts[PART_COUNT]{};    // ms in this picture
    float watch = 0;              // seconds left after the end of a crime
    float longest = 0;            // ms, whole picture
    float longest_parts[PART_COUNT]{};
    int pictures = 0;
};
times_t g_times{};

int64_t ticks()
{
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

float ms_since(int64_t start)
{
    static const float per_ms = [] {
        LARGE_INTEGER frequency{};
        QueryPerformanceFrequency(&frequency);
        return static_cast<float>(frequency.QuadPart) / 1000;
    }();
    return static_cast<float>(ticks() - start) / per_ms;
}

struct part_timer {
    part_t part;
    int64_t start = ticks();

    explicit part_timer(part_t p) : part(p) {}
    ~part_timer() { g_times.parts[part] += ms_since(start); }
    part_timer(const part_timer &) = delete;
    part_timer &operator=(const part_timer &) = delete;
};

template <typename T>
T &field(void *object, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

// The block with the variables behind the pointer the game itself uses (0x0058F460, 0x0058F470); null while the
// scripts are not loaded.
float *variable(uint32_t pointer, int offset)
{
    auto *owner = var<uint8_t *>(pointer);
    auto *block = owner == nullptr ? nullptr : field<uint8_t *>(owner, 4);
    return block == nullptr ? nullptr : reinterpret_cast<float *>(block + offset);
}

bool variables_ready()
{
    return variable(0x00965EEC, 0) != nullptr && variable(0x00965EF0, 0) != nullptr;
}

float &sv(int offset)
{
    return *variable(0x00965EF0, offset);
}

float gv(int offset)
{
    return *variable(0x00965EEC, offset);
}

// Switches of the scripts, whole numbers
int flag(int offset)
{
    return static_cast<int>(sv(offset));
}

// Fights of the main menu run in the same city, no crimes and no counting there
bool in_arena()
{
#ifdef CRIMES_ARENA_AVAILABLE
    return arena::is_session();
#else
    return false;
#endif
}

int dice(int sides)
{
    return std::rand() % std::max(sides, 1);
}

// ---------------------------------------------------------------------------------------------
// Places

struct place_t {
    float x, y, z;
};

float *matrix_of(uint8_t *entity)
{
    if ((field<uint32_t>(entity, 0x8) & 0x10000000) != 0) {
        using update_t = void(__fastcall *)(void *, void *, int);
        reinterpret_cast<update_t>(0x004DB590)(entity, nullptr, 1);
    }
    return field<float *>(entity, 0x14);
}

float *matrix_of_hero()
{
    auto *world = var<uint8_t *>(0x0095C770);
    if (world == nullptr || field<int>(world, 0x238) <= 0) {
        return nullptr;
    }
    auto *hero = field<uint8_t *>(world, 0x230);
    if (hero == nullptr) {
        return nullptr;
    }
    return matrix_of(hero);
}

using find_entity_t = uint8_t *(__fastcall *)(const void *, void *);  // handle -> entity or null

// Distance to the nearest person or car of the running event, below 0 = none. Only while its script runs.
float distance_to_event(const float *hero)
{
    uint8_t *list = nullptr;
    std::memcpy(&list, &sv(shared::ENTITY_LIST), sizeof(list));
    if (list == nullptr) {
        return -1;
    }
    const auto *handle = field<const uint32_t *>(list, 4);
    const auto *end = field<const uint32_t *>(list, 8);
    if (handle == nullptr || end < handle || end - handle > 64) {
        return -1;
    }

    float nearest = -1;
    for (; handle != end; ++handle) {
        auto *entity = reinterpret_cast<find_entity_t>(0x00601660)(handle, nullptr);
        const auto *matrix = entity == nullptr ? nullptr : matrix_of(entity);
        if (matrix != nullptr) {
            const float d = std::hypot(hero[12] - matrix[12], hero[13] - matrix[13], hero[14] - matrix[14]);
            nearest = (nearest < 0 ? d : std::min(nearest, d));
        }
    }
    return nearest;
}

bool place_of_script(void *script, place_t &place)
{
    const auto *matrix = field<float *>(script, 0x94);  // mission_manager_script_data::field_94, see 0x005BB0D0
    if (matrix == nullptr) {
        return false;
    }
    place = {matrix[12], matrix[13], matrix[14]};
    return true;
}

const char *name_of(void *script)
{
    const auto *name = script == nullptr ? nullptr : field<const char *>(script, 0x8);
    return name == nullptr ? "" : name;
}

int crime_of(const char *script)
{
    for (int i = 0; i < CRIME_COUNT; ++i) {
        if (_stricmp(CRIMES[i].script, script) == 0) {
            return i;
        }
    }
    return -1;
}

// ---------------------------------------------------------------------------------------------
// Results, in an own file next to USM.exe

struct stats_t {
    uint32_t playthrough = 0;  // see playthrough_records.h
    int points = 0;
    int streak = 0;
    int best_streak = 0;
    int bonus = 0;
    int lost = 0;
    int stopped[CRIME_COUNT]{};
};
constexpr int UNSAVED = -1;
stats_t g_stats{};                   // of the running game
std::map<int, stats_t> g_records;    // savegame slot -> numbers
stats_t g_old_total{};               // from before there was one record per savegame
bool g_has_old_total = false;
int g_slot = UNSAVED;                // new game: nothing is written before it is saved

std::string stats_path()
{
    return modern_ini::exe_dir() + "usm_crimes.ini";
}

stats_t read_stats(const std::string &total, const std::string &stopped)
{
    const auto path = stats_path();
    const auto get = [&](const std::string &section, const char *key) {
        return std::max(static_cast<int>(GetPrivateProfileIntA(section.c_str(), key, 0, path.c_str())), 0);
    };
    stats_t s;
    s.points = get(total, "Points");
    s.streak = get(total, "Streak");
    s.best_streak = get(total, "BestStreak");
    s.bonus = get(total, "BonusGoals");
    s.lost = get(total, "Lost");
    for (int i = 0; i < CRIME_COUNT; ++i) {
        s.stopped[i] = get(stopped, CRIMES[i].script);
    }
    return s;
}

void load_stats()
{
    const auto path = stats_path();
    std::string names(16 * 1024, '\0');
    names.resize(GetPrivateProfileSectionNamesA(names.data(), static_cast<DWORD>(names.size()), path.c_str()));
    for (size_t at = 0; at < names.size();) {
        const std::string name = names.c_str() + at;
        at += name.size() + 1;
        int slot = 0;
        if (name == "Total") {
            g_old_total = read_stats("Total", "Stopped");
            g_has_old_total = true;
        } else if (std::sscanf(name.c_str(), "Slot%d", &slot) == 1 && playthrough_records::is_key(slot)) {
            g_records[slot] = read_stats(name, name);
            g_records[slot].playthrough = GetPrivateProfileIntA(name.c_str(), "Playthrough", 0, path.c_str());
        }
    }
}

std::string text_of(const stats_t &s, const std::string &total, const std::string &stopped)
{
    std::string text = "[" + total + "]\n";
    if (s.playthrough != 0) {
        text += "Playthrough=" + std::to_string(s.playthrough) + "\n";
    }
    char line[160];
    std::snprintf(line, sizeof(line), "Points=%d\nStreak=%d\nBestStreak=%d\nBonusGoals=%d\nLost=%d\n", s.points, s.streak, s.best_streak, s.bonus, s.lost);
    text += line;
    text += stopped != total ? "[" + stopped + "]\n" : "";
    for (int i = 0; i < CRIME_COUNT; ++i) {
        text += std::string{CRIMES[i].script} + "=" + std::to_string(s.stopped[i]) + "\n";
    }
    return text;
}

void write_stats()
{
    std::string text = "; Stopped crimes (usm_modern.ini, [Crimes]) of each savegame slot. Deleting this file only resets these counters.\n";
    if (g_has_old_total) {
        text += text_of(g_old_total, "Total", "Stopped");
    }
    for (const auto &[slot, s] : g_records) {
        const auto name = "Slot" + std::to_string(slot);
        text += text_of(s, name, name);
    }
    AcquireSRWLockExclusive(&g_writer.lock);
    g_writer.stats = std::move(text);
    g_writer.stats_path = stats_path();
    ReleaseSRWLockExclusive(&g_writer.lock);
    wake_writer();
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

// Rank n needs 600 + 900 + 1200 ... points
int rank_of(int points)
{
    int rank = 0;
    for (int needed = 600; rank + 1 < static_cast<int>(std::size(RANKS)) && points >= needed; needed += 300) {
        points -= needed;
        ++rank;
    }
    return rank;
}

// ---------------------------------------------------------------------------------------------
// Notice in the HUD

struct notice_t {
    char tag[32] = "";
    char title[64] = "";
    char text[128] = "";
    uint32_t color = ui::RED;
    float left = 0;  // seconds
    float age = 0;
};
notice_t g_notice{};

[[gnu::format(printf, 5, 6)]] void show(uint32_t color, float seconds, const char *tag, const char *title,
                                         const char *format, ...)
{
    g_notice = {};
    std::snprintf(g_notice.tag, sizeof(g_notice.tag), "%s", tag);
    std::snprintf(g_notice.title, sizeof(g_notice.title), "%s", title);
    va_list args;
    va_start(args, format);
    std::vsnprintf(g_notice.text, sizeof(g_notice.text), format, args);
    va_end(args);
    g_notice.color = color;
    g_notice.left = seconds;
}

// ---------------------------------------------------------------------------------------------
// The running crime

// Bonus goals, two of them for each crime
enum goal_t { FAST, UNHURT, RESPONSE, TOGETHER, HEALTHY, GOAL_COUNT };

struct running_t {
    int type = -1;            // of CRIMES, -1 = none
    void *script = nullptr;
    int status = 0;           // last g_mission_status
    bool begun = false;       // status 1 was seen
    bool close = false;       // the player was there
    bool backup = false;      // part of a chain, see chain_t
    bool rivals = false;      // the gang of another quarter
    bool villain = false;     // Shocker or Boomerang is part of it
    bool stopping = false;    // we ended it
    const char *stop_reason = nullptr;  // end it as soon as possible
    bool place_known = false;
    bool waits = false;       // the car is held back until the player is there
    bool aboard = false;      // everybody is in the car
    bool warped = false;
    bool forced = false;      // TestWin
    float wet = 0;            // seconds left in which an end comes from a fall into the water
    place_t place{};
    float distance = 0;
    float seconds = 0;        // since it began
    float fighting = 0;       // since the player is there
    float away = 0;
    float ended = 0;          // since it was won or lost
    float health = -1;
    float lowest = 1000;      // height of the player
    const char *unloader = nullptr;  // the script or function of the game that asked for the end
    float response = 0;       // seconds to get there
    bool goals[GOAL_COUNT]{};
    bool missed[GOAL_COUNT]{};
};
running_t g_run{};

// Crimes that follow each other: more enemies after a fight, the getaway car after a robbery, a spree of three
enum class chain_t { none, backup, getaway, spree };
constexpr int SPREE_LENGTH = 3;
chain_t g_chain = chain_t::none;  // the next one belongs to it
int g_spree = 0;                  // solved ones of the running spree

float g_wait = 20;            // seconds until the next one
bool g_hold = false;          // crimes_set_hold()
bool g_fresh = true;          // game started or loaded: full waiting time first
float g_busy = 0;             // seconds since the open city is not free
int g_last_type = -1;
int g_before_last = -1;
unsigned g_broken = 0;        // bit for each type that could not be loaded

// Direction and speed of the player, to find places ahead
place_t g_hero{};
bool g_hero_known = false;
float g_speed_x = 0;
float g_speed_z = 0;

// The search: each frame the best place that was not tried yet is offered to the game
constexpr int MAX_TRIED = 96;
struct search_t {
    bool active = false;
    bool test = false;
    int type = -1;
    int pass = 0;             // see offer()
    unsigned tried = 0;       // types
    int tried_count = 0;
    const void *tried_places[MAX_TRIED]{};
    float nearest = -1;       // place of a wanted type, for the log
    int found = -1;           // chosen by the game, script not loaded yet
    int found_frames = 0;
};
search_t g_search{};

bool chases_allowed()
{
    return g_cfg.chases >= 2 ||
           (g_cfg.chases == 1 && (flag(shared::ENABLE_GETAWAYS) == 1 || gv(saved::STORY_FINISHED) > 0));
}

bool is_free_roam(void *missions)
{
    return flag(shared::MISSION_STATUS) == 0 && flag(shared::ENABLE_EVENTS) == 1 && flag(shared::TOUR_ACTIVE) == 0 &&
           flag(shared::TRICK_RACE_RUNNING) == 0 && field<uint8_t>(missions, 0x80) == 0 &&
           field<int>(missions, 0xF0) == -1 && matrix_of_hero() != nullptr;
}

int weight_of(int type)
{
    const auto &c = CRIMES[type];
    if (((g_broken | g_search.tried) & (1u << type)) != 0 || (c.kind == CAR && !g_search.test && !chases_allowed())) {
        return 0;
    }
    if (g_search.test && !g_cfg.test_type.empty()) {
        return _stricmp(c.script, g_cfg.test_type.c_str()) == 0 ? 1 : 0;
    }
    if (g_chain != chain_t::none && !g_search.test && c.kind != (g_chain == chain_t::getaway ? CAR : FIGHT)) {
        return 0;
    }

    const bool night = var<int>(0x0091E000) == 1;  // 0 day, 1 night, 2 rain, 3 evening
    int weight = (night ? c.weight_night : c.weight) * std::clamp(g_cfg.weights[c.kind], 0, 1000);
    if (type == g_last_type) {
        weight /= 50;  // only if nothing else is possible here
    } else if (type == g_before_last) {
        weight /= 4;
    }
    return weight;
}

int choose_type()
{
    int sum = 0;
    for (int i = 0; i < CRIME_COUNT; ++i) {
        sum += weight_of(i);
    }
    if (sum <= 0) {
        return -1;
    }

    // rand() alone ends at 32767
    int hit = (dice(32768) * 32768 + dice(32768)) % sum;
    for (int i = 0; i < CRIME_COUNT; ++i) {
        hit -= weight_of(i);
        if (hit < 0) {
            return i;
        }
    }
    return -1;
}

float next_wait()
{
    const float part = static_cast<float>(dice(1001)) * 0.001f;
    return g_cfg.wait_min + (g_cfg.wait_max - g_cfg.wait_min) * part;
}

void start_search(bool test)
{
    g_search = {};
    g_search.active = true;
    g_search.test = test;
    constexpr const char *CHAINS[] = {"", " (backup)", " (getaway)", " (spree)"};
    log_line("search%s%s, time of day %d", test ? " (key)" : "", test ? "" : CHAINS[static_cast<int>(g_chain)],
             var<int>(0x0091E000));
}

// The mission table of a district (mission_table_container) as far as it is needed here
struct offer_t {
    int table = -1;                  // number of the district
    uint8_t *condition = nullptr;    // mission_condition: 0 and 4 distance from and to, 0x28 flags
    const void *instance = nullptr;
    float distance = 0;
};

constexpr uint32_t FLAG_VIEW = 0x100;  // the place has to be outside of the picture
constexpr uint32_t FLAG_SIGHT = 0x40;  // and there must be something between it and the player

// Nearest and farthest place for a type. Cars are held back until the player is there, but not for long.
void range_of(const crime_t &c, const uint8_t *condition, float &from, float &to)
{
    from = *reinterpret_cast<const float *>(condition);
    to = *reinterpret_cast<const float *>(condition + 4);
    if (c.kind == CAR) {
        from = 35;
        to = 130;
    } else if (c.kind == FOOT) {
        to = std::min(to, 120.0f);
    }
    if (g_search.test && g_cfg.test_near) {
        from = 5;
        to = 60;
    }
}

// The best place that was not tried yet: ahead of the player, not too near and not too far
offer_t best_place(uint8_t *missions, const crime_t &c)
{
    offer_t best;
    float best_value = -1000;
    const int tables = std::clamp(field<int>(missions, 0x38), 0, 64);
    const float speed = std::hypot(g_speed_x, g_speed_z);
    for (int i = 0; i < tables; ++i) {
        auto *table = field<uint8_t *>(missions, 0x18 + static_cast<size_t>(i) * 4);
        auto *conditions = table == nullptr ? nullptr : field<uint8_t *>(table, 0x38);
        const int count = conditions == nullptr ? 0 : field<uint16_t>(table, 0x3C);
        for (int k = 0; k < count; ++k) {
            auto *condition = conditions + k * 0x34;
            const auto *name = field<const char *>(condition, 0x18);
            if (name == nullptr || _stricmp(name, c.script) != 0) {
                continue;
            }

            float from = 0;
            float to = 0;
            range_of(c, condition, from, to);
            auto *instances = field<uint8_t *>(condition, 0x8);
            const int places = instances == nullptr ? 0 : field<uint16_t>(condition, 0xC);
            for (int n = 0; n < places; ++n) {
                auto *instance = instances + n * 0x68;
                const auto *matrix = field<const float *>(instance, 0x4);
                if ((field<uint32_t>(instance, 0x54) & 1) == 0 || matrix == nullptr ||
                    std::find(g_search.tried_places, g_search.tried_places + g_search.tried_count, instance) !=
                        g_search.tried_places + g_search.tried_count) {
                    continue;
                }

                // The game measures without the height as well.
                const float x = matrix[12] - g_hero.x;
                const float z = matrix[14] - g_hero.z;
                const float d = std::hypot(x, z);
                if (g_search.nearest < 0 || d < g_search.nearest) {
                    g_search.nearest = d;
                }
                if (d < from || d > to) {
                    continue;
                }

                const float ahead = (speed > 3 && d > 1 ? (x * g_speed_x + z * g_speed_z) / (d * speed) : 0);
                const float wanted = (c.kind == CAR ? 75.0f : 90.0f);
                const float value = ahead * 1.2f - std::abs(d - wanted) / 60 + static_cast<float>(dice(100)) * 0.008f;
                if (value > best_value) {
                    best_value = value;
                    best = {i, condition, instance, d};
                }
            }
        }
    }
    return best;
}

using get_script_t = bool(__fastcall *)(void *, void *, void *);

// Lets the game check exactly one place. All changes last only for this call.
bool offer(void *missions, void *result, const crime_t &c, const offer_t &place)
{
    auto &time = sv(shared::NEXT_EVENT_TIME);
    auto &force = sv(c.force);
    auto &getaways = sv(shared::ENABLE_GETAWAYS);
    const float old_time = time;
    const float old_getaways = getaways;
    auto &from = field<float>(place.condition, 0);
    auto &to = field<float>(place.condition, 4);
    auto &flags = field<uint32_t>(place.condition, 0x28);
    const float old_from = from;
    const float old_to = to;
    const uint32_t old_flags = flags;

    time = 0;
    force = 1;
    if (c.kind == CAR) {
        getaways = 1;
    }
    from = std::max(place.distance - 1, 0.0f);
    to = place.distance + 1;
    // Around the next corner is allowed, in the original only what is behind the player. The key takes everything
    // in the end.
    if (g_search.pass == 0) {
        flags &= ~FLAG_VIEW;
    } else {
        flags &= ~(FLAG_VIEW | FLAG_SIGHT);
    }
    var<int>(0x0096A550) = place.table;  // the district that is looked at in this frame

    const bool found = reinterpret_cast<get_script_t>(0x005E13D0)(missions, nullptr, result);
    flags = old_flags;
    from = old_from;
    to = old_to;
    getaways = old_getaways;
    force = 0;
    time = old_time;
    return found;
}

// mission_manager::get_script, called while no script runs or loads: true = `result` is started
bool __fastcall get_script(void *missions, void *, void *result)
{
    const part_timer timer(SEARCH);
    const auto original = reinterpret_cast<get_script_t>(0x005E13D0);
    if (!variables_ready() || in_arena()) {
        return original(missions, nullptr, result);
    }

    // The game would start any of them on its own as soon as this time has come.
    sv(shared::NEXT_EVENT_TIME) = gv(saved::CLOCK) + 100000.0f;
    if (!g_search.active || g_search.found >= 0 || !g_hero_known || !is_free_roam(missions)) {
        return original(missions, nullptr, result);
    }

    offer_t place;
    while (place.table < 0) {
        if (g_search.type < 0) {
            g_search.type = choose_type();
            g_search.pass = 0;
            g_search.tried_count = 0;
            if (g_search.type < 0) {
                log_line("no place around here, nearest %.0f m", static_cast<double>(g_search.nearest));
                g_wait = (g_search.test || g_chain != chain_t::none ? next_wait() : 6.0f);
                g_chain = chain_t::none;
                g_spree = 0;
                g_search = {};
                return original(missions, nullptr, result);
            }
        }

        place = best_place(static_cast<uint8_t *>(missions), CRIMES[g_search.type]);
        if (place.table < 0 || g_search.tried_count >= MAX_TRIED) {
            place = {};
            if (g_search.test && g_search.pass == 0 && g_search.tried_count > 0) {
                g_search.pass = 1;
                g_search.tried_count = 0;
            } else {
                g_search.tried |= 1u << g_search.type;
                g_search.type = -1;
            }
        }
    }

    g_search.tried_places[g_search.tried_count++] = place.instance;
    const bool found = offer(missions, result, CRIMES[g_search.type], place);
    if (found) {
        // A mission of the story may have been faster
        g_search.found = crime_of(name_of(result));
        log_line("found: %s, %.0f m", name_of(result), static_cast<double>(place.distance));
        if (g_search.found >= 0) {
            sv(shared::MISSION_TYPE) = 1;
        } else {
            g_search = {};
        }
    }
    return found;
}

// ---------------------------------------------------------------------------------------------
// Course of a crime

void begin(void *script, int type)
{
    const bool ours = g_search.found >= 0;
    g_run = {};
    g_run.type = type;
    g_run.script = script;
    g_run.backup = ours && g_chain != chain_t::none;
    g_run.place_known = place_of_script(script, g_run.place);
    if (!ours) {
        g_chain = chain_t::none;
        g_spree = 0;
    }
    g_search = {};
    log_line("script runs: %s at %.0f %.0f %.0f%s", CRIMES[type].script, static_cast<double>(g_run.place.x),
             static_cast<double>(g_run.place.y), static_cast<double>(g_run.place.z), ours ? "" : ", started by the game");
}

constexpr float TOGETHER_DISTANCE[] = {35, 35, 70, 45, 0};  // metres for each kind_t

void choose_goals(const crime_t &c)
{
    const bool possible[GOAL_COUNT] = {c.seconds > 0, c.unhurt, g_run.distance > 40, c.kind != RESCUE, c.unhurt || c.kind == RESCUE};
    int list[GOAL_COUNT]{};
    int count = 0;
    for (int i = 0; i < GOAL_COUNT; ++i) {
        if (possible[i]) {
            list[count++] = i;
        }
    }
    for (int n = 0; n < 2 && count > 0; ++n) {
        const int place = dice(count);
        const int goal = list[place];
        list[place] = list[--count];
        g_run.goals[goal] = true;
        // No damage includes the other one
        if (goal == UNHURT || goal == HEALTHY) {
            for (int k = 0; k < count; ++k) {
                if (list[k] == UNHURT || list[k] == HEALTHY) {
                    list[k] = list[--count];
                }
            }
        }
    }
    g_run.response = 8 + g_run.distance / 8;
}

void announce()
{
    const auto &c = CRIMES[g_run.type];

    // The script has set the gang of this quarter and creates the enemies after its next wait_frame().
    auto &gang = sv(shared::HOOD_GANG);
    if (c.guest && gang >= 0 && gang <= 3 && dice(100) < g_cfg.guest_gang) {
        const int old = static_cast<int>(gang);
        gang = static_cast<float>((old + 1 + dice(3)) % 4);
        g_run.rivals = true;
        log_line("gang %d instead of %d", static_cast<int>(gang), old);
    }

    if (c.kind == CAR) {
        g_run.waits = true;
    }
    choose_goals(c);

    if (g_cfg.announce) {
        static constexpr auto CHASE = words<"CHASE", "POURSUITE", "VERFOLGUNG", "PERSECUCIÓN", "INSEGUIMENTO">;
        static constexpr language::phrase TAGS[] = {words<"CRIME", "CRIME", "VERBRECHEN", "CRIMEN", "CRIMINE">,
                                                    words<"ROBBERY", "BRAQUAGE", "RAUB", "ROBO", "RAPINA">, CHASE, CHASE,
                                                    words<"RESCUE", "SAUVETAGE", "RETTUNG", "RESCATE", "SALVATAGGIO">};
        const char *tag = (g_run.rivals ? tr<"RIVAL GANG", "GANG RIVAL", "FREMDE BANDE", "BANDA RIVAL", "BANDA RIVALE">() : TAGS[c.kind].get());
        char spree[32];
        if (g_run.backup && g_chain == chain_t::spree) {
            std::snprintf(spree, sizeof(spree), tr<"CRIME SPREE %d/%d", "SÉRIE DE CRIMES %d/%d", "SERIE %d/%d", "OLA DE CRÍMENES %d/%d", "SERIE DI CRIMINI %d/%d">(), g_spree + 1, SPREE_LENGTH);
            tag = spree;
        } else if (g_run.backup) {
            tag = (g_chain == chain_t::getaway ? tr<"GETAWAY", "FUITE", "FLUCHT", "FUGA", "FUGA">() : tr<"BACKUP", "RENFORTS", "VERSTÄRKUNG", "REFUERZOS", "RINFORZI">());
        }
        show((c.kind == RESCUE ? 0xFF2374C9 : ui::RED), 7, tag, c.title.get(), "%s", c.task.get());
    }
    log_line("began: %s, %.0f m away, goals %d%d%d%d%d", c.script, static_cast<double>(g_run.distance), g_run.goals[FAST],
             g_run.goals[UNHURT], g_run.goals[RESPONSE], g_run.goals[TOGETHER], g_run.goals[HEALTHY]);
}

void won()
{
    const auto &c = CRIMES[g_run.type];
    static constexpr language::phrase REACHED[] = {
        words<"fast", "rapide", "schnell", "rápido", "veloce">,
        words<"unhurt", "indemne", "unverletzt", "ileso", "illeso">,
        words<"first on scene", "vite sur place", "schnell vor Ort", "rápida llegada", "subito sul posto">,
        words<"stayed close", "resté près", "drangeblieben", "siempre cerca", "sempre vicino">,
        words<"healthy", "en forme", "gesund", "en forma", "in forma">};
    if (g_run.health < 0) {
        g_run.missed[UNHURT] = g_run.missed[HEALTHY] = true;  // the health was never known
    }
    int reached = 0;
    char extra[80] = "";
    for (int i = 0; i < GOAL_COUNT; ++i) {
        if (g_run.goals[i] && !g_run.missed[i] && g_run.close && !g_run.forced) {
            const size_t used = std::strlen(extra);
            std::snprintf(extra + used, sizeof(extra) - used, "%s%s", (reached == 0 ? "  Bonus: " : ", "), REACHED[i].get());
            ++reached;
        }
    }

    const auto old_stats = g_stats;
    const int before = rank_of(g_stats.points);
    g_stats.streak += 1;
    g_stats.best_streak = std::max(g_stats.best_streak, g_stats.streak);
    g_stats.bonus += reached;
    g_stats.stopped[g_run.type] += 1;

    // What comes next
    const auto chain = g_run.backup ? g_chain : chain_t::none;
    g_chain = chain_t::none;
    bool spree_done = false;
    if (chain == chain_t::spree) {
        ++g_spree;
        spree_done = g_spree >= SPREE_LENGTH;
        g_chain = spree_done ? chain_t::none : chain_t::spree;
    } else if (chain == chain_t::none) {
        g_spree = 0;
        if (c.kind == ROBBERY && chases_allowed() && g_cfg.weights[CAR] > 0 && dice(100) < g_cfg.follow_up) {
            g_chain = chain_t::getaway;
        } else if (c.kind == FIGHT && dice(100) < g_cfg.spree) {
            g_chain = chain_t::spree;
            g_spree = 1;
        } else if ((c.kind == FIGHT || c.kind == ROBBERY) && dice(100) < g_cfg.follow_up) {
            g_chain = chain_t::backup;
        }
        if (g_chain != chain_t::getaway && g_cfg.weights[FIGHT] <= 0) {
            g_chain = chain_t::none;
        }
    }

    int points = c.points + reached * 50 + (chain != chain_t::none ? 50 : 0) + (g_run.rivals ? 50 : 0) +
                 (g_run.villain ? 200 : 0) + (spree_done ? 300 : 0);
    points += points * std::min(g_stats.streak - 1, 10) / 10;
    g_stats.points = std::min(g_stats.points + points, 99999999);
    if (!g_run.forced) {
        save_stats();
        suits::crime_won(reached, g_run.villain, spree_done);
        stats::crime_won(c.kind, g_run.villain, spree_done, g_stats.streak);
        rewards::crime_stopped();
    }

    const int rank = rank_of(g_stats.points);
    if (g_cfg.announce) {
        if (rank > before) {
            show(0xFFD98A00, 6, tr<"NEW RANK", "NOUVEAU RANG", "NEUER RANG", "RANGO NUEVO", "NUOVO GRADO">(), RANKS[rank].get(), GAIN.get(), points, g_stats.streak, extra);
        } else {
            show(0xFF2E9E4F, 5, (spree_done ? tr<"SPREE STOPPED", "SÉRIE ARRÊTÉE", "SERIE GESTOPPT", "OLA DETENIDA", "SERIE FERMATA">() : tr<"STOPPED", "ARRÊTÉ", "GESTOPPT", "DETENIDO", "FERMATO">()), c.title.get(), GAIN.get(), points,
                 g_stats.streak, extra);
        }
    }
    log_line("won%s: %s, %.0f s, %d goals, +%d = %d points, streak %d", g_run.forced ? " (TestWin)" : "", c.script,
             static_cast<double>(g_run.fighting), reached, points, g_stats.points, g_stats.streak);
    if (g_run.forced) {
        g_stats = old_stats;  // a test does not count
    }
}

void lost(const char *why)
{
    log_line("%s: %s, player was %sthere, %.0f m away", why, CRIMES[g_run.type].script, g_run.close ? "" : "not ",
             static_cast<double>(g_run.distance));
    g_chain = chain_t::none;
    g_spree = 0;
    // The marker of a mission or race was touched, a race or tour begins, or the extras were opened: the game itself clears the city for that
    const bool cleared = !g_run.stopping && g_run.wet <= 0 && g_run.unloader != nullptr &&
                         (std::strstr(g_run.unloader, "hero_in_trig") != nullptr || std::strncmp(g_run.unloader, "launch_", 7) == 0 || std::strstr(g_run.unloader, "clear_missions_for_unlockables") != nullptr);
    if (cleared) {
        if (g_cfg.announce) {
            show(0xFF5A5470, 4, tr<"OVER", "TERMINÉ", "VORBEI", "SE ACABÓ", "FINITO">(), CRIMES[g_run.type].title.get(), "%s",
                 tr<"Something else has begun, your streak stays", "Autre chose a commencé, ta série continue", "Etwas anderes hat begonnen, deine Serie bleibt", "Ha empezado otra cosa, tu racha sigue", "È iniziato altro, la tua serie continua">());
        }
    } else if (g_run.close && !g_run.stopping) {
        g_stats.streak = 0;
        g_stats.lost += 1;
        save_stats();
        if (g_cfg.announce) {
            show(0xFF5A5470, 4, tr<"LOST", "ÉCHEC", "ENTKOMMEN", "FALLIDO", "FALLITO">(), CRIMES[g_run.type].title.get(), "%s", tr<"Streak ended", "Fin de la série", "Serie beendet", "Fin de la racha", "Serie interrotta">());
        }
    } else if (g_cfg.announce) {
        show(0xFF5A5470, 3, tr<"OVER", "TERMINÉ", "VORBEI", "SE ACABÓ", "FINITO">(), CRIMES[g_run.type].title.get(), "%s",
             g_run.wet > 0 ? tr<"You fell into the water", "Tu es tombé à l'eau", "Du bist ins Wasser gefallen", "Has caído al agua", "Sei caduto in acqua">()
                           : tr<"You left the area", "Tu as quitté la zone", "Du hast das Gebiet verlassen", "Has abandonado la zona", "Hai lasciato la zona">());
    }
}

// The way of the script function unload_script (0x006762B0): the destructor of the script removes its enemies.
void stop_script(void *missions, const char *why)
{
    if (!g_run.stopping) {
        log_line("ended by us: %s", why);
    }
    g_run.stopping = true;
    g_run.stop_reason = why;  // again in the next frame while something is still loading
    using busy_t = bool(__fastcall *)(void *, void *);
    auto *stack = var<void *>(0x0096851C);
    if (stack == nullptr || reinterpret_cast<busy_t>(0x005BB640)(stack, nullptr)) {
        return;
    }
    const part_timer timer(STOP);
    using unload_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<unload_t>(0x005BB3F0)(missions, nullptr);
}

// The car stands with everybody inside until the player is near. The script waits 31 seconds for that, not longer.
void hold_car()
{
    auto &aboard = sv(shared::ALL_ABOARD);
    g_run.aboard = g_run.aboard || aboard > 0;
    if (g_run.distance > 195 && g_run.seconds > 26) {
        // distance_tracker of the script calls everything beyond 200 m lost in the same moment in which the car starts
        aboard = 0;
        g_run.waits = false;
        g_run.stop_reason = "player far away when the car had to start";
    } else if (g_run.distance < 75 || g_run.seconds > 26) {
        g_run.waits = false;
        aboard = (g_run.aboard ? 1.0f : 0.0f);
        log_line("car may drive after %.0f s, %.0f m away, %s", static_cast<double>(g_run.seconds),
                 static_cast<double>(g_run.distance), g_run.aboard ? "all aboard" : "not everybody is in it");
    } else {
        aboard = 0;
    }
}

// Who ends the script of a mission: every way of the game leads through 0x005BB3F0. Name of the running script function.
char g_unloader[96];

template <int Argument>
[[gnu::noinline]] void __fastcall note_unload(void *missions, void *edx)
{
    // Caller: function of the script library, its first argument is the vm_stack. +0x188 vm_thread, +0x10 vm_executable, +4 name
    void *const *frame = static_cast<void *const *>(__builtin_frame_address(0));
    void *stack = frame[Argument];
    const bool first = field<void *>(missions, 0x40) != nullptr && field<uint8_t>(missions, 0x50) == 0;
    if (g_run.type >= 0 && first && stack != nullptr) {
        void *thread = field<void *>(stack, 0x188);
        void *function = thread == nullptr ? nullptr : field<void *>(thread, 0x10);
        // The text may lie in a buffer that the next name overwrites
        std::snprintf(g_unloader, sizeof(g_unloader), "%s", function == nullptr ? "?" : field<string_hash>(function, 0x4).to_string());
        g_run.unloader = g_unloader;
        if (g_run.status == 1) {
            log_always("%s wants to end %s%s", g_run.unloader, CRIMES[g_run.type].script,
                       Argument == 3 ? "" : ": something could not be loaded");
        }
    }
    reinterpret_cast<void(__fastcall *)(void *, void *)>(0x005BB3F0)(missions, edx);
}

void check_goals(const crime_t &c)
{
    const float health = hud_hero_health();
    if (health >= 0) {
        g_run.missed[UNHURT] = g_run.missed[UNHURT] || health < g_run.health - 0.01f;
        g_run.missed[HEALTHY] = g_run.missed[HEALTHY] || health < 0.5f;
        g_run.health = health;
    }
    g_run.missed[FAST] = c.seconds > 0 && g_run.fighting > static_cast<float>(c.seconds);
    g_run.missed[TOGETHER] = g_run.missed[TOGETHER] || (g_run.fighting > 3 && g_run.distance > TOGETHER_DISTANCE[c.kind]);
}

void test_course()
{
    // Everything exists after the first second. Straight above the place there is no wall.
    if (g_cfg.test_warp && !g_run.warped && g_run.seconds > 1.5f && g_run.place_known) {
        g_run.warped = true;
        float place[3] = {g_run.place.x + 3, g_run.place.y + 3, g_run.place.z + 3};
        using warp_t = void(__cdecl *)(float *, int);
        reinterpret_cast<warp_t>(0x0064D280)(place, 1);
        g_hero_known = false;  // not a jump of the player
        log_line("TestWarp to %.0f %.0f %.0f", static_cast<double>(place[0]), static_cast<double>(place[1]),
                 static_cast<double>(place[2]));
    }

    // The way of the goal_tracker in the scripts: all goals reached
    if (g_cfg.test_win > 0 && g_run.close && !g_run.forced && !g_run.waits && g_run.fighting > g_cfg.test_win &&
        sv(shared::TOTAL_SCORE) > 0) {
        g_run.forced = true;
        sv(shared::ACTUAL_SCORE) = sv(shared::TOTAL_SCORE);
        sv(shared::TRACK_SCORE) = sv(shared::TOTAL_SCORE);
        log_line("TestWin");
    }
}

void follow(void *missions, float dt)
{
    const auto &c = CRIMES[g_run.type];
    const int status = flag(shared::MISSION_STATUS);
    if (const auto *hero = matrix_of_hero(); hero != nullptr) {
        // The script of the city holds him at y = -2 for two seconds, then the crime is ended.
        g_run.wet = (hero[13] < -1.5f && hero[13] > -2.5f ? 3.0f : std::max(g_run.wet - dt, 0.0f));
        g_run.lowest = std::min(g_run.lowest, hero[13]);
        const float d = (status == 1 && g_run.begun ? distance_to_event(hero) : -1.0f);
        if (d >= 0) {
            g_run.distance = d;
        } else if (g_run.place_known) {
            g_run.distance = std::hypot(hero[12] - g_run.place.x, hero[13] - g_run.place.y, hero[14] - g_run.place.z);
        }
    }

    if (status == 1 && !g_run.begun) {
        g_run.begun = true;
        announce();
    } else if (g_run.begun && status != g_run.status) {
        if (status == 2) {
            won();
        } else if (status == 3) {
            lost("lost");
        } else if (g_run.status == 1) {
            if (!g_run.stopping) {
                const auto *hero = matrix_of_hero();
                log_always("ended by the game: %s after %.1f s, asked by %s, %s, lowest point %.1f, car %s", c.script,
                           static_cast<double>(g_run.seconds), g_run.unloader != nullptr ? g_run.unloader : "nobody",
                           g_run.wet > 0 ? "player in the water" : "not in the water", static_cast<double>(g_run.lowest),
                           c.kind != CAR ? "-" : g_run.waits ? "waiting" : "driving");
                log_always("  status %d, unload %d, hero at %.0f %.0f %.0f, health %.2f", status,
                         field<uint8_t>(missions, 0x50), static_cast<double>(hero != nullptr ? hero[12] : 0),
                         static_cast<double>(hero != nullptr ? hero[13] : 0), static_cast<double>(hero != nullptr ? hero[14] : 0),
                         static_cast<double>(hud_hero_health()));
            }
            lost("ended");  // taken away: water, death, our own end, start of a mission
        }
    }
    if (g_run.begun) {
        g_run.status = status;
    }

    g_run.seconds += dt;
    if (g_run.stop_reason != nullptr) {
        stop_script(missions, g_run.stop_reason);
        return;
    }
    if (status == 1) {
        // The scripts give up after 30 seconds or beyond 200 m. We decide that ourselves, see below.
        sv(shared::HERO_NOT_ACTIVE) = 0;
        sv(shared::TRACK_DISTANCE) = 0;
        if (g_run.waits) {
            hold_car();
        }

        if (!g_run.close) {
            g_run.close = g_run.distance < (c.kind == CAR ? 60.0f : 45.0f);
            g_run.missed[RESPONSE] = g_run.seconds > g_run.response;
        } else {
            g_run.fighting += dt;
            check_goals(c);
        }
        if (g_run.close && !g_run.villain && flag(shared::SUPER_VILLAIN) == 1) {
            g_run.villain = true;
            log_line("super villain");
            if (g_cfg.announce) {
                show(0xFFB0208F, 6, tr<"SUPER VILLAIN", "SUPER-VILAIN", "SUPERSCHURKE", "SUPERVILLANO", "SUPERCRIMINALE">(), c.title.get(), "%s", tr<"Someone stronger has joined them", "Quelqu'un de plus fort les a rejoints", "Jemand Stärkeres ist dazugekommen", "Alguien más fuerte se les ha unido", "Qualcuno di più forte si è unito a loro">());
            }
        }
        test_course();

        // Victims are carried through the whole city.
        const float limits[] = {g_cfg.leave, g_cfg.leave, 400, 250, g_run.close ? 100000.0f : 300.0f};
        g_run.away = (g_run.distance > limits[c.kind] ? g_run.away + dt : 0);
        if (g_run.away > 6) {
            stop_script(missions, "player left");
        } else if (!g_run.close && g_run.seconds > 90) {
            stop_script(missions, "nobody came");
        } else if (g_run.seconds > g_cfg.longest) {
            stop_script(missions, "takes too long");
        }
    } else if (g_run.begun) {
        // The scripts wait here until the player has left the beaten ones behind.
        g_run.ended += dt;
        if (g_run.ended > 120) {
            stop_script(missions, "does not end");
        }
    }
}

// Fast travel and other jumps: the crime ends without a loss unless the player lands next to it.
void look_at_hero(float dt)
{
    const auto *hero = matrix_of_hero();
    if (hero == nullptr) {
        g_hero_known = false;
        g_fresh = true;
        return;
    }
    if (g_hero_known && dt <= 0) {
        return;  // the clock has steps of 16 ms, the next frame sees the whole way
    }

    const place_t now{hero[12], hero[13], hero[14]};
    if (g_hero_known) {
        const float moved = std::hypot(now.x - g_hero.x, now.y - g_hero.y, now.z - g_hero.z);
        if (moved > 60) {
            log_line("player jumped %.0f m", static_cast<double>(moved));
            g_speed_x = g_speed_z = 0;
            if (g_run.type >= 0 && g_run.place_known && g_run.stop_reason == nullptr && !g_run.stopping) {
                const float d = std::hypot(now.x - g_run.place.x, now.y - g_run.place.y, now.z - g_run.place.z);
                const bool carries = CRIMES[g_run.type].kind == RESCUE && g_run.close && moved < 400;
                if (d > 120 && !carries && (g_run.status == 1 || !g_run.begun)) {
                    g_run.stop_reason = "player travelled";
                }
            }
            if (g_run.type < 0) {
                g_chain = chain_t::none;
                g_spree = 0;
                g_search = (g_search.found >= 0 ? g_search : search_t{});
                g_wait = std::max(g_wait, 10.0f);
            }
        } else {
            const float part = std::min(dt * 2, 1.0f);
            g_speed_x += ((now.x - g_hero.x) / dt - g_speed_x) * part;
            g_speed_z += ((now.z - g_hero.z) / dt - g_speed_z) * part;
        }
    }
    g_hero = now;
    g_hero_known = true;
}

void finish()
{
    if (g_run.begun && g_run.status == 1) {
        lost("ended");
    }
    log_line("script gone: %s after %.0f s", CRIMES[g_run.type].script, static_cast<double>(g_run.seconds));
    g_before_last = g_last_type;
    g_last_type = g_run.type;
    g_wait = (g_chain != chain_t::none ? 4.0f : next_wait());
    log_line("next one in %.0f s", static_cast<double>(g_wait));
    g_run = {};
}

bool key_pressed()
{
    static bool was_down = false;
    if (g_cfg.key == 0) {
        return false;
    }
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    const bool down = (GetAsyncKeyState(g_cfg.key) & 0x8000) != 0 && process == GetCurrentProcessId();
    const bool pressed = down && !was_down;
    was_down = down;
    return pressed;
}

void advance(void *missions)
{
    static DWORD last = GetTickCount();
    const DWORD now = GetTickCount();
    const float dt = std::min(static_cast<float>(now - last) * 0.001f, 0.1f);
    last = now;
    if (!variables_ready() || in_arena()) {
        g_fresh = true;
        g_hero_known = false;
        g_run = {};
        g_search = {};
        g_notice = {};
        return;
    }

    g_notice.left -= dt;
    g_notice.age += dt;

    look_at_hero(dt);
    void *script = field<void *>(missions, 0x40);
    if (g_run.type >= 0 && script != g_run.script) {
        finish();
    }
    if (g_run.type < 0 && script != nullptr) {
        if (const int type = crime_of(name_of(script)); type >= 0) {
            begin(script, type);
        }
    }

    static float s_until = modern_ini::get_float("Crimes", "TestNow", 0);  // for tests: once, after so many seconds of free roaming
    bool pressed = key_pressed();
    if (s_until > 0 && g_run.type < 0 && script == nullptr && is_free_roam(missions) && (s_until -= dt) <= 0) {
        pressed = true;
    }
    if (g_run.type >= 0) {
        if (pressed) {
            stop_script(missions, "key");
        } else {
            follow(missions, dt);
        }
        return;
    }

    if (g_search.found >= 0) {
        // Its pack is loading. Neither loading nor running: the game has no such pack.
        if (script == nullptr && field<void *>(missions, 0x3C) == nullptr && ++g_search.found_frames > 30) {
            log_line("cannot be loaded: %s", CRIMES[g_search.found].script);
            g_broken |= 1u << g_search.found;
            sv(shared::MISSION_TYPE) = 0;
            g_search = {};
            g_wait = 5;
        }
        return;
    }

    if (script != nullptr || field<void *>(missions, 0x3C) != nullptr || !is_free_roam(missions)) {
        if (pressed) {
            log_line("key: not possible now, status %.0f, events %.0f, script %s", static_cast<double>(sv(shared::MISSION_STATUS)),
                     static_cast<double>(sv(shared::ENABLE_EVENTS)), name_of(script));
        }
        g_search = {};
        g_busy += dt;
        if (g_busy > 2) {
            g_chain = chain_t::none;
            g_spree = 0;
            g_wait = std::max(g_wait, 15.0f);  // some rest after a mission
        }
        return;
    }
    g_busy = 0;
    if (g_fresh) {
        g_fresh = false;
        g_wait = next_wait();
        g_chain = chain_t::none;
        g_spree = 0;
        log_line("city is free, first one in %.0f s", static_cast<double>(g_wait));
    }

    if (g_hold) {
        g_search = {};
        g_wait = std::max(g_wait, 15.0f);
        g_chain = chain_t::none;
        g_spree = 0;
    } else if (pressed) {
        start_search(true);
    } else if (!g_search.active) {
        g_wait -= dt;
        if (g_wait <= 0) {
            start_search(false);
        }
    }
}

// Belongs to the picture that has just ended
void look_at_times()
{
    auto &t = g_times;
    const float ms = (t.last != 0 ? ms_since(t.last) : 0);
    t.last = ticks();
    float parts[PART_COUNT];
    std::copy(std::begin(t.parts), std::end(t.parts), parts);
    std::fill(std::begin(t.parts), std::end(t.parts), 0.0f);
    parts[OWN] = std::max(parts[OWN] - parts[STOP], 0.0f);  // measured inside of it
    if (!g_cfg.log || ms <= 0) {
        return;
    }

    const auto rest = [](float whole, const float *p) {
        return static_cast<double>(whole - p[OWN] - p[STOP] - p[UNLOAD] - p[SEARCH]);
    };
    if (ms > SLOW_PICTURE && (g_run.type >= 0 || g_search.active || t.watch > 0)) {
        log_line("slow picture %.0f ms: crimes %.1f, stop %.1f, unload %.1f, search %.1f, rest of the game %.1f", static_cast<double>(ms),
                 static_cast<double>(parts[OWN]), static_cast<double>(parts[STOP]), static_cast<double>(parts[UNLOAD]),
                 static_cast<double>(parts[SEARCH]), rest(ms, parts));
    }
    if (t.watch > 0) {
        ++t.pictures;
        if (ms > t.longest) {
            t.longest = ms;
        }
        for (int i = 0; i < PART_COUNT; ++i) {
            t.longest_parts[i] = std::max(t.longest_parts[i], parts[i]);
        }
        t.watch -= ms * 0.001f;
        if (t.watch <= 0) {
            log_line("cleaned up: %d pictures, longest %.1f ms; longest parts: crimes %.2f, stop %.2f, unload %.2f, search %.2f",
                     t.pictures, static_cast<double>(t.longest), static_cast<double>(t.longest_parts[OWN]),
                     static_cast<double>(t.longest_parts[STOP]), static_cast<double>(t.longest_parts[UNLOAD]),
                     static_cast<double>(t.longest_parts[SEARCH]));
        }
    }
}

// From now on for three seconds, or again from the start
void watch_times()
{
    if (g_times.watch <= 0) {
        g_times.longest = 0;
        g_times.pictures = 0;
        std::fill(std::begin(g_times.longest_parts), std::end(g_times.longest_parts), 0.0f);
    }
    g_times.watch = 3;
}

// Each frame of the running game: mission_manager::unload_script_if_requested in mission_manager::frame_advance
void __fastcall unload_if_requested(void *missions, void *)
{
    look_at_times();
    const bool ran = g_run.type >= 0;
    {
        const part_timer timer(OWN);
        advance(missions);
    }
    // From our stop or from the end of the script on
    if ((ran && g_run.type < 0) || g_run.stop_reason != nullptr) {
        watch_times();
    }
    const part_timer timer(UNLOAD);
    using original_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<original_t>(0x005DBD00)(missions, nullptr);
}

// ---------------------------------------------------------------------------------------------
// Drawing

void draw(ui::canvas &p, float y)
{
    const float u = p.u;
    const float middle = p.width * 0.5f;
    const float alpha = p.alpha;
    const ui::text_style lean{0, ui::INK, ui::TILT, 1.5f * u};

    if (g_notice.left > 0) {
        const float in = std::clamp(g_notice.age * 5, 0.0f, 1.0f);
        p.alpha = alpha * std::min(in, std::clamp(g_notice.left * 3, 0.0f, 1.0f));
        const float w = std::max({p.text_width(ui::FONT_TEXT, g_notice.title, 40 * u, 1.5f * u),
                                  p.text_width(ui::FONT_TEXT, g_notice.text, 24 * u), 260 * u}) + 72 * u;
        const float h = 104 * u;
        const float x = middle - w * 0.5f + (1 - in) * (1 - in) * 80 * u;
        y += 22 * u;
        p.panel(x, y, w, h, ui::TILT, ui::with_alpha(ui::NIGHT, 0.85f));
        p.keyline(x, y, w, h, ui::TILT);
        p.text(ui::FONT_TEXT, g_notice.title, x + w * 0.5f, y + 54 * u, 40 * u, ui::PAPER, 0.5f, lean);
        p.text(ui::FONT_TEXT, g_notice.text, x + w * 0.5f, y + 87 * u, 24 * u, ui::YELLOW, 0.5f);

        const float tag = p.text_width(ui::FONT_TEXT, g_notice.tag, 22 * u, 1.5f * u) + 28 * u;
        const float tx = x + 24 * u;
        const float ty = y - 22 * u;
        p.box(tx - 9 * u, ty + 5 * u, tag + 5 * u, 34 * u, ui::TILT, ui::CYAN);
        p.box(tx, ty, tag, 29 * u, ui::TILT, g_notice.color);
        p.frame(tx, ty, tag, 29 * u, ui::TILT, 5 * u, ui::INK);
        p.text(ui::FONT_TEXT, g_notice.tag, tx + 14 * u, ty + 22 * u, 22 * u, ui::PAPER, 0, lean);
    } else if (g_run.type >= 0 && g_run.status == 1 && g_cfg.announce) {
        // Small line while it runs: distance until the player is there, then the bonus goals
        const auto &c = CRIMES[g_run.type];
        char text[128] = "";
        const auto add = [&text]<typename... Args>(const char *format, Args... args) {
            const size_t used = std::strlen(text);
            std::snprintf(text + used, sizeof(text) - used, format, args...);
        };
        if (!g_run.close) {
            add("%s  %d m", c.title.get(), static_cast<int>(g_run.distance));
            if (const int left = static_cast<int>(g_run.response - g_run.seconds); g_run.goals[RESPONSE] && left > 0) {
                add(tr<"  BE THERE IN %d:%02d", "  SUR PLACE EN %d:%02d", "  VOR ORT IN %d:%02d", "  LLEGA EN %d:%02d", "  ARRIVA IN %d:%02d">(), left / 60, left % 60);
            }
        } else {
            const auto open = [](goal_t goal) { return g_run.goals[goal] && !g_run.missed[goal]; };
            if (const int left = c.seconds - static_cast<int>(g_run.fighting); open(FAST) && left > 0) {
                add("  %d:%02d", left / 60, left % 60);
            }
            if (open(UNHURT)) {
                add("  %s", tr<"NO DAMAGE", "SANS DÉGÂTS", "OHNE TREFFER", "SIN DAÑO", "SENZA DANNI">());
            }
            if (open(HEALTHY)) {
                add("  %s", tr<"KEEP HALF YOUR HEALTH", "GARDE LA MOITIÉ DE TA VIE", "HALBES LEBEN BEHALTEN", "CONSERVA MEDIA VIDA", "CONSERVA METÀ VITA">());
            }
            if (open(TOGETHER)) {
                add(tr<"  STAY WITHIN %d m", "  RESTE À MOINS DE %d m", "  BLEIB NÄHER ALS %d m", "  A MENOS DE %d m", "  RESTA ENTRO %d m">(), static_cast<int>(TOGETHER_DISTANCE[c.kind]));
            }
            if (text[0] != '\0') {
                const std::string goals = text;
                std::snprintf(text, sizeof(text), "BONUS%s", goals.c_str());
            }
        }
        if (text[0] != '\0') {
            const ui::text_style style{3 * u, ui::INK, ui::TILT, 1 * u};
            p.text(ui::FONT_TEXT, text, middle, y + 24 * u, 26 * u, ui::PAPER, 0.5f, style);
        }
    }
    p.alpha = alpha;
}

int parse_key(const std::string &text)
{
    if (text.size() >= 2 && (text[0] == 'F' || text[0] == 'f')) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 12 ? VK_F1 + number - 1 : 0;
    }
    return 0;
}

bool calls(uint32_t address, uint32_t target)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    int32_t distance = 0;
    std::memcpy(&distance, code + 1, sizeof(distance));
    return code[0] == 0xE8 && address + 5 + static_cast<uint32_t>(distance) == target;
}

}  // namespace

void crimes_set_hold(bool hold)
{
    g_hold = hold;
}

bool crimes_idle()
{
    return g_run.type < 0 && !g_search.active && g_chain == chain_t::none;
}

static void read_values()
{
    g_cfg.wait_min = std::clamp(modern_ini::get_float("Crimes", "WaitMin", 30), 3.0f, 3600.0f);
    g_cfg.wait_max = std::clamp(modern_ini::get_float("Crimes", "WaitMax", 75), g_cfg.wait_min, 3600.0f);
    g_cfg.chases = modern_ini::get_int("Crimes", "Chases", 1);
    constexpr const char *KINDS[] = {"Fights", "Robberies", "CarChases", "FootChases", "Rescues"};
    for (int i = 0; i < 5; ++i) {
        g_cfg.weights[i] = std::clamp(modern_ini::get_int("Crimes", KINDS[i], 100), 0, 1000);
    }
    g_cfg.follow_up = modern_ini::get_int("Crimes", "FollowUp", 25);
    g_cfg.spree = modern_ini::get_int("Crimes", "Spree", 12);
    g_cfg.guest_gang = modern_ini::get_int("Crimes", "GuestGang", 25);
    g_cfg.leave = std::clamp(modern_ini::get_float("Crimes", "LeaveDistance", 250), 160.0f, 2000.0f);
    g_cfg.longest = std::clamp(modern_ini::get_float("Crimes", "MaxMinutes", 6), 1.0f, 60.0f) * 60;
}

void reload::crimes()
{
    read_values();
}

void crimes_patch()
{
    if (modern_ini::get_int("Crimes", "Enabled", 1) == 0) {
        return;
    }

    g_cfg.log = modern_ini::get_int("Crimes", "Log", 0) != 0;
    read_values();
    g_cfg.announce = modern_ini::get_int("Crimes", "Announce", 1) != 0;
    g_cfg.key = parse_key(modern_ini::get_string("Crimes", "TestKey", ""));
    g_cfg.test_type = modern_ini::get_string("Crimes", "TestType", "");

    g_cfg.test_near = modern_ini::get_int("Crimes", "TestNear", 0) != 0;
    g_cfg.test_warp = modern_ini::get_int("Crimes", "TestWarp", 0) != 0;
    g_cfg.test_win = std::max(modern_ini::get_float("Crimes", "TestWin", 0), 0.0f);

    // unload_script_if_requested, get_script; the functions called by us
    constexpr uint8_t WARP[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF};
    constexpr uint8_t BUSY[] = {0x83, 0x39, 0x00, 0x53, 0x0F, 0x94, 0xC3};
    constexpr uint8_t UNLOAD[] = {0x8B, 0x41, 0x40, 0x85, 0xC0, 0x74, 0x12};
    if (!calls(0x005E1A65, 0x005DBD00) || !calls(0x005E1B04, 0x005E13D0) ||
        !modern_ini::bytes_match(0x005BB640, BUSY, sizeof(BUSY)) ||
        !modern_ini::bytes_match(0x005BB3F0, UNLOAD, sizeof(UNLOAD)) ||
        !modern_ini::bytes_match(0x0064D280, WARP, sizeof(WARP))) {
        log_line("unexpected code, nothing changed");
        return;
    }

    // Only to know who ends an event: unload_script and the two functions that end it if loading fails
    if (calls(0x006762CA, 0x005BB3F0) && calls(0x00664477, 0x005BB3F0) && calls(0x006644D9, 0x005BB3F0)) {
        REDIRECT(0x006762CA, note_unload<3>);
        REDIRECT(0x00664477, note_unload<4>);
        REDIRECT(0x006644D9, note_unload<4>);
    }

    std::srand(GetTickCount());
    load_stats();
    follow_savegames();
    REDIRECT(0x005E1A65, unload_if_requested);
    REDIRECT(0x005E1B04, get_script);
    if (g_cfg.announce) {
        hud_set_layer(draw);
    }
    log_line("ready: %d points, streak %d", g_stats.points, g_stats.streak);
}
