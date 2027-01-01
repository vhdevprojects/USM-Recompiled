#pragma once

#include <cstdint>

// Finishing attacks: hero and enemy play one choreography together, with their own bones, way, camera, webs and slow motion.
// See [Finisher] in usm_modern.ini. Not part of the original. Whoever wants one (focus bar, hunger, rampage) uses these
// functions, the current hero decides which ones there are. How they are made: finisher_moves.h.
namespace finisher {

enum class outcome { going_on, landed, over, failed };

// Who started it, only he is told how it goes
enum class payer { focus, hunger, rampage, test };

// target: actor of the enemy. False if there is no fitting one for the hero, the enemy, the place or the moment.
// damage as for start: an enemy who survives it gets one of those for heavy ones
bool can_start(void *target, float damage = 1e6f);

// False for figures with a skeleton of their own, such as Rhino: there is no finisher for them anywhere
bool has_moves_for(void *target);

// damage is dealt when it hits, paid() is called at that moment (not at all if it comes to nothing before)
bool start(void *target, float damage, void (*paid)() = nullptr, payer who = payer::focus);

bool is_running();

// What has happened since the last question: landed comes once, over or failed at the end
outcome poll(payer who = payer::focus);

// Ends it at once and gives both figures back
void cancel(const char *why);

// Drawn like the ones of a finisher, for carnage moves (symbiote_moves.cpp): dust thrown up at a place in the world, and
// the scratch of a claw that fades. Nothing happens while [Finisher] is off.
void dust(float x, float y, float z, int count, float speed, float size);
// A sound of the game by the hash of its name, volume and pitch 1 = as it is
void play_sound(uint32_t name, float volume, float pitch);
// The camera for a move of somebody else (loop on the web): to be called in every step he wants it. It swings over from the
// camera of the game and back again by itself, and goes on beside the hero while it does.
void show_from(const float *eye, const float *to, float seconds = 0.55f);  // seconds until it is the only one
void scratch(const float *from, const float *to, float width, float seconds);

}  // namespace finisher

extern void finisher_patch();  // after city_people_patch, whose calls it continues
