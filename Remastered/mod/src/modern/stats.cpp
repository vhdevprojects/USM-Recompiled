// Nothing of the game is changed here. The slot is followed the same way as in suits.cpp, so that tokens and awards
// always belong to the same savegame.

#include "stats.h"

#include "arena.h"
#include "awards.h"
#include "carnage.h"
#include "carnage_moves.h"
#include "controller_ini.h"
#include "difficulty.h"
#include "liberty.h"
#include "photo.h"
#include "suits.h"
#include "travel.h"

#include "../game.h"
#include "../game_settings.h"
#include "utility.h"
#include "../modapi/mod_events.h"
#include "../modapi/playthrough_records.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace stats {
namespace {

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

// Names in the file, order of "id"
constexpr const char *KEYS[] = {
    "swung", "run", "crawled", "zipped", "leapt", "top_speed", "deepest_fall", "air_time", "swings", "zips", "web_fluid",
    "enemies", "combo", "thrown_cars", "rampages", "victims", "failed",
    "events", "fights", "robberies", "car_chases", "foot_chases", "rescues", "villains", "sprees", "streak", "hard_crimes",
    "story", "story_percent", "finished", "story_bosses", "races", "human_torch", "tours", "collected", "island", "torch",
    "arena_wins", "arena_bosses", "arena_rush", "arena_enemies", "arena_combo", "waves_normal", "waves_hard", "waves_master", "waves_bosses",
    "suits", "figures", "photos", "night_owl",
    "time_spider", "time_venom", "time_carnage", "time_arena",
    "awards"};
static_assert(std::size(KEYS) == COUNT);

bool g_installed = false;
bool g_log = false;
bool g_classic_flags = true;

// Opening and closing a file can take half a second, so a thread of its own writes (as in suits.cpp).
struct {
    SRWLOCK lock{};
    HANDLE wake = nullptr;
    std::string log;
    std::string progress;  // whole file, empty = nothing new
} g_writer;

std::string progress_path()
{
    return modern_ini::exe_dir() + "usm_awards.ini";
}

DWORD WINAPI write_thread(void *)
{
    while (WaitForSingleObject(g_writer.wake, INFINITE) == WAIT_OBJECT_0) {
        std::string log;
        std::string progress;
        AcquireSRWLockExclusive(&g_writer.lock);
        log.swap(g_writer.log);
        progress.swap(g_writer.progress);
        ReleaseSRWLockExclusive(&g_writer.lock);

        if (!log.empty()) {
            if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
                std::fwrite(log.data(), 1, log.size(), file);
                std::fclose(file);
            }
        }
        if (!progress.empty()) {
            // Complete new file first, so that a crash never leaves half of it
            const auto fresh = progress_path() + ".new";
            if (FILE *file = std::fopen(fresh.c_str(), "w")) {
                const bool complete = std::fwrite(progress.data(), 1, progress.size(), file) == progress.size();
                if (std::fclose(file) == 0 && complete) {
                    MoveFileExA(fresh.c_str(), progress_path().c_str(), MOVEFILE_REPLACE_EXISTING);
                }
            }
        }
    }
    return 0;
}

// Only called by the game's own thread
void write_later(const std::string &log, const std::string &progress)
{
    AcquireSRWLockExclusive(&g_writer.lock);
    g_writer.log += log;
    if (!progress.empty()) {
        g_writer.progress = progress;
    }
    ReleaseSRWLockExclusive(&g_writer.lock);
    if (g_writer.wake == nullptr) {
        g_writer.wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        if (const HANDLE thread = CreateThread(nullptr, 0, write_thread, nullptr, 0, nullptr); thread != nullptr) {
            CloseHandle(thread);
        }
    }
    SetEvent(g_writer.wake);
}

// ---------------------------------------------------------------------------------------------
// Progress per savegame slot

constexpr int UNSAVED = -1;
std::map<int, record_t> g_records;  // UNSAVED is only kept in memory
int g_slot = UNSAVED;

int slot()
{
    const int shown = suits::looked_at_slot();  // the arena in the main menu
    return shown >= 0 ? shown : g_slot;
}

void load_file()
{
    FILE *file = std::fopen(progress_path().c_str(), "r");
    if (file == nullptr) {
        return;
    }
    record_t *into = nullptr;
    char buffer[256];
    while (std::fgets(buffer, sizeof(buffer), file) != nullptr) {
        std::string line{buffer};
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' ')) {
            line.pop_back();
        }
        if (line.rfind("[Slot", 0) == 0) {
            const int number = std::atoi(line.c_str() + 5);
            into = playthrough_records::is_key(number) ? &g_records[number] : nullptr;
            continue;
        }
        const auto equal = line.find('=');
        if (into == nullptr || equal == std::string::npos || line[0] == ';') {
            continue;
        }
        const auto key = line.substr(0, equal);
        const auto *text = line.c_str() + equal + 1;
        if (key == "Playthrough") {
            into->playthrough = static_cast<uint32_t>(std::strtoul(text, nullptr, 10));
        } else if (key == "Known") {
            into->known = std::atoi(text) != 0;
        } else if (key == "Bosses") {
            into->bosses = static_cast<unsigned>(std::strtoul(text, nullptr, 10));
        } else if (key == "Classics") {
            into->classics = static_cast<unsigned>(std::strtoul(text, nullptr, 10));
        } else if (key == "Owed") {
            into->owed = std::clamp(std::atoi(text), 0, 9999);
        } else if (key.rfind("Award.", 0) == 0) {
            into->awards[key.substr(6)] = std::atoi(text) == UNTOLD ? UNTOLD : TOLD;
        } else {
            const auto it = std::find(std::begin(KEYS), std::end(KEYS), key);
            const double number = std::atof(text);
            if (it != std::end(KEYS) && number >= 0 && number < 1e12) {
                into->values[it - std::begin(KEYS)] = number;
            }
        }
    }
    std::fclose(file);
}

// ---------------------------------------------------------------------------------------------
// Slot

using method_t = int(__fastcall *)(void *, void *);
method_t g_update = nullptr;
method_t g_after_load = nullptr;
method_t g_after_save = nullptr;
bool g_loaded = false;
bool g_saved = false;
DWORD g_next_check = 0;
double g_last_gang = -1;
double g_since_save = 0;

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

uint32_t save_manager()
{
    const auto game = mem<uint32_t>(0x009682E0);
    return game != 0 ? mem<uint32_t>(game + 0xC0) : 0;
}

uint32_t hero()
{
    const auto world = mem<uint32_t>(0x0095C770);
    return world != 0 && mem<int>(world + 0x238) > 0 ? mem<uint32_t>(world + 0x230) : 0;
}

void follow_slot()
{
    const auto manager = save_manager();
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
    if (loaded) {
        g_slot = number;
        g_records.erase(UNSAVED);
        playthrough_records::take(g_records, number, mod_events::playthrough_of(number), mod_events::first_playthrough_of(number));
        g_next_check = GetTickCount() + 2500;  // a little after suits.cpp
        g_last_gang = -1;
        log_line("savegame loaded: slot %d, %u awards", number, static_cast<unsigned>(g_records[number].awards.size()));
    } else if (saved) {
        if (number != g_slot) {
            playthrough_records::put(g_records, number, record_t{record()}, mod_events::playthrough_saved(number), mod_events::first_playthrough_of(number));
            log_line("saved in slot %d, progress taken from %d", number, g_slot);
            g_slot = number;
        }
        g_records.erase(UNSAVED);
        save();
    }
}

int __fastcall update(void *self, void *)
{
    const int result = g_update(self, nullptr);
    if (hero() != 0) {
        if (g_next_check == 0) {
            g_next_check = GetTickCount() + 3500;
        }
        follow_slot();
    }
    return result;
}

// ---------------------------------------------------------------------------------------------
// Measuring

void raise(id what, double to)
{
    auto &v = record().values[what];
    v = std::max(v, to);
}

void add(id what, double more = 1)
{
    record().values[what] += more;
}

enum loco_mode { LOCO_RUNNING = 1, LOCO_CRAWLING = 2, LOCO_SWINGING = 3, LOCO_FALLING = 5, LOCO_JUMP = 6, LOCO_ZIP = 9 };  // eHeroLocoMode

struct {
    uint32_t hero = 0;
    int mode = 0;
    float place[3]{};
    float velocity[3]{};
    float steady = 0;  // seconds of measuring without a gap
    float peak = 0;    // highest point since the last hold
    float air = 0;     // seconds since ground or wall
    bool rampage = false;
    double chain_left = 0;
    double chain = 0;
} g_m;

void measure(float dt)
{
    const auto h = hero();
    const auto controller = h != 0 ? mem<uint32_t>(h + 0x8C) : 0;
    const auto matrix = h != 0 ? mem<uint32_t>(h + 0x14) : 0;
    if (controller == 0 || matrix == 0 || dt < 0.0005f) {
        g_m.hero = 0;
        return;
    }
    const auto *p = &mem<float>(matrix + 0x30);
    const int mode = mem<int>(controller + 0x0C);
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) {
        g_m.hero = 0;
        return;
    }
    const float d[3] = {p[0] - g_m.place[0], p[1] - g_m.place[1], p[2] - g_m.place[2]};
    const float way = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    // Faster than 120 m/s: put somewhere else (fast travel, restart)
    const bool follows = g_m.hero == h && way < 120 * dt && !travel_covered();
    if (!follows) {
        g_m.steady = 0;
        g_m.air = 0;
        g_m.peak = p[1];
        std::fill(std::begin(g_m.velocity), std::end(g_m.velocity), 0.0f);
    } else {
        g_m.steady += dt;
        const float part = 1 - std::exp(-dt / 0.2f);
        float square = 0;
        for (int i = 0; i < 3; ++i) {
            g_m.velocity[i] += (d[i] / dt - g_m.velocity[i]) * part;
            square += g_m.velocity[i] * g_m.velocity[i];
        }
        if (g_m.steady > 0.6f) {
            raise(TOP_SPEED, static_cast<double>(std::sqrt(square)));
        }

        const bool falls = mode == LOCO_FALLING || mode == LOCO_JUMP;
        g_m.peak = falls ? std::max(g_m.peak, p[1]) : p[1];
        raise(DEEPEST_FALL, static_cast<double>(g_m.peak - p[1]));
        const bool flies = falls || mode == LOCO_SWINGING || mode == LOCO_ZIP;
        g_m.air = flies ? g_m.air + dt : 0;
        raise(AIR_TIME, static_cast<double>(g_m.air));

        switch (mode) {
        case LOCO_RUNNING: add(RUN, static_cast<double>(std::hypot(d[0], d[2]))); break;
        case LOCO_CRAWLING: add(CRAWLED, static_cast<double>(way)); break;
        case LOCO_SWINGING: add(SWUNG, static_cast<double>(way)); break;
        case LOCO_ZIP: add(ZIPPED, static_cast<double>(way)); break;
        default: break;
        }
        if (mode != g_m.mode) {
            add(SWINGS, mode == LOCO_SWINGING ? 1 : 0);
            add(ZIPS, mode == LOCO_ZIP ? 1 : 0);
        }
    }
    g_m.hero = h;
    g_m.mode = mode;
    std::copy(p, p + 3, g_m.place);

    const bool rampage = carnage_rampage_active();
    if (rampage && !g_m.rampage) {
        add(RAMPAGES);
    }
    g_m.rampage = rampage;
    add(carnage::is_active() ? TIME_CARNAGE : mem<int>(controller + 0x420) == 2 ? TIME_VENOM : TIME_SPIDER, static_cast<double>(dt));
}

// ---------------------------------------------------------------------------------------------
// Counters of the savegame

// Sum of numbers in a row, below 0 = not usable
double script_number(uint32_t offset, uint32_t count = 1)
{
    const auto holder = mem<uint32_t>(0x00965EEC);
    const auto block = holder != 0 ? mem<uint32_t>(holder + 4) : 0;
    double sum = 0;
    for (uint32_t i = 0; block != 0 && i < count; ++i) {
        const float part = mem<float>(block + offset + i * 4);
        if (!(part >= 0 && part < 1000000)) {
            return -1;
        }
        sum += static_cast<double>(part);
    }
    return block != 0 ? sum : -1;
}

// game_data_meat, the same numbers as on the original page "game status". Miles become metres.
double saved_metres(uint32_t offset)
{
    const auto manager = save_manager();
    if (manager == 0) {
        return 0;
    }
    const float miles = mem<float>(manager + offset);
    return miles >= 0 && miles < 100000 ? static_cast<double>(miles) / 0.0006213712 : 0;
}

// Steps of the story after which the fights of the arena (FIGHTS) are over
constexpr int BOSS_STEPS[] = {0, 1, 5, 8, 15, 19, 24, 26, 27, 29, 30};

constexpr int LAST_STEP = 32;

// How many of the numbers in a row are set, below 0 = not usable
int script_flags(uint32_t offset, uint32_t count)
{
    int set = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const double v = script_number(offset + i * 4);
        if (v < 0) {
            return -1;
        }
        set += v > 0.5;
    }
    return set;
}

// Costume of the game, by its number: earned in the original way or bought with tokens
bool has_costume(uint32_t number)
{
    return script_number(0x720 + number * 4) > 0.5 ||
           std::any_of(suits::all().begin(), suits::all().end(), [&](const suits::suit_t &suit) {
               return suit.costume == static_cast<int>(number) && !suit.adds && suits::is_bought(suit);
           });
}

// The numbers of a savegame with everything: 55 races, 36 combat tours, 190 collected tokens
constexpr int ALL_RACES = 55;
constexpr int ALL_TOURS = 36;
constexpr int ALL_COLLECTED = 190;

// Same order as the texts 154 and 171 of the game and as the flags of the savegame from +0x3AE on
bool classic_is_reached(int number)
{
    const bool johnny = script_number(0x1050) > 4.5 || script_flags(0x1054, 5) == 5;
    const bool collected = script_number(0x1068, 4) > ALL_COLLECTED - 0.5;
    switch (number) {
    case 0: return script_flags(0xD18, ALL_RACES) == ALL_RACES;  // gv_trick_marker_ultimate_medal_status
    case 1: return johnny;
    case CLASSIC_TAXI: return value(RESCUES) >= TAXI_RESCUES;
    case 3: return collected;
    case 4: return script_flags(0x5E4, 79) == 79;  // comic covers
    case 5: return has_costume(2);
    case 6: return has_costume(1);
    case 7: return has_costume(4);
    case 8: return has_costume(0) && has_costume(1) && has_costume(2) && has_costume(4) && has_costume(5);  // 3 is the normal suit
    case 9: return script_flags(0x55C, 19) == 19;  // concept art
    case 10: return g_game_ptr->gamefile->field_340.m_swing_speed >= 3;
    // Order of the texts: Yancy Street (skin), Die-Caste (merc), High Rollers (srk), Mei Hua Bang (ftb)
    case 11: return script_number(0x7A8) > 499.5;
    case 12: return script_number(0x7A4) > 499.5;
    case 13: return script_number(0x7A0) > 499.5;
    case 14: return script_number(0x79C) > 499.5;
    case 15: return script_number(0x3C) > 0.5;
    case 16: return script_number(0x3C) > 0.5 && johnny && collected && script_number(0x770, 4) > ALL_RACES - 0.5 && script_number(0x156C) > ALL_TOURS - 0.5;
    default: return false;
    }
}

// Sets the flags the original page reads. They belong to the savegame, but no code of the game sets them.
void check_classics()
{
    auto &r = record();
    for (int i = 0; i < CLASSICS; ++i) {
        const unsigned bit = 1u << i;
        if ((r.classics & bit) == 0 && classic_is_reached(i)) {
            r.classics |= bit;
            log_line("award of the original %d reached", i);
        }
        if (auto &flag = mem<uint8_t>(save_manager() + 0x3AE + static_cast<uint32_t>(i)); (r.classics & bit) != 0 && flag == 0 && g_classic_flags && is_stored()) {
            flag = 1;
        }
    }
}

bool read_counters()
{
    auto &r = record();
    const bool first = !r.known;
    if (first) {
        r.known = true;
        r.values[RUN] += saved_metres(0x3D4) + saved_metres(0x3FC);
        r.values[CRAWLED] += saved_metres(0x3D8) + saved_metres(0x400);
        r.values[SWUNG] += saved_metres(0x3DC);
        r.values[ZIPPED] += saved_metres(0x3E0);
    }
    raise(LEAPT, saved_metres(0x404));
    if (const float fluid = mem<float>(save_manager() + 0x3E4); fluid >= 0 && fluid < 1e8f) {
        raise(FLUID, static_cast<double>(fluid));
    }
    if (const int cars = mem<int>(save_manager() + 0x40C); cars >= 0 && cars < 1000000) {
        raise(THROWN_CARS, cars);
    }

    const int step = suits::story_step();
    const bool finished = script_number(0x3C) > 0.5;
    if (step >= 0) {
        raise(STORY, step);
        raise(STORY_PERCENT, std::min(step * 100 / LAST_STEP, 99));
    }
    raise(FINISHED, finished ? 1 : 0);
    raise(STORY_PERCENT, finished ? 100 : 0);
    raise(STORY_BOSSES, static_cast<double>(std::count_if(std::begin(BOSS_STEPS), std::end(BOSS_STEPS),
                                                          [&](int s) { return finished || s < step; })));
    raise(EVENTS, script_number(0x7B8));
    raise(RACES, script_number(0x770, 8));
    // Five races exist. The total and the five flags say the same
    raise(HUMAN_TORCH, std::max(script_number(0x1050), static_cast<double>(script_flags(0x1054, 5))));
    raise(TOURS, script_number(0x156C));
    raise(COLLECTED, script_number(0x1068, 4));
    raise(ISLAND, liberty::has_island() && liberty::visited() ? 1 : 0);
    raise(TORCH, liberty::has_landmark() && liberty::landmark_found() ? 1 : 0);

    int suits_owned = 0;
    int figures = 0;
    for (int f = 0; f < suits::FIGURE_COUNT; ++f) {
        const int owned = suits::owned(static_cast<suits::figure_t>(f));
        suits_owned += owned;
        figures += owned > 0;
    }
    raise(SUITS, suits_owned);
    raise(FIGURES, figures);

    check_classics();

    SYSTEMTIME now{};
    GetLocalTime(&now);
    raise(NIGHT_OWL, now.wHour == 3 ? 1 : 0);
    return first;
}

// Gang members defeated shortly after each other. The scripts count them one by one.
void follow_chain(float dt)
{
    const double gang = script_number(0x79C, 4);
    if (gang < 0) {
        return;
    }
    raise(ENEMIES, gang);
    g_m.chain_left -= static_cast<double>(dt);
    if (g_m.chain_left <= 0) {
        g_m.chain = 0;
    }
    const double more = gang - g_last_gang;
    if (g_last_gang >= 0 && more > 0.5 && more < 12) {
        g_m.chain += more;
        g_m.chain_left = 4;
        raise(COMBO, g_m.chain);
    }
    g_last_gang = gang;
}

uint32_t call_target(uint32_t address)
{
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + mem<uint32_t>(address + 1) : 0;
}

}  // namespace

// ---------------------------------------------------------------------------------------------

record_t &record()
{
    return g_records[slot()];
}

double value(id what)
{
    return record().values[what];
}

bool is_stored()
{
    return slot() != UNSAVED && !suits::is_test_balance();
}

void save()
{
    g_since_save = 0;
    if (!is_stored()) {
        return;
    }
    char line[96];
    std::string text = "; Statistics and awards of each savegame slot (usm_modern.ini, [Awards]). Deleting this file resets them,\n"
                       "; awards are paid again then.\n";
    for (const auto &[number, r] : g_records) {
        if (number == UNSAVED) {
            continue;
        }
        std::snprintf(line, sizeof(line), "[Slot%d]\nPlaythrough=%u\nKnown=%d\nBosses=%u\nClassics=%u\nOwed=%d\n", number,
                      static_cast<unsigned>(r.playthrough), r.known, r.bosses, r.classics, r.owed);
        text += line;
        for (int i = 0; i < COUNT; ++i) {
            std::snprintf(line, sizeof(line), "%s=%.2f\n", KEYS[i], r.values[i]);
            text += line;
        }
        for (const auto &[key, told] : r.awards) {
            text += "Award." + key + "=" + std::to_string(told) + "\n";
        }
    }
    write_later({}, text);
}

void log_line(const char *format, ...)
{
    if (!g_log) {
        return;
    }
    char text[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char line[600];
    std::snprintf(line, sizeof(line), "%02d:%02d:%02d awards: %s\n", t.wHour, t.wMinute, t.wSecond, text);
    write_later(line, {});
}

// g_mission_status, set by the scripts of story, city events and races: 7 = running, 2 = done, 3 = failed
static void watch_mission()
{
    static int s_status = 0;
    const auto *value = mem<uint32_t>(0x00965EF0) != 0 ? reinterpret_cast<const float *(__cdecl *)(int)>(0x0058F470)(0x84) : nullptr;
    const int status = value != nullptr && *value > -1 && *value < 100 ? static_cast<int>(*value + 0.5f) : 0;
    if (status == 3 && s_status == 7) {
        add(FAILED);
        log_line("mission failed");
    }
    s_status = status;
}

bool advance(float dt, bool playing, bool &first)
{
    first = false;
    const auto manager = save_manager();
    if (!g_installed || arena::is_session() || manager == 0 || hero() == 0 || g_next_check == 0 || g_loaded ||
        mem<bool>(manager + 0x4C2) || static_cast<int>(GetTickCount() - g_next_check) < 0) {
        g_m.hero = 0;
        return false;
    }

    watch_mission();
    static bool s_played = false;
    g_since_save += static_cast<double>(dt);
    if (g_since_save > 60 || (s_played && !playing && g_since_save > 10)) {
        save();
    }
    s_played = playing;
    if (!playing || photo_is_active()) {
        g_m.hero = 0;
        return false;
    }

    measure(dt);
    follow_chain(dt);
    static float s_second = 0;
    s_second += dt;
    if (s_second < 1) {
        return false;
    }
    s_second = 0;
    first = read_counters();
    return true;
}

void crime_won(int kind, bool villain, bool spree, int streak)
{
    if (!g_installed || arena::is_session()) {
        return;
    }
    constexpr id KINDS[] = {FIGHTS, ROBBERIES, CAR_CHASES, FOOT_CHASES, RESCUES};
    if (kind >= 0 && kind < static_cast<int>(std::size(KINDS))) {
        add(KINDS[kind]);
    }
    add(VILLAINS, villain ? 1 : 0);
    add(SPREES, spree ? 1 : 0);
    add(HARD_CRIMES, difficulty::level() == difficulty::ULTIMATE ? 1 : 0);
    raise(STREAK, streak);
    save();
}

void arena_waves(int level, int waves, int kills, int combo, double seconds)
{
    if (!g_installed || level < 0 || level > 3) {
        return;
    }
    raise(static_cast<id>(WAVES_NORMAL + level), waves);
    add(ARENA_ENEMIES, kills);
    raise(ARENA_COMBO, combo);
    add(TIME_ARENA, seconds);
    awards::check(false);
    save();
}

void arena_boss(int fight, double seconds)
{
    if (!g_installed || fight < 0 || fight > 31) {
        return;
    }
    auto &r = record();
    r.bosses |= 1u << fight;
    r.values[ARENA_BOSSES] = __builtin_popcount(r.bosses & 0x7FF);
    add(ARENA_WINS);
    add(TIME_ARENA, seconds);
    awards::check(false);
    save();
}

void arena_rush(int bosses)
{
    if (g_installed) {
        raise(ARENA_RUSH, bosses);
        awards::check(false);
        save();
    }
}

void photo_taken()
{
    if (g_installed && !arena::is_session()) {
        add(PHOTOS);
        save();
    }
}

bool is_symbiote()
{
    const auto h = hero();
    const auto controller = h != 0 ? mem<uint32_t>(h + 0x8C) : 0;
    return g_installed && controller != 0 && mem<int>(controller + 0x420) == 2;
}

void feeding()
{
    static DWORD s_last = 0;
    const auto now = GetTickCount();
    if (now - s_last > 1000 && !arena::is_session()) {
        add(VICTIMS);
    }
    s_last = now;
}

void on_level_unload()
{
    if (!g_installed) {
        return;
    }
    save();
    g_records.erase(UNSAVED);
    g_slot = UNSAVED;
    g_loaded = g_saved = false;
    g_next_check = 0;
    g_last_gang = -1;
    g_m = {};
}

bool patch()
{
    g_log = modern_ini::get_int("Awards", "Log", 0) != 0;
    g_classic_flags = modern_ini::get_int("Awards", "ClassicFlags", 1) != 0;

    // The same calls as in suits.cpp, whose functions stay in the chain
    constexpr uint32_t UPDATE = 0x005E1B32;
    constexpr uint32_t AFTER_LOAD = 0x0057F51C;
    constexpr uint32_t AFTER_SAVE = 0x0057D56F;
    if (call_target(UPDATE) == 0 || call_target(AFTER_LOAD) == 0 || call_target(AFTER_SAVE) == 0) {
        g_log = true;
        log_line("unexpected bytes, not installed");
        return false;
    }
    load_file();
    g_update = reinterpret_cast<method_t>(call_target(UPDATE));
    REDIRECT(UPDATE, update);
    g_after_load = reinterpret_cast<method_t>(call_target(AFTER_LOAD));
    REDIRECT(AFTER_LOAD, after_load);
    g_after_save = reinterpret_cast<method_t>(call_target(AFTER_SAVE));
    REDIRECT(AFTER_SAVE, after_save);
    g_installed = true;
    return true;
}

}  // namespace stats
