#include "custom_jobs.h"

#include "arena.h"
#include "city_people.h"
#include "controller_ini.h"
#include "crimes.h"
#include "daytime.h"
#include "dialog.h"
#include "focus.h"
#include "hud.h"
#include "job_file.h"
#include "job_tools.h"
#include "language.h"
#include "photo.h"
#include "rewards.h"
#include "side_jobs.h"
#include "side_jobs_texts.h"
#include "suits.h"
#include "travel.h"
#include "ui_canvas.h"

#include "../modapi/mod_events.h"
#include "../modapi/mod_loader.h"
#include "../modapi/playthrough_records.h"
#include "../string_hash.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Course of a job: close to its start the packs it needs are loaded and the person who gives it appears; the player talks to him
// and accepts, does the steps one after the other, gets the tokens, and everything is taken away again as soon as nobody looks.
// All of that happens in mission_manager::frame_advance, as in side_jobs.cpp.

namespace {

using namespace job_tools;
using job_file::kind;

constexpr const char *SECTION = "CustomJobs";
constexpr const char *STATS_FILE = "usm_custom_jobs.ini";
constexpr size_t MOST_JOBS = 200;
constexpr float APPEAR = 90;         // the giver is there within this distance ...
constexpr float DISAPPEAR = 130;     // ... and until this one
constexpr float TALK_DISTANCE = 4.5f;
constexpr float FIGHT_DISTANCE = 60;  // the enemies are there within this distance
constexpr float SHOW_DISTANCE = 150;  // people and things of a step

struct {
    bool enabled = true;
    bool log = false;
    bool edit = false;
    int place_key = 0;
    talk_keys talk;
} g_cfg;

[[gnu::format(printf, 1, 2)]] void always_log(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    write_log(SECTION, format, args);
    va_end(args);
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (g_cfg.log) {
        va_list args;
        va_start(args, format);
        write_log(SECTION, format, args);
        va_end(args);
    }
}

// Message for the author of a job, at the top of the screen
struct {
    std::string text;
    float left = 0;
} g_notice;

void notice(const std::string &text, float seconds)
{
    g_notice.text = text.size() > 84 ? text.substr(0, 81) + "..." : text;
    g_notice.left = seconds;
}

// ---------------------------------------------------------------------------------------------
// People, things and enemies the files can name

constexpr int FIGURE_OF[] = {MAN, WOMAN, BUSINESSMAN, JOGGER, OWNER, VENDER, STUDENT_M, WORKER, CHILD};
constexpr int PROP_OF[] = {BRIEFCASE, SHOPPING, PURSE, MONEYBAG, BALLOON_RED, BALLOON_SPIDEY};
static_assert(std::size(FIGURE_OF) == job_file::PEOPLE.size() && std::size(PROP_OF) == job_file::ITEMS.size());

// The gangs of the city. One pack for each kind, or one for the whole gang, which is smaller from three kinds on
struct enemy_kind {
    const char *pack;
    const char *entity;
};
constexpr int PER_GANG = 5;
constexpr const char *GANG_PACKS[] = {"city_srk_gang", "city_skinhead_gang", "city_merc_gang", "city_ftb_gang"};
constexpr enemy_kind ENEMY[] = {
    {"city_srk_thug", "GANG_SRK_BASE"},       {"city_srk_thug_two", "Gang_SRK_base_gunner"},
    {"city_srk_lt", "Gang_SRK_LT"},           {"city_srk_lt_two", "Gang_SRK_LT_gunner"},
    {"city_srk_boss", "Gang_SRK_boss"},
    {"city_skinhead_thug", "GANG_SKIN_BASE"}, {"city_skinhead_thug_two", "Gang_Skin_base_gunner"},
    {"city_skinhead_lt", "GANG_SKIN_LT"},     {"city_skinhead_lt_two", "GANG_SKIN_LT_GUNNER"},
    {"city_skinhead_boss", "gang_skin_boss"},
    {"city_merc_thug", "GANG_MERCS_BASE"},    {"city_merc_thug_two", "Gang_Mercs_base_gunner"},
    {"city_merc_lt", "Gang_Mercs_LT"},        {"city_merc_lt_two", "Gang_Mercs_LT_gunner"},
    {"city_merc_boss", "Gang_Mercs_boss"},
    {"city_ftb_thug", "GANG_FTB_BASE"},       {"city_ftb_thug_two", "Gang_FTB_base_gunner"},
    {"city_ftb_lt", "Gang_FTB_LT"},           {"city_ftb_lt_two", "Gang_FTB_Lt_gunner"},
    {"city_ftb_boss", "Gang_FTB_boss"},
};
static_assert(std::size(ENEMY) == job_file::ENEMIES.size() && std::size(GANG_PACKS) * PER_GANG == std::size(ENEMY));

// ---------------------------------------------------------------------------------------------
// The files

struct job_t : job_file::job {
    float pause = 0;  // seconds until it is offered again
};
std::vector<job_t> g_jobs;
bool g_loaded = false;
uint64_t g_stamp = 0;  // of all files, only with Edit=1

uint64_t mix(uint64_t sum, uint64_t value)
{
    return (sum ^ value) * 0x100000001B3ull;
}

// Folders with a job.ini, in the order in which they count
template <typename F>
void each_job_file(F function)
{
    for (const auto &root : mod_loader::folders("jobs")) {
        WIN32_FIND_DATAA found;
        const HANDLE search = FindFirstFileA((root + "*").c_str(), &found);
        if (search == INVALID_HANDLE_VALUE) {
            continue;
        }
        do {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || found.cFileName[0] == '.') {
                continue;
            }
            const std::string path = root + found.cFileName + "\\job.ini";
            WIN32_FILE_ATTRIBUTE_DATA data;
            if (GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data) != 0) {
                function(std::string{found.cFileName}, path, data);
            }
        } while (FindNextFileA(search, &found) != 0);
        FindClose(search);
    }
}

uint64_t stamp_of_files()
{
    uint64_t sum = 0xCBF29CE484222325ull;
    each_job_file([&](const std::string &id, const std::string &, const WIN32_FILE_ATTRIBUTE_DATA &data) {
        for (const char c : id) {
            sum = mix(sum, static_cast<unsigned char>(c));
        }
        sum = mix(mix(mix(sum, data.ftLastWriteTime.dwLowDateTime), data.ftLastWriteTime.dwHighDateTime), data.nFileSizeLow);
    });
    return sum;
}

void load_jobs()
{
    std::map<std::string, float> pauses;
    for (const auto &j : g_jobs) {
        pauses[j.id] = j.pause;
    }
    g_jobs.clear();
    int bad = 0;
    std::string first_fault;
    const auto refuse = [&](const std::string &id, const std::string &why) {
        always_log("%s/job.ini %s", id.substr(0, 60).c_str(), why.c_str());
        if (bad++ == 0) {
            first_fault = id.substr(0, 24) + "/job.ini " + why;
        }
    };
    each_job_file([&](const std::string &name, const std::string &path, const WIN32_FILE_ATTRIBUTE_DATA &data) {
        std::string id = name;
        for (auto &c : id) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (!job_file::is_id(id)) {
            refuse(name, "is left out: the folder name may only have a-z, 0-9 and _, at most 24 of them");
            return;
        }
        if (std::any_of(g_jobs.begin(), g_jobs.end(), [&](const job_t &j) { return j.id == id; })) {
            log_line("%s is there twice, %s is left out", id.c_str(), path.c_str());
            return;
        }
        if (g_jobs.size() >= MOST_JOBS) {
            refuse(id, "is left out: too many jobs");
            return;
        }
        if (data.nFileSizeHigh != 0 || data.nFileSizeLow > job_file::MOST_FILE) {
            refuse(id, "is larger than 64 KB");
            return;
        }
        std::string text(data.nFileSizeLow + 1, '\0');
        FILE *file = std::fopen(path.c_str(), "rb");
        if (file == nullptr) {
            refuse(id, "cannot be opened");
            return;
        }
        text.resize(std::fread(text.data(), 1, text.size(), file));
        std::fclose(file);
        job_t job;
        if (const auto fault = job_file::read(text, job); !fault.empty()) {
            refuse(id, fault);
            return;
        }
        job.id = id;
        job.pause = pauses.count(id) != 0 && !g_cfg.edit ? pauses[id] : 0;
        g_jobs.push_back(std::move(job));
    });
    if (!g_jobs.empty() || bad > 0) {
        always_log("%d jobs, %d files with faults", static_cast<int>(g_jobs.size()), bad);
    }
    if (g_cfg.edit) {
        notice(bad > 0 ? first_fault : "Custom jobs: " + std::to_string(g_jobs.size()) + " loaded", bad > 0 ? 12.0f : 5.0f);
    }
}

// ---------------------------------------------------------------------------------------------
// Counters of each savegame slot

struct stats_t {
    uint32_t playthrough = 0;  // see playthrough_records.h
    std::map<std::string, int> done;
};
constexpr int UNSAVED = -1;
stats_t g_stats;                   // of the running game
std::map<int, stats_t> g_records;  // savegame slot -> numbers
int g_slot = UNSAVED;              // new game: nothing is written before it is saved

int times_done(const job_t &j)
{
    const auto it = g_stats.done.find(j.id);
    return it != g_stats.done.end() ? it->second : 0;
}

void load_stats()
{
    // Read by hand: GetPrivateProfileSection does not exist in the translated game and would end it
    FILE *file = std::fopen((modern_ini::exe_dir() + STATS_FILE).c_str(), "rb");
    if (file == nullptr) {
        return;
    }
    stats_t *record = nullptr;
    char text[128];
    while (std::fgets(text, sizeof(text), file) != nullptr) {
        std::string line = text;
        line.erase(line.find_last_not_of(" \t\r\n") + 1);
        const auto equals = line.find('=');
        const int value = equals != std::string::npos ? std::atoi(line.c_str() + equals + 1) : 0;
        int slot = 0;
        if (!line.empty() && line[0] == '[') {
            record = std::sscanf(line.c_str(), "[Slot%d]", &slot) == 1 && playthrough_records::is_key(slot) ? &g_records[slot] : nullptr;
        } else if (record != nullptr && line.rfind("Playthrough=", 0) == 0) {
            record->playthrough = static_cast<uint32_t>(std::max(value, 0));
        } else if (record != nullptr && line.rfind("Job.", 0) == 0 && equals != std::string::npos) {
            const auto id = line.substr(4, equals - 4);
            if (job_file::is_id(id) && value > 0) {
                record->done[id] = std::min(value, 1000000);
            }
        }
    }
    std::fclose(file);
}

void write_stats()
{
    std::string text = "; Custom jobs done so far (usm_modern.ini, [CustomJobs]) of each savegame slot. Deleting this file only resets these counters.\n";
    for (const auto &[slot, s] : g_records) {
        text += "[Slot" + std::to_string(slot) + "]\nPlaythrough=" + std::to_string(s.playthrough) + "\n";
        for (const auto &[id, count] : s.done) {
            text += "Job." + id + "=" + std::to_string(count) + "\n";
        }
    }
    replace_file(STATS_FILE, std::move(text));
}

void save_stats()
{
    if (g_slot != UNSAVED) {
        g_records[g_slot].done = g_stats.done;
        write_stats();
    }
}

void on_savegame_loaded(void *, const void *data)
{
    const auto &save = *static_cast<const usm_event_save *>(data);
    playthrough_records::take(g_records, save.slot, save.playthrough, mod_events::first_playthrough_of(save.slot));
    g_slot = save.slot;
    g_stats = g_records[g_slot];
}

void on_savegame_written(void *, const void *data)
{
    const auto &save = *static_cast<const usm_event_save *>(data);
    if (g_stats.done.empty() && g_records.count(save.slot) == 0) {
        g_slot = save.slot;
        g_records[g_slot].playthrough = save.playthrough;
        return;  // no file for players without custom jobs
    }
    g_slot = save.slot;
    playthrough_records::put(g_records, g_slot, stats_t{g_stats}, save.playthrough, mod_events::first_playthrough_of(g_slot));
    write_stats();
}

void on_main_menu(void *, const void *)
{
    g_slot = UNSAVED;
    g_stats = {};
}

// ---------------------------------------------------------------------------------------------
// The job

enum class phase { idle, loading, placing, waiting, talking, running, thanks, leaving };
constexpr const char *PHASES[] = {"idle", "loading", "placing", "waiting", "talking", "running", "thanks", "leaving"};

struct enemy_t {
    uint32_t handle = 0;
    float down = 0;       // seconds without health
    bool beaten = false;
    float age = 0;        // seconds since then
};

struct run_t {
    phase now = phase::idle;
    float in_phase = 0;
    job_file::job job;     // a copy: the files may be read again
    vec3 start;            // ground
    actor_t giver;
    actor_t receiver;
    size_t step = 0;
    float in_step = 0;
    float limit = 0;       // seconds of the step, 0 = none
    float left = 0;
    float allowed = 0;     // metres from the target
    float far_away = 0;
    size_t mark = 0;       // race
    std::vector<uint32_t> things;  // collect
    std::vector<bool> taken;
    uint32_t carried = 0;
    float stay = 0;        // wait
    std::vector<enemy_t> enemies;
    size_t wave = 0;
    size_t sent = 0;       // of this wave
    float pause = 0;       // until the next wave
    bool won = false;
};
run_t g_run;
packs_t g_packs;
bool g_evict = false;      // a mission wants to start
bool g_hints_blocked = false;
float g_quiet = 0;         // seconds in which nothing may appear

vec3 g_hero, g_before;
bool g_hero_known = false;
banner_t g_banner;
button_t g_talk, g_place;

vec3 to_vec(job_file::point p) { return {p.x, p.y, p.z}; }

const job_file::step &now_step() { return g_run.job.steps[g_run.step]; }

const figure_kind &figure(int person) { return FIGURES[FIGURE_OF[person]]; }
const prop_kind &thing(int item) { return PROPS[PROP_OF[item]]; }

constexpr auto TOO_FAR = words<"You went too far away", "Tu t'es trop éloigné", "Du hast dich zu weit entfernt", "Te has alejado demasiado", "Ti sei allontanato troppo">;
constexpr auto COME_BACK = words<"COME BACK! %d", "REVIENS ! %d", "KOMM ZURÜCK! %d", "¡VUELVE! %d", "TORNA INDIETRO! %d">;
constexpr auto TIME_IS_UP = words<"The time is up", "Le temps est écoulé", "Die Zeit ist um", "Se acabó el tiempo", "Tempo scaduto">;
constexpr auto KNOCKED_OUT = words<"You were knocked out", "Tu as été mis K.O.", "Du wurdest besiegt", "Te han dejado K.O.", "Sei stato messo K.O.">;
constexpr auto CANCELLED = words<"The job was cancelled", "La mission a été annulée", "Der Auftrag wurde abgebrochen", "El encargo se ha cancelado", "Il lavoretto è stato annullato">;
constexpr auto THUGS_LEFT = words<"Enemies left: %d", "Ennemis restants : %d", "Gegner übrig: %d", "Enemigos restantes: %d", "Nemici rimasti: %d">;
constexpr auto WAVE = words<"Wave %d of %d", "Vague %d sur %d", "Welle %d von %d", "Oleada %d de %d", "Ondata %d di %d">;
constexpr language::phrase TASKS[] = {
    words<"GO THERE", "VAS-Y", "GEH DORTHIN", "VE ALLÍ", "VAI LÌ">,
    words<"FOLLOW THE RINGS", "SUIS LES ANNEAUX", "FOLGE DEN RINGEN", "SIGUE LOS ANILLOS", "SEGUI GLI ANELLI">,
    words<"COLLECT EVERYTHING", "RAMASSE TOUT", "SAMMLE ALLES EIN", "RECÓGELO TODO", "RACCOGLI TUTTO">,
    words<"BEAT THEM", "BATS-LES", "BESIEGE SIE", "DERRÓTALOS", "SCONFIGGILI">,
    words<"DELIVER IT", "LIVRE-LE", "LIEFERE ES AB", "ENTRÉGALO", "CONSEGNALO">,
    words<"STAY THERE", "RESTE LÀ", "BLEIB DORT", "QUÉDATE ALLÍ", "RESTA LÌ">};

void go(phase next)
{
    log_line("%s: %s -> %s", g_run.job.id.c_str(), PHASES[static_cast<int>(g_run.now)], PHASES[static_cast<int>(next)]);
    g_run.now = next;
    g_run.in_phase = 0;
}

void banner(bool good, const char *title, const std::string &text)
{
    g_banner = {};
    std::snprintf(g_banner.title, sizeof(g_banner.title), "%s", title);
    std::snprintf(g_banner.text, sizeof(g_banner.text), "%s", text.c_str());
    g_banner.good = good;
    g_banner.left = std::clamp(3.5f + static_cast<float>(text.size()) * 0.045f, 5.0f, 12.0f);
}

bool is_running()
{
    return g_run.now == phase::running;
}

void remove_all()
{
    auto &r = g_run;
    remove(r.carried);
    for (auto &t : r.things) {
        remove(t);
    }
    for (auto &e : r.enemies) {
        remove(e.handle);
    }
    r.enemies.clear();
    remove(r.giver.handle);
    remove(r.receiver.handle);
}

job_t *find_job(const std::string &id)
{
    const auto it = std::find_if(g_jobs.begin(), g_jobs.end(), [&](const job_t &j) { return j.id == id; });
    return it != g_jobs.end() ? &*it : nullptr;
}

// Everything goes away: something else is more important. The player is told when he had accepted the job
void cancel(const char *why, const char *shown, float pause = 3)
{
    if (g_run.now == phase::idle || g_run.now == phase::leaving) {
        return;
    }
    log_line("%s cancelled: %s", g_run.job.id.c_str(), why);
    if (is_running()) {
        banner(false, side_jobs_texts::JOB_LOST.get(), shown);
    }
    remove_all();
    go(phase::leaving);
    if (auto *j = find_job(g_run.job.id)) {
        j->pause = std::max(j->pause, pause);  // not again at once
    }
}

bool is_open(const job_t &j)
{
    if (j.pause > 0 || (!j.any_hero && suits::playing() != suits::SPIDER) || (!j.repeat && times_done(j) > 0)) {
        return false;
    }
    const float hour = daytime::now().hour;
    const bool day = hour >= 6 && hour < 19;
    return j.when == job_file::day::any || day == (j.when == job_file::day::day);
}

void add_pack(const char *name)
{
    if (std::none_of(g_packs.begin(), g_packs.end(), [name](const pack_t &p) { return p.name == name; })) {
        g_packs.push_back({name});
    }
}

const char *pack_of_enemy(int enemy)
{
    const auto *gang = GANG_PACKS[enemy / PER_GANG];
    const bool whole = std::any_of(g_packs.begin(), g_packs.end(), [gang](const pack_t &p) { return p.name == gang; });
    return whole ? gang : ENEMY[enemy].pack;
}

void begin(const job_t &job)
{
    g_run = {};
    g_run.job = job;
    g_packs.clear();
    if (job.giver != job_file::NOBODY) {
        add_pack(figure(job.giver).pack);
    }
    unsigned used[std::size(GANG_PACKS)]{};
    for (const auto &s : job.steps) {
        if (s.type == kind::collect || s.type == kind::deliver) {
            add_pack(thing(s.item).pack);
        }
        if (s.type == kind::deliver && s.receiver != job_file::NOBODY) {
            add_pack(figure(s.receiver).pack);
        }
        for (const auto &wave : s.waves) {
            for (const int e : wave) {
                used[e / PER_GANG] |= 1u << (e % PER_GANG);
            }
        }
    }
    for (int g = 0; g < static_cast<int>(std::size(GANG_PACKS)); ++g) {
        if (__builtin_popcount(used[g]) >= 3) {
            add_pack(GANG_PACKS[g]);
            continue;
        }
        for (int i = 0; i < PER_GANG; ++i) {
            if ((used[g] >> i & 1) != 0) {
                add_pack(ENEMY[g * PER_GANG + i].pack);
            }
        }
    }
    go(phase::loading);
}

// The ground at a place of the file. false = nothing there, then the place itself counts
bool ground_at(vec3 place, vec3 &ground)
{
    hit_t hit;
    const bool found = ray_down(place + vec3{0, 1.5f, 0}, 5, hit);
    ground = found ? hit.point : place;
    return found;
}

vec3 middle_of_hero() { return g_hero - vec3{0, 1, 0}; }

float distance_to_line(vec3 point, vec3 from, vec3 to)
{
    const auto step = to - from;
    const float size = dot(step, step);
    const float part = size > 0 ? std::clamp(dot(point - from, step) / size, 0.0f, 1.0f) : 0;
    return length(point - from - step * part);
}

// What the player has to reach now
vec3 target()
{
    const auto &r = g_run;
    const auto &s = now_step();
    if (s.type == kind::race) {
        return to_vec(s.points[std::min(r.mark, s.points.size() - 1)]);
    }
    if (s.type == kind::collect) {
        float nearest = 1e9f;
        vec3 at = to_vec(s.points[0]);
        for (size_t i = 0; i < s.points.size(); ++i) {
            const auto p = to_vec(s.points[i]);
            if (const float d = length(p - g_hero); !r.taken[i] && d < nearest) {
                nearest = d;
                at = p;
            }
        }
        return at;
    }
    return to_vec(s.points[0]);
}

void allow_way()
{
    // The way to the target and as much again, so that nobody has to take the shortest one
    g_run.allowed = std::max(length(target() - g_hero) * 1.5f + 150, 300.0f);
    g_run.far_away = 0;
}

void begin_step(size_t number)
{
    auto &r = g_run;
    r.step = number;
    r.in_step = 0;
    const auto &s = now_step();
    r.limit = r.left = s.type == kind::wait ? 0 : s.seconds;
    r.mark = 0;
    r.stay = s.type == kind::wait ? s.seconds : 0;
    r.wave = r.sent = 0;
    r.pause = 0;
    r.things.assign(s.type == kind::collect ? s.points.size() : 0, 0);
    r.taken.assign(r.things.size(), false);
    if (s.type == kind::deliver) {
        const auto &t = thing(s.item);
        r.carried = create(t.pack, t.entity, g_hero);
        if (r.carried != 0 && hero() != 0) {
            const bool balloon = PROP_OF[s.item] == BALLOON_RED || PROP_OF[s.item] == BALLOON_SPIDEY;
            script_call{}.entity(r.carried).entity(mem<uint32_t>(hero() + 0x1C)).run(SET_PARENT);
            script_call{}.entity(r.carried).vector(balloon ? vec3{0, 1.0f, -0.35f} : vec3{0, 0.35f, -0.28f}).run(SET_POSITION);
        }
    }
    allow_way();
    const auto to = target();
    log_line("%s: step %d of %d, target %.0f %.0f %.0f, limit %.0f s", r.job.id.c_str(), static_cast<int>(number) + 1, static_cast<int>(r.job.steps.size()),
             precise(to.x), precise(to.y), precise(to.z), precise(r.limit));
    for (size_t i = 0; g_cfg.edit && i < s.points.size(); ++i) {
        // For the author: does the place lie on something?
        const auto at = to_vec(s.points[i]);
        hit_t hit;
        if (!is_usable(at + vec3{0, 1, 0})) {
            log_line("point %d: not loaded yet or not in the open", static_cast<int>(i) + 1);
        } else if (ray_down(at + vec3{0, 1.5f, 0}, 300, hit)) {
            log_line("point %d: %.1f %.1f %.1f, ground at %.1f", static_cast<int>(i) + 1, precise(at.x), precise(at.y), precise(at.z), precise(hit.point.y));
        } else {
            log_line("point %d: nothing below", static_cast<int>(i) + 1);
        }
    }
}

int reward_of(const job_file::job &j, int done_before)
{
    // The first time everything, afterwards always a third: a job stays worth doing, but nobody gets rich by one
    return done_before == 0 ? j.tokens : (j.tokens + 2) / 3;
}

void end(bool won, const std::string &text)
{
    using namespace side_jobs_texts;
    auto &r = g_run;
    r.won = won;
    int tokens = 0;
    if (won) {
        auto &count = g_stats.done[r.job.id];
        tokens = suits::job_done(reward_of(r.job, count));
        if (count == 0) {
            rewards::side_job_done();
        }
        ++count;
        save_stats();
        banner(true, JOB_DONE.get(), text);
        g_banner.tokens = tokens;
        say_group(r.receiver.exists() ? r.receiver : r.giver, "PN12_CIVTHANKS");
        play(r.giver, "cheer", false);
    } else {
        banner(false, JOB_LOST.get(), text);
        play(r.giver, "worry", false);
    }
    remove(r.carried);
    for (auto &t : r.things) {
        remove(t);
    }
    if (auto *j = find_job(r.job.id)) {
        j->pause = g_cfg.edit ? 8.0f : (won ? 180.0f : 30.0f);
    }
    log_line("%s: %s in step %d, %d tokens", r.job.id.c_str(), won ? "done" : "failed", static_cast<int>(r.step) + 1, tokens);
    go(phase::thanks);
}

std::string failed_text(const char *standard)
{
    return g_run.job.failed.empty() ? standard : g_run.job.failed;
}

void step_done()
{
    auto &r = g_run;
    remove(r.carried);
    if (r.step + 1 < r.job.steps.size()) {
        begin_step(r.step + 1);
    } else {
        end(true, r.job.done);
    }
}

// --- Fights

constexpr uint32_t IS_SUBDUED = 0x004C8B90;  // no health and in webs: the game takes him for beaten, he stays on the ground
constexpr uint32_t ADD_WEB = 0x004C8AF0;

uint32_t damage_of(uint32_t entity)
{
    const auto call = [entity](uint32_t offset) { return tcall<uint32_t>(mem<uint32_t>(mem<uint32_t>(entity) + offset), entity); };
    return entity != 0 && (call(0x114) & 0xFF) != 0 ? call(0x118) : 0;
}

bool send_enemy(int type, vec3 place, float radius)
{
    // Somewhere around the place, on the same ground and not behind a wall
    vec3 at;
    ground_at(place, at);
    const auto middle = at;
    for (int i = 0; i < 12; ++i) {
        const float angle = between(0, 2 * PI), d = between(1.2f, radius);
        const vec3 to = middle + vec3{std::cos(angle) * d, 0, std::sin(angle) * d};
        hit_t hit;
        const bool room = std::none_of(g_run.enemies.begin(), g_run.enemies.end(), [to](const enemy_t &e) {
            const auto entity = find(e.handle);
            return entity != 0 && flat(position_of(entity) - to) < 1.0f;
        });
        if (room && is_free_between(middle + vec3{0, 1.2f, 0}, to + vec3{0, 1.2f, 0}) && ray_down(to + vec3{0, 1.5f, 0}, 3, hit) &&
            std::abs(hit.point.y - middle.y) < 0.8f && hit.normal.y > 0.8f) {
            at = hit.point;
            break;
        }
    }
    enemy_t e;
    e.handle = create(pack_of_enemy(type), ENEMY[type].entity, at + vec3{0, 1.1f, 0});
    if (e.handle == 0) {
        return false;
    }
    // As the scripts of the gang fights set them up
    auto way = g_hero - at;
    way.y = 0;
    if (const float size = length(way); size > 0.5f) {
        script_call{}.entity(e.handle).vector(way * (1 / size)).run(SET_XZ_FACING);
    }
    for (const char *ability : {"uni_sol_steal_car", "uni_sol_take_hostage"}) {
        script_call{}.entity(e.handle).text(ability).number(1).run(INHIBIT_ABILITY);
    }
    for (const char *fear : {"fleeing_enabled", "cowering_enabled"}) {
        script_call{}.entity(e.handle).text("std_fear_inode").text(fear).number(0).run(SET_PARAM_INT);
    }
    g_run.enemies.push_back(e);
    return true;
}

int enemies_left()
{
    return static_cast<int>(std::count_if(g_run.enemies.begin(), g_run.enemies.end(), [](const enemy_t &e) { return !e.beaten; }));
}

// Who is beaten, and away with those who lie around for long
void look_after_enemies(float dt, vec3 place)
{
    for (auto &e : g_run.enemies) {
        const auto entity = find(e.handle);
        if (entity == 0) {
            e.beaten = true;
            e.handle = 0;
            continue;
        }
        const auto at = position_of(entity);
        if (!e.beaten) {
            const auto damage = damage_of(entity);
            const bool down = damage != 0 && !(mem<float>(damage + 0x1FC) > 0);
            e.down = down ? e.down + dt : 0;
            if (damage != 0 && (tcall<uint32_t>(IS_SUBDUED, damage) & 0xFF) != 0) {
                e.beaten = true;
            } else if (e.down > 1) {
                // Without webs he would get up again after some seconds. A trace is enough and cannot be seen (finisher.cpp)
                tcall<void>(ADD_WEB, damage, hero(), 0.01f);
                e.beaten = true;
            } else if (flat(at - place) > 120 || at.y < place.y - 60) {
                log_line("an enemy got lost at %.0f %.0f %.0f", precise(at.x), precise(at.y), precise(at.z));
                e.beaten = true;
                remove(e.handle);
            }
            if (e.beaten) {
                log_line("enemy beaten, %d left", enemies_left());
            }
            continue;
        }
        e.age += dt;
        const float d = length(at - g_hero);
        if (e.age > 40 || (e.age > 5 && d > 10 && !in_picture(at)) || d > 90) {
            remove(e.handle);
        }
    }
    std::erase_if(g_run.enemies, [](const enemy_t &e) { return e.beaten && e.handle == 0; });
}

void run_fight(float dt)
{
    auto &r = g_run;
    const auto &s = now_step();
    const auto place = to_vec(s.points[0]);
    const auto &wave = s.waves[r.wave];
    if (r.sent < wave.size()) {
        r.pause -= dt;
        if (r.pause > 0 || flat(place - g_hero) > FIGHT_DISTANCE || std::abs(place.y - g_hero.y) > FIGHT_DISTANCE || !is_usable(place + vec3{0, 1, 0})) {
            return;
        }
        if (!send_enemy(wave[r.sent], place, s.radius)) {
            cancel("enemy cannot be created", CANCELLED.get());
            return;
        }
        ++r.sent;
        r.pause = 0.12f;  // one after the other, a figure costs some time
        return;
    }
    if (enemies_left() > 0) {
        return;
    }
    log_line("%s: wave %d of %d beaten", r.job.id.c_str(), static_cast<int>(r.wave) + 1, static_cast<int>(s.waves.size()));
    if (r.wave + 1 < s.waves.size()) {
        ++r.wave;
        r.sent = 0;
        r.pause = 2;
    } else {
        step_done();
    }
}

// --- The other steps

void run_collect()
{
    auto &r = g_run;
    const auto &s = now_step();
    const auto &t = thing(s.item);
    for (size_t i = 0; i < r.things.size(); ++i) {
        if (r.taken[i]) {
            continue;
        }
        const auto place = to_vec(s.points[i]);
        const float d = length(place - middle_of_hero());
        if (std::min(d, distance_to_line(place, g_before - vec3{0, 1, 0}, middle_of_hero())) < s.radius) {
            r.taken[i] = true;
            remove(r.things[i]);
            log_line("%s: thing %d taken", r.job.id.c_str(), static_cast<int>(i) + 1);
            allow_way();
        } else if (r.things[i] == 0 && d < SHOW_DISTANCE && is_usable(place + vec3{0, 1, 0})) {
            vec3 ground;
            ground_at(place, ground);
            r.things[i] = create(t.pack, t.entity, ground + vec3{0, t.lift, 0});
        } else if (r.things[i] != 0 && (d > SHOW_DISTANCE + 40 || find(r.things[i]) == 0)) {
            remove(r.things[i]);
        }
    }
    if (std::all_of(r.taken.begin(), r.taken.end(), [](bool b) { return b; })) {
        step_done();
    }
}

void run_deliver()
{
    auto &r = g_run;
    const auto &s = now_step();
    const auto place = to_vec(s.points[0]);
    const float d = length(place - middle_of_hero());
    if (s.receiver != job_file::NOBODY) {
        if (r.receiver.exists() && find(r.receiver.handle) == 0) {
            r.receiver = {};
        }
        if (!r.receiver.exists() && d < SHOW_DISTANCE && is_usable(place + vec3{0, 1, 0})) {
            vec3 ground;
            ground_at(place, ground);
            const auto way = g_hero - ground;
            if (!create(r.receiver, figure(s.receiver), ground, std::atan2(way.x, way.z))) {
                cancel("receiver cannot be created", CANCELLED.get());
                return;
            }
            play(r.receiver, "Wave1", true);
        }
        if (!r.receiver.exists()) {
            return;
        }
    }
    if (d < s.radius) {
        play(r.receiver, "Thanks", false);
        step_done();
    }
}

void run(float dt)
{
    auto &r = g_run;
    r.in_step += dt;
    const auto &s = now_step();
    if (r.limit > 0) {
        r.left -= dt;
        if (r.left <= 0) {
            end(false, failed_text(TIME_IS_UP.get()));
            return;
        }
    }
    r.far_away = length(target() - g_hero) > r.allowed ? r.far_away + dt : 0;
    if (r.far_away > 10) {
        end(false, TOO_FAR.get());
        return;
    }
    const float d = length(to_vec(s.points[0]) - middle_of_hero());
    switch (s.type) {
    case kind::go:
        if (d < s.radius) {
            step_done();
        }
        break;
    case kind::race: {
        const auto mark = target();
        if (distance_to_line(mark, g_before, g_hero) < s.radius) {
            ++r.mark;
            log_line("%s: mark %d of %d after %.1f s", r.job.id.c_str(), static_cast<int>(r.mark), static_cast<int>(s.points.size()), precise(r.in_step));
            if (r.mark >= s.points.size()) {
                step_done();
            } else {
                allow_way();
            }
        }
        break;
    }
    case kind::collect: run_collect(); break;
    case kind::fight: run_fight(dt); break;
    case kind::deliver: run_deliver(); break;
    case kind::wait:
        r.stay = d < s.radius ? r.stay - dt : s.seconds;
        if (r.stay <= 0) {
            step_done();
        }
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// Each picture

void look_at_hero()
{
    const auto h = hero();
    if (h == 0) {
        g_hero_known = false;
        return;
    }
    const auto now = position_of(h);
    g_before = g_hero_known ? g_hero : now;
    if (length(now - g_before) > 60) {
        g_before = now;
        if (is_running()) {
            cancel("player travelled", CANCELLED.get());
        }
    }
    g_hero = now;
    g_hero_known = true;
}

void note_place()
{
    hit_t hit;
    const bool ground = ray_down(g_hero + vec3{0, 0.3f, 0}, 5, hit);
    const auto at = ground ? hit.point : g_hero - vec3{0, 1, 0};
    char place[64];
    std::snprintf(place, sizeof(place), "%.1f %.1f %.1f", precise(at.x), precise(at.y), precise(at.z));
    const float hour = daytime::now().hour;
    char line[200];
    std::snprintf(line, sizeof(line), "%s ; %02d:%02d, %s, %s\n", place, static_cast<int>(hour), static_cast<int>(hour * 60) % 60, travel_area_near(at.x, at.z),
                  ground ? "on the ground" : "in the air");
    append_file("usm_places.txt", line);
    notice(std::string{"Place saved: "} + place + (ground ? "" : " (in the air)"), 3);
}

void face_hero(actor_t &a)
{
    if (const auto entity = find(a.handle); entity != 0) {
        const auto way = g_hero - position_of(entity);
        if (length(way) < 25 && flat(way) > 0.5f) {
            a.wanted_yaw = std::atan2(way.x, way.z);
        }
    }
}

bool is_gone(const actor_t &a)
{
    const auto entity = find(a.handle);
    if (entity == 0) {
        return true;
    }
    const auto at = position_of(entity);
    const float d = length(at - g_hero);
    return d > 80 || (d > 12 && !in_picture(at));
}

const job_t *nearest_job(float reach)
{
    const job_t *nearest = nullptr;
    for (const auto &j : g_jobs) {
        const float d = length(to_vec(j.start) - g_hero);
        if (d < reach && is_open(j)) {
            reach = d;
            nearest = &j;
        }
    }
    return nearest;
}

void read_files_again()
{
    static DWORD s_last = 0;
    const DWORD now = GetTickCount();
    if (!g_cfg.edit || is_running() || now - s_last < 1500) {
        return;
    }
    s_last = now;
    if (const auto stamp = stamp_of_files(); stamp != g_stamp) {
        g_stamp = stamp;
        load_jobs();
        cancel("the files have changed", "");
    }
}

void leave()
{
    crimes_set_hold(false);
    g_packs.clear();
    g_run = {};
    g_evict = false;
}

void advance(uint32_t missions)
{
    static DWORD s_last = GetTickCount();
    const DWORD ticks = GetTickCount();
    const float dt = std::min(static_cast<float>(ticks - s_last) * 0.001f, 0.1f);
    s_last = ticks;
    auto &r = g_run;
    g_banner.left -= dt;
    g_banner.age += dt;
    g_notice.left -= dt;
    g_quiet -= dt;
    r.in_phase += dt;

    if (!city_is_there() || arena::is_session()) {
        cancel("no city", CANCELLED.get());
        g_hero_known = false;
        g_quiet = 3;
    } else {
        if (!g_loaded) {
            g_loaded = true;
            g_stamp = g_cfg.edit ? stamp_of_files() : 0;
            load_jobs();
        }
        look_at_hero();
        read_files_again();
        for (auto &j : g_jobs) {
            j.pause -= dt;
        }
    }

    const bool front = is_foreground();
    const bool talk = g_talk.pressed(front && !focus::in_fight() && talk_is_down(g_cfg.talk));
    if (g_place.pressed(front && key_down(g_cfg.place_key)) && g_hero_known) {
        note_place();
    }

    const bool beaten = hud_hero_health() >= 0 && hud_hero_health() < 0.001f;
    const bool free = g_hero_known && is_free_roam(missions) && (r.job.any_hero || suits::playing() == suits::SPIDER);
    if (r.now != phase::idle && r.now != phase::leaving) {
        if (!free) {
            cancel("city is not free", CANCELLED.get());
        } else if (g_evict) {
            cancel("a mission starts", CANCELLED.get());
        } else if (beaten) {
            cancel("player is beaten", KNOCKED_OUT.get());
        }
    }
    if (r.now != phase::idle) {
        crimes_set_hold(true);
    }

    move(r.giver, dt);
    move(r.receiver, dt);
    if (!r.enemies.empty()) {
        look_after_enemies(dt, to_vec(r.job.steps[r.step].points[0]));
    }

    switch (r.now) {
    case phase::idle: {
        if (!free || beaten || g_evict || g_quiet > 0 || g_jobs.empty()) {
            g_evict = false;
            break;
        }
        const auto *job = nearest_job(APPEAR);
        if (job == nullptr || !side_jobs_idle() || !crimes_idle() || stack_is_busy() || travel_covered() || !is_usable(to_vec(job->start) + vec3{0, 1, 0})) {
            break;
        }
        begin(*job);
        break;
    }
    case phase::loading:
        switch (load_packs(g_packs)) {
        case pack_state::done: go(phase::placing); break;
        case pack_state::failed:
            // The packs of the game are there, so it is the room
            always_log("%s/job.ini needs more memory than there is at the moment (too many kinds of people, things and enemies)", r.job.id.c_str());
            cancel("packs", "", 60);
            break;
        case pack_state::working:
            if (r.in_phase > 20) {
                cancel("packs take too long", "", 60);
            }
            break;
        }
        break;
    case phase::placing: {
        const auto place = to_vec(r.job.start);
        if (!ground_at(place, r.start)) {
            always_log("%s/job.ini: no ground at 'start', the person stands in the air", r.job.id.c_str());
        }
        if (r.in_phase < 4 && length(place - g_hero) < 60 && in_picture(place + vec3{0, 1, 0}) && !g_cfg.edit) {
            break;  // not before the eyes of the player, unless he keeps looking
        }
        if (r.job.giver != job_file::NOBODY) {
            const auto way = g_hero - r.start;
            if (!create(r.giver, figure(r.job.giver), r.start, std::atan2(way.x, way.z))) {
                cancel("giver", "", 60);
                break;
            }
            play(r.giver, "Wave1", true);
        }
        go(phase::waiting);
        break;
    }
    case phase::waiting:
    case phase::talking: {
        if (r.job.giver != job_file::NOBODY && find(r.giver.handle) == 0) {
            cancel("giver is gone", "");
            break;
        }
        face_hero(r.giver);
        const float d = length(r.start - middle_of_hero());
        if (d > DISAPPEAR) {
            cancel("left alone", "");
        } else if (r.now == phase::waiting) {
            if (d < TALK_DISTANCE && talk) {
                play(r.giver, nullptr, true);
                go(phase::talking);
            }
        } else if (d > 8) {
            play(r.giver, "Wave1", true);
            go(phase::waiting);
        } else if (talk && r.in_phase > 0.4f) {
            go(phase::running);
            begin_step(0);
        }
        break;
    }
    case phase::running:
        run(dt);
        face_hero(r.giver);
        face_hero(r.receiver);
        break;
    case phase::thanks:
        // They stay until nobody looks. A mission does not have to wait for that.
        face_hero(r.giver);
        face_hero(r.receiver);
        if (r.in_phase > 5) {
            for (auto *a : {&r.giver, &r.receiver}) {
                play(*a, nullptr, true);
                if (is_gone(*a)) {
                    remove(a->handle);
                }
            }
            for (auto &e : r.enemies) {
                if (const auto entity = find(e.handle); entity == 0 || r.in_phase > 40 || (length(position_of(entity) - g_hero) > 12 && !in_picture(position_of(entity)))) {
                    remove(e.handle);
                }
            }
            std::erase_if(r.enemies, [](const enemy_t &e) { return e.handle == 0; });
            if ((!r.giver.exists() && !r.receiver.exists() && r.enemies.empty()) || r.in_phase > 60) {
                remove_all();
                go(phase::leaving);
            }
        }
        break;
    case phase::leaving:
        // The game needs a picture to let go of the figures
        if (r.in_phase > 0.1f && unload_packs(g_packs)) {
            log_line("%s: everything put away", r.job.id.c_str());
            g_quiet = g_evict ? 10.0f : 1.0f;
            leave();
        }
        break;
    }

    // The same key greets passers-by: they are silent while it belongs to the job. side_jobs.cpp comes after this and may say no
    g_hints_blocked = r.now == phase::talking || (r.now == phase::waiting && length(r.start - middle_of_hero()) < 8) ||
                      (r.now == phase::running && r.receiver.exists() && length(position_of(find(r.receiver.handle) != 0 ? find(r.receiver.handle) : hero()) - g_hero) < 8);
}

// At once, within this call: the world goes away or a script is about to be loaded on top
void put_away_now()
{
    if (g_run.now == phase::idle && !any_pack(g_packs)) {
        return;
    }
    cancel("put away at once", CANCELLED.get());
    unload_packs_now(g_packs);
    g_quiet = 3;
    leave();
}

// ---------------------------------------------------------------------------------------------
// Hooks

using tick_t = void(__fastcall *)(void *, void *);
using get_script_t = bool(__fastcall *)(void *, void *, void *);
tick_t g_tick = nullptr;  // the game or another module
get_script_t g_get_script = nullptr;

void __fastcall tick(void *missions, void *)
{
    const auto address = reinterpret_cast<uint32_t>(missions);
    if (mem<uint32_t>(address + 0x3C) != 0 && any_pack(g_packs)) {
        put_away_now();
    }
    const bool blocked = g_hints_blocked;
    advance(address);
    g_tick(missions, nullptr);
    if (g_hints_blocked || blocked) {
        city_people::block_hints(g_hints_blocked);
    }
}

bool __fastcall get_script(void *missions, void *, void *result)
{
    if (g_run.now == phase::idle && !any_pack(g_packs)) {
        return g_get_script(missions, nullptr, result);
    }
    if (!g_evict) {
        g_evict = mission_waits(missions, result);
    }
    return false;
}

// ---------------------------------------------------------------------------------------------
// Drawing

void draw_step(ui::canvas &p, float y)
{
    const auto &r = g_run;
    const auto &s = now_step();
    std::string text = s.text.empty() ? TASKS[static_cast<int>(s.type)].get() : s.text;
    if (s.type == kind::race) {
        text += "  " + std::to_string(r.mark) + "/" + std::to_string(s.points.size());
    } else if (s.type == kind::collect) {
        text += "  " + std::to_string(std::count(r.taken.begin(), r.taken.end(), true)) + "/" + std::to_string(s.points.size());
    }
    const bool stays = s.type == kind::wait && r.stay < s.seconds;
    draw_order(p, text.c_str(), stays ? r.stay : (r.limit > 0 ? std::max(r.left, 0.0f) : -1.0f), y);

    char line[96];
    if (r.far_away > 0) {
        std::snprintf(line, sizeof(line), COME_BACK.get(), std::max(static_cast<int>(std::ceil(10 - r.far_away)), 0));
        draw_note(p, line, y);
    } else if (s.type == kind::fight && (r.sent > 0 || r.wave > 0)) {
        std::string info;
        if (s.waves.size() > 1) {
            std::snprintf(line, sizeof(line), WAVE.get(), static_cast<int>(r.wave) + 1, static_cast<int>(s.waves.size()));
            info = std::string{line} + "  -  ";
        }
        std::snprintf(line, sizeof(line), THUGS_LEFT.get(), enemies_left());
        draw_note(p, (info + line).c_str(), y);
    }

    const auto at = target();
    switch (s.type) {
    case kind::race:
        if (r.mark + 1 < s.points.size()) {
            draw_ring(p, to_vec(s.points[r.mark + 1]), s.radius * 0.8f, ui::PAPER);
        }
        draw_ring(p, at, s.radius * 0.8f, ui::YELLOW);
        draw_target(p, at, g_hero, ui::YELLOW, nullptr);
        break;
    case kind::collect:
        for (size_t i = 0; i < s.points.size(); ++i) {
            const auto point = to_vec(s.points[i]);
            if (!r.taken[i] && (length(point - at) < 0.01f || length(point - g_hero) < 200)) {
                draw_target(p, point + vec3{0, 0.9f, 0}, g_hero, ui::YELLOW, nullptr);
            }
        }
        break;
    case kind::fight: {
        bool shown = false;
        for (const auto &e : r.enemies) {
            const auto entity = !e.beaten ? find(e.handle) : 0;
            if (entity != 0 && enemies_left() <= 3) {  // more would only be in the way
                draw_target(p, position_of(entity) + vec3{0, 1.4f, 0}, g_hero, ui::RED, nullptr);
                shown = true;
            }
        }
        if (!shown && length(at - g_hero) > 20) {
            draw_target(p, at + vec3{0, 2.4f, 0}, g_hero, ui::RED, nullptr);
        }
        break;
    }
    default: draw_target(p, at + vec3{0, 2.4f, 0}, g_hero, stays ? ui::CYAN : ui::YELLOW, nullptr); break;
    }
}

void draw(ui::canvas &p, float y)
{
    if (modern_dialog_visible() || photo_is_active()) {
        return;
    }
    if (g_notice.left > 0) {
        draw_note(p, g_notice.text.c_str(), y);
    }
    const auto &r = g_run;
    if (g_banner.left > 0) {
        draw_banner(p, g_banner, y);
    }
    if (r.now == phase::waiting) {
        const auto head = r.giver.exists() && find(r.giver.handle) != 0 ? head_of(r.giver) : r.start + vec3{0, 1.8f, 0};
        draw_caller(p, head, g_hero, TALK_DISTANCE, talk_name(g_cfg.talk), r.giver.exists() ? side_jobs_texts::WAVING.get() : r.job.name.c_str());
    } else if (r.now == phase::talking) {
        draw_speech(p, r.job.name.c_str(), r.job.intro.c_str(), talk_name(g_cfg.talk), std::clamp(r.in_phase * 6, 0.0f, 1.0f));
    } else if (is_running()) {
        if (r.in_phase < 3) {
            const float alpha = p.alpha;
            p.alpha = alpha * std::clamp((3 - r.in_phase) * 2, 0.0f, 1.0f);
            const float size = std::min(72 * p.u, 72 * p.u * p.width * 0.8f / std::max(p.text_width(ui::FONT_TEXT, r.job.name.c_str(), 72 * p.u), 1.0f));
            p.title(r.job.name.c_str(), p.width * 0.5f, p.height * 0.34f, size, 4 * p.u, 0.5f);
            p.alpha = alpha;
        }
        draw_step(p, y);
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------

void custom_jobs_patch()
{
    using namespace modern_ini;
    g_cfg.enabled = get_int(SECTION, "Enabled", 1) != 0;
    if (!g_cfg.enabled) {
        return;
    }
    g_cfg.log = get_int(SECTION, "Log", 0) != 0;
    g_cfg.edit = get_int(SECTION, "Edit", 0) != 0;
    g_cfg.place_key = parse_key(get_string(SECTION, "PlaceKey", ""));
    if (g_cfg.place_key == 0 && g_cfg.edit) {
        g_cfg.place_key = VK_F9;
    }
    g_cfg.talk = read_talk_keys();
    if (g_cfg.log) {
        log_shared();
    }

    static constexpr uint8_t INHIBIT[] = {0x6A, 0xFF, 0x68, 0xAE, 0xDA, 0x83, 0x00, 0x64};
    static constexpr uint8_t SUBDUED[] = {0xD9, 0x81, 0x1C, 0x02, 0x00, 0x00, 0xD8, 0x1D};
    static constexpr uint8_t WEBBED[] = {0xD9, 0x44, 0x24, 0x08, 0xD8, 0x81, 0x1C, 0x02};
    const bool fights = bytes_match(INHIBIT_ABILITY, INHIBIT, sizeof(INHIBIT)) && bytes_match(IS_SUBDUED, SUBDUED, sizeof(SUBDUED)) &&
                        bytes_match(ADD_WEB, WEBBED, sizeof(WEBBED));
    const auto tick_target = call_target(0x005E1A65);
    const auto script_target = call_target(0x005E1B04);
    if (tick_target == 0 || script_target == 0 || !fights || !code_is_known()) {
        always_log("unexpected code, nothing changed");
        g_cfg.enabled = false;
        return;
    }
    g_tick = reinterpret_cast<tick_t>(tick_target);
    g_get_script = reinterpret_cast<get_script_t>(script_target);
    load_stats();
    mod_events::subscribe(USM_EVENT_SAVE_LOADED, 0, on_savegame_loaded, nullptr, "remastered");
    mod_events::subscribe(USM_EVENT_SAVE_WRITTEN, 0, on_savegame_written, nullptr, "remastered");
    mod_events::subscribe(USM_EVENT_MENU_OPENED, 0, on_main_menu, nullptr, "remastered");
    REDIRECT(0x005E1A65, tick);
    REDIRECT(0x005E1B04, get_script);
    hud_add_layer(draw);
    log_line("ready");
}

void custom_jobs_on_level_unload()
{
    put_away_now();
}

bool custom_jobs_idle()
{
    return g_run.now == phase::idle && !any_pack(g_packs);
}

bool custom_jobs_running()
{
    return is_running();
}

bool custom_jobs_own(uint32_t entity)
{
    return g_run.now != phase::idle && (entity == find(g_run.giver.handle) || entity == find(g_run.receiver.handle));
}

int custom_jobs_markers(float (&places)[CUSTOM_JOB_MARKERS][2])
{
    if (!g_cfg.enabled || !g_hero_known) {
        return 0;
    }
    if (is_running()) {
        const auto at = target();
        places[0][0] = at.x;
        places[0][1] = at.z;
        return 1;
    }
    std::vector<std::pair<float, const job_t *>> open;
    for (const auto &j : g_jobs) {
        if (is_open(j)) {
            open.emplace_back(length(to_vec(j.start) - g_hero), &j);
        }
    }
    std::sort(open.begin(), open.end());
    const int count = std::min(static_cast<int>(open.size()), CUSTOM_JOB_MARKERS);
    for (int i = 0; i < count; ++i) {
        places[i][0] = open[static_cast<size_t>(i)].second->start.x;
        places[i][1] = open[static_cast<size_t>(i)].second->start.z;
    }
    return count;
}
