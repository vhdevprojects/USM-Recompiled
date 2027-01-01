#pragma once

// Arena, Venom against Silver Sable and her Wild Pack: what the fight of the mission v09_great_escape lacks to be one of
// its own. The cut mission V04 left no script, the first part of v09 is the same fight with everything it needs.
namespace arena_sable {

inline constexpr const char *MISSION = "v09_great_escape";

void configure();  // [Arena], see usm_modern.ini

// A new try begins, nothing of the last one is valid any more
void reset();

enum class progress {
    running,
    beaten,
    gone,  // the mission or she herself is no longer there, but nobody has beaten her
};

// Once per step while the mission runs and nothing has been decided. playing: the player controls the hero.
progress advance(float dt, bool playing);

// Sable has her full health and her bar is on the screen
bool has_begun();

// Sable goes down and the mission does not go on with its next part. Also for the test that wins at once.
void knock_out();

// Before the result page or the next fight, whatever the outcome
void leave();

}  // namespace arena_sable
