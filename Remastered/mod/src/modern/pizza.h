#pragma once

#include <cstdint>

// Pizza delivery, one of the small jobs of side_jobs.cpp: the pizzerias of the city, the boxes the hero carries on his back
// and hands over, and what happens to a pizza on the way. The course of the job itself is in side_jobs.cpp.
// Settings: usm_modern.ini, section [SideJobs], Pizza.
namespace pizza {

// Hooks for the pictures. false = unknown USM.exe: the job works, but nobody sees a box. show = [SideJobs] ShowCarried
bool install(bool show);

// Neon sign of the nearest pizzeria within reach (metres, on the map)
bool nearest_shop(const float (&from)[3], float reach, float (&sign)[3]);

// --- Boxes. Figures are given by their handles
constexpr int MOST_BOXES = 3;
void serve(uint32_t owner, int boxes);  // the baker holds them
void pick_up(int boxes);                // from the baker onto the back of the hero, as new
bool hand_over(uint32_t receiver);      // the outermost one, false = there is none
void show_in_hands(uint32_t owner);      // test help: one box, without a delivery
void throw_away();                      // those on the back
void clear();                           // nothing is left, at once

// --- Condition
enum trouble { FINE, KNOCKED, HIT, WET, SHAKEN };
struct state_t {
    float condition = 1;  // 1 = as new, 0 = squashed
    float loss = 0;       // the last damage in one piece
    trouble what = FINE;
    float since = 100;    // seconds
};
void watch(float health);  // once per step while the hero carries a pizza; health from 0 to 1, below 0 = not known
void jumped();             // the hero was put somewhere else, that is no crash
const state_t &state();

// --- Numbers of the savegame slot (usm_suits.ini), for costumes, awards and statistics
int delivered();                         // boxes that reached somebody
int tours();                             // tours without a customer left out
int perfect();                           // boxes that arrived hot and as new
int best(int boxes);                     // best rating of a tour with 1..3 boxes in percent
int level();                             // 0..8, grows with every tour
void count_delivery(bool as_new);
bool count_tour(int boxes, int rating);  // true = best rating so far

}  // namespace pizza
