// The city renderer as a part of the game (or of anything else that has a Vulkan device). One picture: camera, time, weather, what stands where -> colour and depth.
//   city_open once (may run in a thread of its own, it takes some seconds), then city_draw for every picture from the thread that owns the picture, city_close.
// Nothing here waits for the card except when two pictures are already under way. Nothing here ends the program: after a fault city_draw returns 0 and city_error says why.
#pragma once
#include "cast.h"
#define CITY_API 1
struct city_device { VkInstance instance; VkPhysicalDevice physical; VkDevice device; VkQueue queue; uint32_t family; void (*lock)(void* self, int on); void* self; }; // lock: around every use of the queue
struct city_paths { const char* root; /* folder with spv, figs, people.bin; cars (baked, drive, special) and liberty are taken from here too, or from ..\..\ if they are not here */ const char* game; /* folder of the game, ends with a slash */ const char* store; /* city3c.bin */ const char* figures; /* characters\game */ const char* cache = nullptr; /* folder that may be written, for pipelines.bin; 0 none */ const char* textures[4] = {}; /* folders with sharp pictures (<name>.dds), each ends with a slash, 0 = end; the first that has a picture wins, <game>mods/textures/ is always asked before them. None given: <root>/../textures/ */ };
// Every feature with a level of its own; the four presets are only a start (levels_of)
struct city_levels {
    uint8_t reflections = 2; // 0 the same as 1, 1 simple (surroundings only, no mirror picture, no people and cars in windows), 2 full
    uint8_t shadows = 2;     // 0 and 1 half the points (1: later more distance), 2 full
    uint8_t distance = 2;    // 0..2 how early small and far things are left out and figures get simpler
    uint8_t smoothing = 1;   // 0 off, 1 over time, 2 over time on an inner picture 1.25 times larger each way, then scaled down (only at city_open), 3 over time by the caller (offset)
    uint8_t rooms = 1;       // 0 plain glass, 1 rooms behind windows
    uint8_t rain = 1;        // 0 few drops, 1 all drops and rings
    uint8_t people = 3;      // how many of the people the game sends are drawn, and how far: 0 and 1 few, 2 more, 3 all. Within 35 m always all, because one can run into them. Also how many show in windows
    uint8_t cars = 3;        // the same for cars; those with a siren are always drawn
    uint8_t hdr = 0;         // only at city_open: 1 = the picture is linear light with 1 = paper white and up to 4.5 for lamps, signs, sun; give a R16G16B16A16_SFLOAT picture then. 0: display values 0..1 as before. 2: the same picture as 0, and alpha of the 8 bit picture is the light above white (post.comp, LIGHT)
};
city_levels levels_of(int preset); // 0 low (Steam Deck), 1 medium, 2 high, 3 ultra
struct city_picture { VkImage image; VkFormat format; VkImageLayout layout; }; // left in the same layout
struct city_in {
    uint32_t size = 0, number = 0, width = 0, height = 0;
    float clip[4][4];            // world -> clip space of Direct3D, row vectors, without the offset
    float eye[3]; float offset[2] = {};
    float seconds = 0;           // clock of the picture
    float hour = 14;             // 0..24
    float rain = 0, wet = -1;    // 0..1; wet below 0: follows the rain
    uint32_t style = 0; float strength = 1, dots = 1, colour_offset = 1, ink = 1;
    const uint32_t* parts = nullptr; // one bit for each part of the store (city_match::matcher::bits), 0: all in their first state
    const CastIn* things = nullptr; uint32_t count = 0; // figures, cars, people
    uint32_t cut = 0;            // 1: the camera jumped, nothing of the last picture counts
    city_levels levels;
    // Several cameras in one picture (comic panels, black bars). All calls with the same number are one picture: figures, parts, hour, rain and clock come from the first call, the others give only camera, view, rect, cut and style
    uint32_t view = 0;           // 0 the normal picture, 1..3 further cameras; each keeps its own history. One that was not in the last picture starts afresh
    uint32_t room = 0;           // 1: the camera is in a room of CITY_ROOMS: no rain, little light from the sky
    float rect[4] = {0, 0, 1, 1}; // left, top, right, bottom in parts of the picture: only this is drawn and written, the rest of colour and depth stays as it was. May lie partly outside. clip is for the whole picture, with the place of the panel in it
};
struct city;
city* city_open(const city_device&, const city_paths&, uint32_t width, uint32_t height, const city_levels&, void (*log)(const char*));
void city_progress(uint32_t* done, uint32_t* all, char* what, size_t n); // how far city_open is, 0..all; may be called from any thread. what: a few English words for the step
int city_draw(city*, const city_in&, const city_picture& color, const city_picture& depth /* R32F, depth as the game counts it */); // 1: commands are on their way
const uint32_t* city_parts(city*, uint32_t* words); // one bit for each part of the store that is drawn here when its bit in city_in.parts is set. All others stay with the game
int city_can(city*, const char* model, const char* look /* 0: as the model */); // figures: 1 ready, 0 being loaded (asking starts it, it goes on with each city_draw), -1 never. Call it from the thread of city_draw. The same for "car:mod4", "car:police_d2", "special:airlift" (look "on": with its lights), named as in CastIn::model: while it is 0 or -1 the game draws its own. All cars without damage are begun by city_open itself. Handed over before it is 1, a vehicle is made at once, which costs 10 to 60 ms
void city_reset(city*);          // before the pictures of the caller go away: waits until nothing uses them
const char* city_error(city*);
double city_ms(city*, int card); // time of the last finished picture: 1 card, 0 processor
void city_close(city*);
