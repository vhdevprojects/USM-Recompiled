#pragma once

#include <string>
#include <vector>

#include "suits.h"

// Feats: what has to be done besides paying tokens for a special costume (Need= in suit.ini, e.g. "events 30, collected 30"),
// and the rewards of the encounters with gang bosses, Silver Sable and the free races against Johnny Storm.
// Their progress stands in usm_suits.ini ("Feat."), per savegame slot. Settings: usm_modern.ini, section [Rewards].
namespace rewards {

constexpr int GANGS = 4;           // order of gv_gang_members (GV 0x79C)
constexpr int STORM_COURSES = 4;   // order of PK_LM_FREE_STORM_RACES

// Each pays its tokens, counts, saves and returns the tokens paid, for the caller's own banner. 0 in an arena session.
int gang_boss_caught(int gang);               // 0..3; also counts as a city event for the city goals
int sable_beaten();                           // only counts, the arena pays its own tokens for the win; returns 0
int storm_race_won(int course, bool record);  // 0..3; record = new best time

bool gang_boss_was_caught(int gang);
bool storm_course_was_won(int course);

// A side job was done: counts as a city event for the city goals
void side_job_done();
// A crime was stopped: counts for "night" if it is dark
void crime_stopped();

// --- Costumes
struct need_state {
    std::string text;
    int now = 0;
    int goal = 0;
    bool done() const { return now >= goal; }
};

bool feats_done(const suits::suit_t &suit);  // true without Need=
bool is_hidden(const suits::suit_t &suit);   // only a silhouette and "???" are shown
std::vector<need_state> needs(const suits::suit_t &suit);

// Once per second in the city: announces costumes whose feats have just been done
void check();

}  // namespace rewards

extern void rewards_patch();
