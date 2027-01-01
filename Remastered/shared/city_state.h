#pragma once
// The state of the city for the native part: which parts of the store are on just now, and which meshes of the game's list are left out because the store draws them.
// C interface over city_match.h. No Windows, no game headers, no exceptions of its own. Reads the game's memory through a base pointer: byte at game address A = base + A, addresses are 32 bit.
// All calls from the game's thread: state_update at the first mesh question of a new picture, then state_ours for each mesh. Both use the same state, so no mesh is missing and none is drawn twice.
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct city_state city_state;
city_state*     state_open(const void* store, uint64_t size);           // the store's bytes stay mapped as long as this lives. 0: not a store of this version
void            state_close(city_state*);
// slots: places in the game's table of objects (10240, or 16384 when the base runs with more than 12 districts at once). Every picture. Returns 1 if a bit has changed.
// No world or no district loaded (menu, loading): nothing is read further, the bits stay as they were.
int             state_update(city_state*, const uint8_t* base, uint32_t slots);
const uint32_t* state_bits(const city_state*, uint32_t* words);         // one bit for each part of the store; the address stays. Content changes in state_update, and state_ours may switch a turned part off: hand them to city_draw after the last question
// A mesh the game puts on its list. name: state_name(text). m: its matrix (16 floats, place in 12..14). 1: the store draws it, leave it out. 0: stays with the game (cars, people, sky, city_ring, sea, moved things)
int             state_ours(city_state*, uint32_t name, const float* m);
uint32_t        state_name(const char* text);
const char*     state_last_turned(const city_state*);                   // name of the last one, "" if none
typedef struct { uint32_t regions, regions_unknown, objects, objects_ours, shown, hidden, moved, gone, asked, ours, turned; } state_numbers;
state_numbers   state_report(const city_state*);                        // of the last update; asked, ours and turned (stands at its place but turned: the game draws it) since then. For the log, not for every picture
#ifdef __cplusplus
}
#endif
