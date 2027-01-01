#pragma once

#include <map>
#include <cstdint>
#include <string>

// Statistics of each savegame slot, for the page "Awards & stats". Measured by comparing the state of two pictures or
// read from the counters of the savegame. File: usm_awards.ini next to USM.exe. In the savegame only the 17 award
// flags of the original are set (ClassicFlags).
// Settings: usm_modern.ini, section [Awards].
namespace stats {

// Distances in metres, speeds in m/s, times in seconds. "Best" values and counters never go down.
enum id {
    SWUNG, RUN, CRAWLED, ZIPPED, LEAPT, TOP_SPEED, DEEPEST_FALL, AIR_TIME, SWINGS, ZIPS, FLUID,
    ENEMIES, COMBO, THROWN_CARS, RAMPAGES, VICTIMS, FAILED,
    EVENTS, FIGHTS, ROBBERIES, CAR_CHASES, FOOT_CHASES, RESCUES, VILLAINS, SPREES, STREAK, HARD_CRIMES,
    STORY, STORY_PERCENT, FINISHED, STORY_BOSSES, RACES, HUMAN_TORCH, TOURS, COLLECTED, ISLAND, TORCH,
    ARENA_WINS, ARENA_BOSSES, ARENA_RUSH, ARENA_ENEMIES, ARENA_COMBO, WAVES_NORMAL, WAVES_HARD, WAVES_MASTER, WAVES_BOSSES,
    SUITS, FIGURES, PHOTOS, NIGHT_OWL,
    TIME_SPIDER, TIME_VENOM, TIME_CARNAGE, TIME_ARENA,
    AWARDS,
    COUNT
};

// The 17 awards of the original. Nothing in the game ever gives them, so stats.cpp checks what their texts ask for.
constexpr int CLASSICS = 17;
constexpr int CLASSIC_TAXI = 2;            // the taxi missions were cut from the game, rescues count instead
constexpr int TAXI_RESCUES = 25;

enum told_t { TOLD = 1, UNTOLD = 2 };

struct record_t {
    uint32_t playthrough = 0;  // see playthrough_records.h
    bool known = false;  // the counters of the savegame were taken over
    double values[COUNT]{};
    unsigned bosses = 0;                // beaten in the arena, one bit each
    unsigned classics = 0;              // awards of the original, one bit each
    std::map<std::string, int> awards;  // id -> told_t
    int owed = 0;                       // tokens that could not be paid yet, the costumes are switched off
};

record_t &record();
double value(id what);
void save();

// False: nothing is written in this session (test balance of the costumes)
bool is_stored();

// Once per step of the game, after it. playing: the player controls the hero. True once per second when the values
// of the savegame were read; "first" for a savegame that was not known before.
bool advance(float dt, bool playing, bool &first);

bool patch();
[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...);

// --- Small calls from other modules. They may come while the feature is off.
void crime_won(int kind, bool villain, bool spree, int streak);  // kind: kind_t of crimes.cpp
void arena_waves(int level, int waves, int kills, int combo, double seconds);
void arena_boss(int fight, double seconds);
void arena_rush(int bosses);
void photo_taken();
void feeding();          // carnage_moves.cpp, in every step in which Venom or Carnage holds a victim
bool is_symbiote();      // the player is Venom or Carnage
void on_level_unload();  // game.cpp: the world is gone, so is the loaded savegame

}  // namespace stats
