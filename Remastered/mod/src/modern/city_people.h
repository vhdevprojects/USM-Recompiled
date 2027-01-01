#pragma once

#include <cstdint>

// The people in the streets react to the hero: they wave, cheer, point, take pictures; the player can greet them, give a
// high five or pose for a selfie. From Venom and Carnage they run. Settings: usm_modern.ini, section [People].
extern void city_people_patch();

// For other modules (side jobs). Call everything from the thread of the game, at best once per step.
// A person that was taken stands still, looks at the hero and does nothing by itself until it is released. Crimes, fights
// and scripts still come first: then the person is released by itself and is_taken() turns false. Ask in every step.
namespace city_people {

using person_id = uint32_t;  // 0 = nobody. Never used again for somebody else.

enum gesture { STAND, WAVE, BIG_WAVE, SMALL_WAVE, FIST, THANKS, FRIGHT, HANDS_ON_HEAD, PICTURE };

struct person_info {
    float position[3];  // hips, about 1.1 m above the ground
    float head[3];      // top of the head
    bool woman;
    bool busy;          // reacts to something or belongs to somebody
};

bool enabled();
bool hero_greets();  // he waves, gives a high five or poses at the moment

// The nearest person that has nothing to do. Nobody during missions or if everybody is running.
person_id nearest(const float (&from)[3], float radius);
bool is_there(person_id who);
bool get_info(person_id who, person_info &out);

bool take(person_id who);
bool is_taken(person_id who);
void release(person_id who);

// Only for persons that were taken
void look_at(person_id who, const float (&point)[3]);  // instead of the hero
void look_at_hero(person_id who);
void show(person_id who, gesture what, float seconds = 2.5f);
// Speech bubble, Windows-1252. The text is copied.
void say(person_id who, const char *text, float seconds = 3);

// No hint "greet / high five / selfie" while the own module offers something with the same buttons
void block_hints(bool on);

}  // namespace city_people
