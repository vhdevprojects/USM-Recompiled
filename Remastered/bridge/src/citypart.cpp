// The city renderer (city.lib, made with cl) as a library of its own with plain C entries, so that the part made with Zig can use it. Built by build_city.js
#include "entry.h"
#ifndef _WIN32
#define __declspec(x) __attribute__((visibility("default")))
#endif
#define OUT extern "C" __declspec(dllexport)
OUT void part_levels(int preset, city_levels* l) { *l = levels_of(preset); }
OUT void* part_open(const city_device* d, const city_paths* p, uint32_t w, uint32_t h, const city_levels* l, void (*log)(const char*)) { return city_open(*d, *p, w, h, *l, log); }
OUT int part_draw(void* c, const city_in* in, const city_picture* color, const city_picture* depth) { return city_draw((city*)c, *in, *color, *depth); }
OUT void part_reset(void* c) { city_reset((city*)c); }
OUT const char* part_error(void* c) { return city_error((city*)c); }
OUT double part_ms(void* c, int card) { return city_ms((city*)c, card); }
OUT void part_close(void* c) { city_close((city*)c); }
OUT uint32_t part_sizes() { return (uint32_t)(sizeof(city_in) ^ sizeof(CastIn) << 12); }
OUT const uint32_t* part_parts(void* c, uint32_t* words) { return city_parts((city*)c, words); }
OUT int part_can(void* c, const char* model, const char* look) { return city_can((city*)c, model, look); }
// how far the opening is, for a bar of the launcher; from any thread
extern "C" __declspec(dllexport) void part_progress(uint32_t* done, uint32_t* all, char* what, size_t n) { city_progress(done, all, what, n); }
