#include "usm_replace.h"
#ifndef _WIN32
#include "fix.h"
#endif
// CITY=1: the whole city by the city renderer (../city/render), in place of the city, sky and far city of the game. Colour and depth go into a layer (merge.inc) and are laid over
// the game's picture at the moment the solid world is finished; cars, figures and everything blended stay with the game for now.
// CITY_HOUR=0..24 (else by the light of the game), CITY_PRESET=0..3, CITY_SMOOTH=0..3, CITY_KEEP=1: the game goes on drawing its city as well (comparison), CITY_FOLDER, CITY_STORE, CITY_GAME, CITY_FIGURES
#include "city_types.h"
#include "finish.h"  // made by build.js from shaders9.hlsl
#include "light.h"   // from light9.hlsl
#include <unordered_set>
#include "city_store.h"
#include "city_state.h"
void state_can(const uint32_t* bits, uint32_t words);  // city_state.cpp here
#include <algorithm>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
static struct {
    bool on, keep, told; std::atomic<int> state;  // 0 closed, 1 being opened, 2 ready, 3 broken
    void* c; uint32_t w, h; city_levels levels; city_store::view store; city_state* match; uint32_t asked_in, slots, turned_told; bool fresh, live, drawn, inside, eye_in, through; float see[2][3]; int room; uint32_t part_scene; bool part_inside; int laid_n; struct { layer* l; float clip[4][4]; RECT r; } laid_at[8]; bool panel; layer* last; IDirect3DTexture9* scene; uint32_t sw, sh; D3DFORMAT sf; IDirect3DPixelShader9 *ps, *light; float clip[4][4], hero[3]; std::unordered_set<uint32_t> names; uint32_t gen, asks, misses; std::thread opener;
    void (*part_levels)(int, city_levels*); void* (*part_open)(const city_device*, const city_paths*, uint32_t, uint32_t, const city_levels*, void (*)(const char*)); int (*part_draw)(void*, const city_in*, const city_picture*, const city_picture*);
    void (*part_reset)(void*); const char* (*part_error)(void*); double (*part_ms)(void*, int); void (*part_close)(void*); uint32_t (*part_sizes)(); const uint32_t* (*part_parts)(void*, uint32_t*); int (*part_can)(void*, const char*, const char*);
    double call, card, cpu, asked, update; uint32_t n, taken, left, pictures; float eye[3]; std::unordered_map<std::string, uint32_t> kept;
} ci;
#ifdef ONE_DLL
static const char* city_place(const char* env, const char* below) { const char* p = getenv(env); if (p && *p) return p; static std::unordered_map<std::string, std::string> all; static std::mutex one; std::lock_guard<std::mutex> hold(one); auto& s = all[below]; if (s.empty()) s = std::string(*below == '<' ? host->game_folder : host->mod_folder) + "/" + (*below == '<' ? "" : below); return s.c_str(); }
#define CITY_PLACE(env, below, work) city_place(env, below)
#else
#define CITY_PLACE(env, below, work) text_or(env, work)
#endif
static const char* text_or(const char* n, const char* d) { const char* p = getenv(n); return p && *p ? p : d; }
static void city_lock(void*, int on) { if (on) g.interop->LockSubmissionQueue(); else g.interop->ReleaseSubmissionQueue(); }
static void city_log(const char* t) { say("CITY: %s", t); }
static bool city_wanted() { ci.keep = number("CITY_KEEP", 0) != 0; return ci.on = number("CITY", 0) != 0; }
static bool city_library()
{
    if (ci.part_open) return true;
#ifdef ONE_DLL
    HMODULE l = nullptr; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&city_library, &l);
#else
    HMODULE l = LoadLibraryA(text_or("CITY_PART", "C:/usm-dev/work/ultra/bridge/bin/citypart.dll")); if (!l) { say("CITY: no citypart.dll, error %lu", GetLastError()); return false; }
#endif
#define PART(n) if (!(ci.n = (decltype(ci.n))(void*)GetProcAddress(l, #n))) { say("CITY: no " #n); return false; }
    PART(part_levels) PART(part_draw) PART(part_reset) PART(part_error) PART(part_ms) PART(part_close) PART(part_sizes) PART(part_parts) PART(part_can) PART(part_open)
    if (ci.part_sizes() != (uint32_t)(sizeof(city_in) ^ sizeof(CastIn) << 12)) { say("CITY: structures differ"); ci.part_open = nullptr; return false; } return true;
}
static bool city_store_open(const char* path)
{
    HANDLE f = CreateFileA(usm_over(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false; LARGE_INTEGER s; GetFileSizeEx(f, &s);
    HANDLE m = CreateFileMappingA(f, nullptr, PAGE_READONLY, 0, 0, nullptr); const void* p = m ? MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : nullptr; CloseHandle(f); if (m) CloseHandle(m); if (!p || !ci.store.open(p, (uint64_t)s.QuadPart)) { ci.store.base = nullptr; return false; }
    ci.slots = (uint32_t)number("CITY_SLOTS", 16384); for (uint32_t i = 0; i < ci.store.count(city_store::PARTS); ++i) ci.names.insert(state_name(ci.store.text(ci.store.parts()[i].name))); ci.gen = 1; ci.match = state_open(p, (uint64_t)s.QuadPart); if (!ci.match) say("CITY: the matcher does not take the store"); return ci.match != nullptr;  // 16384: more than 12 district slots (this copy has 20), else 10240
}
// The finished shader pipelines of this driver and card: written on the player's own PC, never a part of a package
static const char* city_cache()
{
    static std::string s; const char* e = getenv("CITY_CACHE"); if (e) s = e; else { const char* b = CITY_PLACE("CITY_CACHE_", "built/", "C:/usm-dev/work/ultra/bridge/obj/"); if (!b) return nullptr; s = std::string(b) + "cache/"; }
    std::error_code bad; std::filesystem::create_directories(s, bad); return bad ? nullptr : s.c_str();
}
static uint64_t read_so_far() { IO_COUNTERS c{}; GetProcessIoCounters(GetCurrentProcess(), &c); return c.ReadTransferCount; }  // files, without mapped ones
struct look_choice; static const look_choice* choice_now(); static bool city_choice(city_in& in);
static uint32_t choice_seen; static int smooth_wanted = -1;  // of the player, 2 (four samples) only works from the opening on
static bool light_wanted();
static void rooms_choose();
static void city_start(uint32_t w, uint32_t h)
{
    rooms_choose();
    const bool light = light_wanted(); if (light != merge_light) { merge_light = light; if (mg.ps) mg.ps->Release(); mg.ps = nullptr; } if (light) say("CITY: HDR, the light above white goes along");
    ci.state = 1; ci.w = w; ci.h = h; choice_seen = 0; if (ci.opener.joinable()) ci.opener.join();
    ci.opener = std::thread([w, h, light] {
        const double t = ms(), cpu = process_ms(), mine = thread_ms(); const uint64_t io = read_so_far(); static const char* const store = CITY_PLACE("CITY_STORE", "built/city.bin", "C:/usm-dev/work/ultra/city/store/out/city3c.bin");
        if (!city_library() || (!ci.store.base && !city_store_open(store))) { say("CITY: cannot start (library or store %s)", store); ci.state = 3; return; }
        ci.part_levels(number("CITY_PRESET", 2), &ci.levels); ci.levels.smoothing = (uint8_t)number("CITY_SMOOTH", smooth_wanted >= 0 ? smooth_wanted : 1); ci.levels.hdr = light ? 2 : 0;
        const double t1 = ms(); const uint64_t io1 = read_so_far(); const city_device d{g.instance, g.physical, g.device, g.queue, g.family, city_lock, nullptr};
        city_paths p{CITY_PLACE("CITY_FOLDER", "world/", "C:/usm-dev/work/ultra/bridge/cityroot/"), CITY_PLACE("CITY_GAME", "<", "C:/usm-dev/test-game/"), store, CITY_PLACE("CITY_FIGURES", "characters/", "C:/usm-dev/work/ultra/characters/game/"), city_cache(), {CITY_PLACE("CITY_TEXTURES", "textures/", "")}};
        void* c = ci.part_open(&d, &p, w, h, &ci.levels, city_log); const char* e = c ? ci.part_error(c) : "nothing came back";
        say("CITY: %s after %.1f s, %ux%u", *e ? e : "ready", (ms() - t) / 1e3, w, h); say("CITY: opening: library and store %.2f s, %.0f MB read | renderer %.2f s, %.0f MB read, of it %.2f s on its own thread | the whole program used %.1f s of processor time meanwhile", (t1 - t) / 1e3, (io1 - io) / 1048576.0, (ms() - t1) / 1e3, (read_so_far() - io1) / 1048576.0, (thread_ms() - mine) / 1e3, (process_ms() - cpu) / 1e3); if (c) { uint32_t words = 0; const uint32_t* bits = ci.part_parts(c, &words); state_can(bits, words); uint32_t n = 0; for (uint32_t i = 0; i < ci.store.count(city_store::PARTS); ++i) n += bits && i / 32 < words && bits[i / 32] >> (i & 31) & 1; say("CITY: draws %u of %u parts of the store", n, ci.store.count(city_store::PARTS)); }
        ci.c = c; ci.state = *e ? 3 : 2;
    });
}
// Opened in the menu already, as soon as the settings of the player are known: at the first look at the city it is ready then (else it was opened there, and the player began in the old city)
static void city_early(IDirect3DDevice9* d)
{
    static double from; static int tries; if (ci.state != 0 || !d || tries++ > 4000 || number("CITY_EARLY", 1) == 0) return; if (!from) from = ms(); city_in q; const bool known = choice_now() != nullptr; if (!known && ms() - from < 8000) return; if (known && !city_choice(q)) return;
    IDirect3DSurface9* s = nullptr; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &s)) || !s) return; D3DSURFACE_DESC z; s->GetDesc(&z); s->Release(); tries = 5000; say("CITY: opened ahead, %ux%u", z.Width, z.Height); city_start(z.Width, z.Height);
}
static void city_end() { if (ci.opener.joinable()) ci.opener.join(); if (ci.c) { ci.part_close(ci.c); ci.c = nullptr; } ci.state = 0; }
static void city_let_go();
static void city_before_reset() { city_let_go(); if (ci.opener.joinable()) ci.opener.join(); if (ci.c && ci.state == 2) ci.part_reset(ci.c); }
// a mesh the game puts on its list: 1 = the city renderer draws it. Asked about 3,000 times a picture, so an answer is kept: for a mesh whose name the store does not know (cars, people) by the
// mesh, for a part by mesh, matrix and its content. All answers are forgotten when a bit of the state has changed (district in or out, thing hidden, story)
// Inside a building the game draws everything itself, also what is seen through the door. Two questions, one alone was not enough in a mission: the region of the hero has the flags 0x100 and
// 0x40000 (as the mod asks), or hero or camera stand within the bounds of an interior that is loaded
// Rooms the city renderer draws itself. GOOD_ROOMS is the table of those that were looked at and found good; all others stay with the game. usm_modern.ini [Remastered] Interiors=0 gives every room back to the game.
// CITY_ROOMS=DG_INT_A,... (or CITY_ROOMS=none) is for tests and wins over both. The renderer is a part of this dll and reads the same variable, so it is set here before it opens
static const char GOOD_ROOMS[] = "DG_INT_A,ZG_INT_A,ZG_INT_H,ZG_INT_I,ZG_INT_B,ZG_INT_B_V1,ZG_INT_J,ZG_INT_C,ZG_INT_D,ZG_INT_E,ZG_INT_F,ZG_INT_G,DF_INT_A,DF_INT_A_V1,QH_INT_A,KG_INT_A,EL_INT_A,FK_INT_A,FG_INT_A,KI_INT_A,HG_INT_A,FL_INT_A,FL_INT_B,FL_INT_C,QH_INT_B,IF_INT_A,IF_INT_B,JH_INT_A,CE_INT_A,LF_INT_A,LL_INT_A,UF_INT_A,FM_INT_A,FM_INT_C,DG_INT_B";
static void rooms_choose() { static bool done; if (done) return; done = true; const char* e = getenv("CITY_ROOMS"); if (!e || !*e) { const std::string ini = std::string(host->game_folder) + "/usm_modern.ini"; const bool on = GetPrivateProfileIntA("Remastered", "Interiors", 1, ini.c_str()) != 0; _putenv_s("CITY_ROOMS", on && *GOOD_ROOMS ? GOOD_ROOMS : "none"); } say("CITY: rooms drawn here: %s", getenv("CITY_ROOMS")); }
static bool room_ours(const char* n) { rooms_choose(); /* test: CITY_ROOMS_AB=20: 20 s here, 20 s the game, in turn, from the first picture on: same place, same camera */ static const double ab = getenv("CITY_ROOMS_AB") ? atof(getenv("CITY_ROOMS_AB")) : 0; if (ab > 0) { static const double from = ms(); if ((long long)((ms() - from) / (1000 * ab)) & 1) return false; } static const std::string all = [] { const char* e = getenv("CITY_ROOMS"); return "," + std::string(e ? e : "") + ","; }(); return n && *n && all.find("," + std::string(n) + ",") != std::string::npos; }
static int room_kind(const char* n) { if (!strncmp(n, "DG_INT_A", 8) || !strncmp(n, "ZG_", 3) || !strncmp(n, "DF_", 3) || !strcmp(n, "QH_INT_A")) return 1; for (auto k : {"KG_INT_A", "JH_INT_A", "IF_INT_A", "IF_INT_B", "FK_INT_A"}) if (!strcmp(n, k)) return !strcmp(n, "KG_INT_A") ? 4 : !strcmp(n, "JH_INT_A") ? 5 : 3; return 2; } // 1 lit by our lamps alone, 2 painted light of the game, 3 the same and open to the city: the city keeps its hour, 4 the same under the open sky: rain too
static bool within_interior(const float* p, const char*& by, int* ours = nullptr)
{
    const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; }; const uint32_t world = at(0x95C770); if (!world) return false;
    static struct { const char* name; const float *lo, *hi; } in[256]; static int count = -1;
    if (count < 0) { count = 0; for (uint32_t i = 0; i < ci.store.count(city_store::DISTRICTS) && count < 256; ++i) { const auto& d = ci.store.districts()[i]; if (d.kind == city_store::INTERIOR) in[count++] = {ci.store.text(d.name), d.lo, d.hi}; } }
    const uint32_t terrain = at(world + 0x1AC), all = terrain ? at(terrain) : 0, regions = all ? at(terrain + 0xC) : 0; static char what[80];
    for (int i = 0; i < count && !by; ++i) {
        bool within = true; for (int a = 0; a < 3; ++a) within = within && p[a] > in[i].lo[a] && p[a] < in[i].hi[a]; if (!within) continue;
        for (uint32_t q = 0; q < regions && q < 4096; ++q) { const uint32_t g_ = at(all + 4 * q); if (!g_ || !(at(g_ + 0x50) & 0x10)) continue; const uint32_t t = at(g_ + 0x80); if (t && !_stricmp((const char*)host->guest(t), in[i].name)) { if (room_ours(in[i].name)) { if (ours) *ours = room_kind(in[i].name); break; } snprintf(what, sizeof what, "within %s", in[i].name); by = what; break; } }
    }
    return by != nullptr;
}
static uint32_t scene_now() { uint32_t s; memcpy(&s, host->guest(0x971F00), 4); return s; }
static bool scene_is_part(uint32_t s) { if (!s) return false; const float* v = (const float*)host->guest(s + 0x364); return !(v[0] < -0.99f && v[1] < -0.99f && v[2] > 0.99f && v[3] > 0.99f); }
// a panel has a camera of its own, and the hero may be somewhere else: only the place of its camera counts
static bool part_is_inside(uint32_t s)
{
    if (ci.part_scene == s) return ci.part_inside; const float* v = (const float*)host->guest(s + 0x14C); float p[3]; for (int a = 0; a < 3; ++a) p[a] = -(v[a * 4] * v[12] + v[a * 4 + 1] * v[13] + v[a * 4 + 2] * v[14]);
    const char* by = nullptr; ci.part_inside = within_interior(p, by); ci.part_scene = s; static int told; if (ci.part_inside && told++ < 20) say("CITY: panel inside a building, the game draws it: %s, eye %.1f %.1f %.1f", by, p[0], p[1], p[2]); return ci.part_inside;
}
// The game draws a room alone, without the city around it. When its camera backs out through a wall (small rooms) our walls of the house would stand before it: parts of the city between camera and hero are left out for this picture
static const uint32_t* see_through(const uint32_t* bits, uint32_t words)
{
    static std::vector<uint32_t> own; own.assign(bits, bits + words); const auto cuts = [](const float* lo, const float* hi) { float a = 0, b = 1; for (int k = 0; k < 3; ++k) { const float o = ci.see[0][k], d = ci.see[1][k] - o, l = lo[k] - 0.3f, h = hi[k] + 0.3f; if (fabsf(d) < 1e-5f) { if (o < l || o > h) return false; continue; } float x = (l - o) / d, y = (h - o) / d; if (x > y) std::swap(x, y); a = std::max(a, x); b = std::min(b, y); if (a > b) return false; } return true; };
    for (uint32_t d = 0; d < ci.store.count(city_store::DISTRICTS); ++d) { const auto& D = ci.store.districts()[d]; if (D.kind != city_store::CITY || !cuts(D.lo, D.hi)) continue; for (uint32_t i = D.first_part; i < D.first_part + D.part_count && i < words * 32; ++i) if (own[i >> 5] >> (i & 31) & 1 && cuts(ci.store.parts()[i].lo, ci.store.parts()[i].hi)) own[i >> 5] &= ~(1u << (i & 31)); }
    return own.data();
}
static bool city_inside()
{
    const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; }; const uint32_t world = at(0x95C770); if (!world) return false;
    int room = 0; float p[2][3]; int n = 1; memcpy(p[0], ci.eye, 12); const char* by = nullptr; const uint32_t hero = (int32_t)at(world + 0x238) > 0 ? at(world + 0x230) : 0;
    if (hero) { if (const uint32_t m = at(hero + 0x14)) { memcpy(p[1], host->guest(m + 48), 12); n = 2; } const uint32_t region = host->call(0x4C0760, hero, 0, nullptr); if (region && (at(region + 0x50) & 0x40100) == 0x40100) { const uint32_t t = at(region + 0x80); if (t && room_ours((const char*)host->guest(t))) room = room_kind((const char*)host->guest(t)); else by = "region of the hero"; } }
    for (int k = 0; k < n && !by; ++k) { int r_ = 0; within_interior(p[k], by, &r_); if (r_ && !room) room = r_; if (!k) ci.eye_in = r_ != 0; } memcpy(ci.see[0], p[0], 12); memcpy(ci.see[1], p[1], 12); ci.through = n == 2 && (room == 5 || (room == 2 && !ci.eye_in));/* 5: the wall of the house runs through the room itself (JH_INT_A), the game leaves it out too */ if (room != ci.room) say("CITY: %s, eye %.1f %.1f %.1f", room ? "in a room, drawn here" : "out of the room", p[0][0], p[0][1], p[0][2]); ci.room = room;
    if ((by != nullptr) != ci.inside) say("CITY: %s%s, eye %.1f %.1f %.1f", by ? "inside a building, the game draws it: " : "outside again", by ? by : "", p[0][0], p[0][1], p[0][2]); return by != nullptr;
}
// What the mod tells the host (usm_look_state, usm_render_choice in openusm-main/src/modern/render_choice_api.h), as far as the block of this mod reaches
struct look_state { uint32_t version, size; int32_t style, moved; float offset[2], hour; uint32_t wearing; char suit[32], shooters[32]; float rain, torn, torn_head; uint32_t torn_flags; float face[14]; uint32_t cloth, cloth_n, face_marks; };  // from rain on: build 225. cloth: address in the game
struct look_choice { uint32_t version, size, changes; int32_t remastered, style, strength, dots, offset, ink, level[8], open; };
static const look_state* look_now() { return host->size >= sizeof(usm_host) && host->look ? (const look_state*)host->look() : nullptr; }
static bool light_wanted() { const auto l = look_now(); return l && l->size >= 192 && ((const uint32_t*)l)[45]; }  // usm_look_state_block.hdr
static const look_choice* choice_now() { const auto c = host->size >= sizeof(usm_host) && host->choice ? (const look_choice*)host->choice() : nullptr; return c && c->size >= sizeof(look_choice) - 4 ? c : nullptr; }
#include "figures.inc"
#include "people.inc"
#include "cars.inc"
#include "hitcar.inc"
static void city_picture_begins()  // at the first question of a picture, whichever it is
{
    if (ci.fresh) return; ci.fresh = true; figures_begin(); people_begin(); cars_begin(); const double t = ms(); ci.inside = city_inside();
    if (((ci.pictures & 7) == 0 || !ci.drawn) && state_update(ci.match, (const uint8_t*)host->guest(0), ci.slots)) ++ci.gen; ci.update += ms() - t;
}
static uint32_t omitted, main_city, main_figures; static bool page; static struct { float view[4], cam[16]; uint32_t city; } panel_is[8]; static uint32_t panel_had[8]; static int panel_count;  /* page: the whole view (not a panel) had figures left out but no city: a comic page, the game draws them itself until the city is asked for there again */ static char omitted_names[200];
/* the panels of this picture by their view and camera, as the host groups them. A panel in which nothing of the city was left out in the last picture shows only a figure, laid over the edge of another panel: the game draws it, ours would be cut at that edge */
static int panel_at(uint32_t s) { const float *v = (const float*)host->guest(s + 0x364), *c = (const float*)host->guest(s + 0x14C); int i = 0; while (i < panel_count && (memcmp(panel_is[i].view, v, 16) || memcmp(panel_is[i].cam, c, 64))) ++i; if (i == 8) return -1; if (i == panel_count) { ++panel_count; memcpy(panel_is[i].view, v, 16); memcpy(panel_is[i].cam, c, 64); panel_is[i].city = 0; } return i; }
static void city_counted(uint32_t s) { if (!scene_is_part(s)) { ++main_city; return; } const int i = panel_at(s); if (i >= 0) ++panel_is[i].city; }
static bool panel_city(uint32_t s) { const int i = panel_at(s); return i >= 0 && (panel_is[i].city || panel_had[i]); }  // in this picture
static void omit(const char* n) { if (omitted++ < 4) { if (omitted == 1) *omitted_names = 0; const size_t k = strlen(omitted_names); snprintf(omitted_names + k, sizeof omitted_names - k, " %.40s", n ? n : "?"); } }
struct answer { uint32_t mesh, gen; float m[16]; int r; };
static answer known_part[16384], known_mesh[4096];
// CITY_DUMP=N: for tests, everything of cars and people in picture N of the city: order, places and the values of their shaders
static void dump_mesh(const usm_mesh* m)
{
    if (!m->world || (strncmp(m->name, "vcl_", 4) && _strnicmp(m->name, "ped_", 4))) return; const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; }; char q[900]; const auto w = m->world;
    int n = snprintf(q, sizeof q, "DUMP %x %x %s at %x | %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f | flags %x", m->caller, m->mesh, m->name, (uint32_t)((const uint8_t*)m->world - (const uint8_t*)host->guest(0)), w[3][0], w[3][1], w[3][2], w[0][0], w[0][1], w[0][2], w[2][0], w[2][1], w[2][2], m->params ? at(m->params) : 0);
    if (m->shader_params) if (const uint32_t set = at(m->shader_params)) { uint64_t bits; memcpy(&bits, host->guest(set), 8); for (int i = 0; i < 64 && n < 800; ++i) if (bits >> i & 1) if (const uint32_t v = at(set + 8 + 4 * i)) { if (v < 0x10000 || v > 0x7FFFFFF0) { n += snprintf(q + n, sizeof q - n, " | %d = %x", i, v); continue; } float c[4]; memcpy(c, host->guest(v), 16); n += snprintf(q + n, sizeof q - n, " | %d: %.3g %.3g %.3g %.3g", i, c[0], c[1], c[2], c[3]); } } say("%s", q);
}
static int city_mesh(const usm_mesh* m)
{
    static const double clock_cost = [] { const double a = ms(); for (int i = 0; i < 1000; ++i) ms(); return (ms() - a) / 1000; }();
    if (!ci.live || ci.keep || mode != 2) return 0; const bool timed = !(ci.asks++ & 15) || !ci.fresh; const double t = timed ? ms() : 0; const bool first = !ci.fresh; if (first) city_picture_begins(); static const uint32_t dump = number("CITY_DUMP", 0); if (dump && (ci.pictures == dump || ci.pictures == dump + 1)) dump_mesh(m); if (scene_is_part(m->scene) ? part_is_inside(m->scene) : ci.inside) return 0; static const bool cast = number("CITY_CAST", 0) != 0; static const bool people = number("CITY_PEOPLE", 1) != 0, cars = number("CITY_CARS", 1) != 0; if (const bool part = scene_is_part(m->scene); cast && (part ? panel_city(m->scene) : !page || main_city) && ((people && person_mesh(m)) || (cars && car_mesh(m)) || figure_mesh(m))) { ++ci.taken; main_figures += !part; omit(m->name); return 1; }
    // The state is looked at every eighth picture, that is enough: a thing that shows up or has moved is answered with no and drawn by the game, so nothing is missing
    int r; const uint32_t h = (m->mesh >> 4) * 2654435761u; answer* kp = &known_mesh[h >> 20]; for (int i = 1; i < 6 && kp->mesh && !(kp->mesh == m->mesh) && kp->gen == ci.gen; ++i) kp = &known_mesh[((h >> 20) + i) & 4095]; answer& k = *kp;
    if (k.mesh == m->mesh && k.gen == ci.gen) r = k.r;
    else {
        uint32_t w[3] = {}; if (m->world) memcpy(w, m->world[3], 12); const uint32_t e = ((h ^ (w[0] * 2246822519u + w[1] * 3266489917u + w[2])) * 668265263u) >> 18; answer* pp = &known_part[e];
        for (int i = 1; i < 8 && pp->gen == ci.gen && !(pp->mesh == m->mesh && !memcmp(pp->m, m->world, 64)); ++i) pp = &known_part[(e + i) & 16383]; answer& p = *pp;
        if (m->world && p.mesh == m->mesh && p.gen == ci.gen && !memcmp(p.m, m->world, 64)) r = p.r;
        else {
            ++ci.misses; r = 0; static const bool ring = number("CITY_RING", 0) != 0; if (!ring && !strncmp(m->name, "city_ring", 9)) r = 1; if (!r) for (const char* s : {"sky_", "city_liberty", "oceanmesh", "oj_lodlod"}) if (!strncmp(m->name, s, strlen(s))) { r = 1; break; }
            const uint32_t n = state_name(m->name); if (r || !m->world || !ci.names.count(n)) k = {m->mesh, ci.gen, {}, r};
            else {
                r = state_ours(ci.match, n, &m->world[0][0]);
                if (r) { p.mesh = m->mesh; p.gen = ci.gen; memcpy(p.m, m->world, 64); p.r = r; }  // a no is asked again: the thing may turn back into its place
                else if (ci.turned_told < 12 && !(ci.misses & 255)) { static uint32_t before; const auto q = state_report(ci.match); if (q.turned > before) { ++ci.turned_told; say("CITY turned: %s at %.2f %.2f %.2f, rows %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f", state_last_turned(ci.match), m->world[3][0], m->world[3][1], m->world[3][2], m->world[0][0], m->world[0][1], m->world[0][2], m->world[1][0], m->world[1][1], m->world[1][2], m->world[2][0], m->world[2][1], m->world[2][2]); } before = q.turned; }
            }
        }
    }
    if (r) ++ci.taken, city_counted(m->scene), omit(m->name); else { ++ci.left; if (!ci.told && ci.pictures == 900) { char q[200]; snprintf(q, sizeof q, "%x %s", m->caller, m->name); ++ci.kept[q]; } } if (timed) ci.asked += (ms() - t - clock_cost) * (first ? 1 : 16); return r;
}
static int city_far() { if (!ci.live || ci.keep || mode != 2) return 0; city_picture_begins(); const uint32_t s = scene_now(); return !(scene_is_part(s) ? part_is_inside(s) : ci.inside); }
static const char* city_tell() { static char q[300]; const auto n = state_report(ci.match); snprintf(q, sizeof q, "eye %.2f %.2f %.2f, city %s, live %d, inside %d, regions %u, shown %u, figures %zu, card %.2f ms", ci.eye[0], ci.eye[1], ci.eye[2], ci.drawn ? "drawn" : "not drawn", ci.live, ci.inside, n.regions, n.shown, fi.list.size(), ci.c ? ci.part_ms(ci.c, 1) : 0.0); return q; }  /* no city while it is opened anew (other level or size): asking it ended the game */
// The rule that must never break: what was left out of the game's list in a picture is in the city picture laid over it
static uint32_t laid, holes; static float last_hour, last_rain;
static void hole_picture(const char* name = "hole");
static void veil_draw(IDirect3DDevice9* d);
// The stencil shadows of the game (0x53D5E0) are laid over the finished picture. While our city is in it, all shadows are ours already, and on Linux / AMD the old ones left dark
// crossed stripes on every wall that faces the sun. The game asks 0x921C98 before it draws them; 0x922C5C keeps what the player has chosen (setting DetailedShadows)
static void old_shadows(bool ours)
{
    static int without = 100; static bool off; without = ours ? 0 : std::min(without + 1, 100); uint8_t* on = (uint8_t*)host->guest(0x921C98);
    if (without < 10) { if (*on) { *on = 0; if (!off) { static int told; if (told++ < 3) say("CITY: the old shadows of the game rest"); } } off = true; } else if (off) { *on = *(const uint8_t*)host->guest(0x922C5C); off = false; }
}
static void city_present(IDirect3DDevice9* d)
{
    if (ci.on) old_shadows(laid != 0);
    if (d) veil_draw(d); static const int raw_from = number("CITY_RAW", 0); static int raw_n; if (raw_from && ++raw_n >= raw_from) hole_picture("raw"); static const int look_at = number("CITY_PANEL_SHOTS", 0); static uint32_t panel_n; if (look_at && ci.panel && panel_n++ % look_at == 0) hole_picture("panel");  // for tests
    if (omitted && !laid && ++holes < 100) say("CITY HOLE %u: %u meshes left out (%s), city not laid over | hour %.2f rain %.2f, state %d, %s", holes, omitted, omitted_names, last_hour, last_rain, (int)ci.state, city_tell()), hole_picture();
    if (main_city) page = false; else if (main_figures) page = true; for (int i = 0; i < 8; ++i) panel_had[i] = i < panel_count ? panel_is[i].city : 0; panel_count = 0; omitted = laid = main_city = main_figures = 0; ci.fresh = false; ci.laid_n = 0; ci.panel = false; ci.part_scene = 0;
}
static void city_let_go() { if (ci.scene) ci.scene->Release(); ci.scene = nullptr; if (ci.ps) ci.ps->Release(); ci.ps = nullptr; if (ci.light) ci.light->Release(); ci.light = nullptr; ci.last = nullptr; ci.drawn = false; }
// The picture passes of the mod (light, ink, haze, dots) must not touch the city a second time: the picture is kept before them and put back after them, where nothing of the game stands in front
static void city_passes(int over, const usm_targets* t)
{
    static const int off = number("CITY_MODLOOK", 0); static const float strength = (float)number("CITY_CONTACT", 30) / 100; if (!ci.drawn || !ci.last || off) return; IDirect3DDevice9* d = t->device; IDirect3DSurface9* s;
    if (!over) {
        D3DSURFACE_DESC q; t->color->GetDesc(&q); if (ci.scene && (ci.sw != q.Width || ci.sh != q.Height || ci.sf != q.Format)) { ci.scene->Release(); ci.scene = nullptr; }
        if (!ci.scene) { if (FAILED(d->CreateTexture(q.Width, q.Height, 1, D3DUSAGE_RENDERTARGET, q.Format, D3DPOOL_DEFAULT, &ci.scene, nullptr))) { say("CITY: no copy of the picture"); return; } ci.sw = q.Width; ci.sh = q.Height; ci.sf = q.Format; }
        ci.scene->GetSurfaceLevel(0, &s); d->StretchRect(t->color, nullptr, s, nullptr, D3DTEXF_NONE); s->Release(); return;
    }
    ci.drawn = false; if (!ci.scene) return; IDirect3DTexture9* z = nullptr; if (FAILED(t->depth->GetContainer(IID_IDirect3DTexture9, (void**)&z)) || !z) { static bool told; if (!told) say("CITY: the depth of the scene cannot be read"); told = true; return; }
    if (!ci.ps && FAILED(d->CreatePixelShader((const DWORD*)finish_ps, &ci.ps))) { say("CITY: no finishing shader"); z->Release(); return; }
    IDirect3DSurface9 *rt = nullptr, *ds = nullptr; d->GetRenderTarget(0, &rt); d->GetDepthStencilSurface(&ds); mg.all->Capture();
    d->SetRenderTarget(0, t->color); d->SetDepthStencilSurface(nullptr); d->SetVertexShader(nullptr); d->SetPixelShader(ci.ps); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1); d->SetTexture(0, ci.scene); d->SetTexture(1, ci.last->depth); d->SetTexture(2, z);
    for (DWORD i = 0; i < 3; ++i) for (auto v : std::type_identity_t<const DWORD[6][2]>{{D3DSAMP_MINFILTER, 1}, {D3DSAMP_MAGFILTER, 1}, {D3DSAMP_MIPFILTER, 0}, {D3DSAMP_ADDRESSU, 3}, {D3DSAMP_ADDRESSV, 3}, {D3DSAMP_SRGBTEXTURE, 0}}) d->SetSamplerState(i, (D3DSAMPLERSTATETYPE)v[0], v[1]);
    for (auto v : std::type_identity_t<const DWORD[15][2]>{{D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}, {D3DRS_BLENDOP, D3DBLENDOP_ADD}, {D3DRS_SEPARATEALPHABLENDENABLE, 0}, {D3DRS_ZENABLE, 0}, {D3DRS_ZWRITEENABLE, 0}, {D3DRS_ALPHABLENDENABLE, 1}, {D3DRS_ALPHATESTENABLE, 0}, {D3DRS_CULLMODE, 1}, {D3DRS_COLORWRITEENABLE, 7}, {D3DRS_STENCILENABLE, 0}, {D3DRS_FOGENABLE, 0}, {D3DRS_SCISSORTESTENABLE, 0}, {D3DRS_SRGBWRITEENABLE, 0}, {D3DRS_FILLMODE, D3DFILL_SOLID}}) d->SetRenderState((D3DRENDERSTATETYPE)v[0], v[1]);
    for (int part = 0; part < (ci.panel ? ci.laid_n : 1); ++part) {
    layer* own = ci.panel ? ci.laid_at[part].l : ci.last; if (ci.panel) { d->SetTexture(1, own->depth); d->SetScissorRect(&ci.laid_at[part].r); d->SetRenderState(D3DRS_SCISSORTESTENABLE, 1); }
    float c[6][4] = {{ci.hero[0], ci.hero[1], ci.hero[2], strength}}; double q[4][4]; if (invert(ci.panel ? ci.laid_at[part].clip : ci.clip, q)) for (int i = 0; i < 4; ++i) for (int k = 0; k < 4; ++k) c[1 + i][k] = (float)q[i][k]; else c[0][3] = 0; c[5][0] = 1.0f / ci.sw; c[5][1] = 1.0f / ci.sh; d->SetPixelShaderConstantF(0, c[0], 6);
    const float w = (float)ci.sw, h = (float)ci.sh, v[4][6] = {{-0.5f, -0.5f, 0, 1, 0, 0}, {w - 0.5f, -0.5f, 0, 1, 1, 0}, {-0.5f, h - 0.5f, 0, 1, 0, 1}, {w - 0.5f, h - 0.5f, 0, 1, 1, 1}}; d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, 24);
    own->done->Issue(D3DISSUE_END); }  // the layer is in use until this is through
    if (merge_light && t->size >= sizeof(usm_targets) && t->light && (ci.light || SUCCEEDED(d->CreatePixelShader((const DWORD*)light_ps, &ci.light)))) {  // HDR: the finished city and its light above white, for the last step of the mod
        d->SetTexture(0, nullptr); ci.scene->GetSurfaceLevel(0, &s); d->StretchRect(t->color, nullptr, s, nullptr, D3DTEXF_NONE); s->Release();
        d->SetRenderTarget(0, t->light); d->SetPixelShader(ci.light); d->SetTexture(0, ci.scene); d->SetRenderState(D3DRS_ALPHABLENDENABLE, 0); d->SetRenderState(D3DRS_COLORWRITEENABLE, 15); for (auto v : std::type_identity_t<const DWORD[6][2]>{{D3DSAMP_MINFILTER, 1}, {D3DSAMP_MAGFILTER, 1}, {D3DSAMP_MIPFILTER, 0}, {D3DSAMP_ADDRESSU, 3}, {D3DSAMP_ADDRESSV, 3}, {D3DSAMP_SRGBTEXTURE, 0}}) d->SetSamplerState(3, (D3DSAMPLERSTATETYPE)v[0], v[1]);
        const float w = (float)ci.sw, h = (float)ci.sh, v[4][6] = {{-0.5f, -0.5f, 0, 1, 0, 0}, {w - 0.5f, -0.5f, 0, 1, 1, 0}, {-0.5f, h - 0.5f, 0, 1, 0, 1}, {w - 0.5f, h - 0.5f, 0, 1, 1, 1}};
        for (int part = 0; part < (ci.panel ? ci.laid_n : 1); ++part) { layer* own = ci.panel ? ci.laid_at[part].l : ci.last; if (ci.panel) d->SetScissorRect(&ci.laid_at[part].r); d->SetTexture(1, own->depth); d->SetTexture(3, own->color); d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, 24); own->done->Issue(D3DISSUE_END); }
        d->SetTexture(3, nullptr);
    }
    d->SetTexture(2, nullptr); d->SetRenderTarget(0, rt); d->SetDepthStencilSurface(ds); mg.all->Apply(); if (rt) rt->Release(); if (ds) ds->Release(); z->Release();
}
// Style and levels as the player has them. False: the original graphics, the game draws its own city
static bool city_choice(city_in& in)
{
    static const int fixed = getenv("CITY_STYLE") ? number("CITY_STYLE", 0) : -1; static const bool by_hand = getenv("CITY_PRESET") != nullptr; const auto l = look_now(); const auto c = choice_now(); if ((l && !l->style) || (c && !c->remastered)) return false;
    in.style = fixed >= 0 ? fixed : l && l->style >= 2 && l->style <= 4 ? l->style - 1 : 0; if (c) { in.strength = c->strength / 100.f; in.dots = c->dots / 100.f; in.colour_offset = c->offset / 100.f; in.ink = c->ink / 100.f; }
    if (c && !by_hand && c->changes != choice_seen) { choice_seen = c->changes; auto& v = ci.levels; v.reflections = c->level[0]; v.shadows = c->level[1]; v.distance = c->level[2]; smooth_wanted = c->level[3]; if (ci.state == 2 && v.smoothing != 2 && smooth_wanted != 2) v.smoothing = (uint8_t)smooth_wanted; v.rooms = c->level[4]; v.rain = c->level[5]; v.people = c->level[6]; v.cars = c->level[7]; say("CITY: levels of the player: reflections %d, shadows %d, distance %d, smoothing %d, rooms %d, rain %d, people %d, cars %d, style %d", c->level[0], c->level[1], c->level[2], c->level[3], c->level[4], c->level[5], c->level[6], c->level[7], l ? l->style : -1); }
    return true;
}
// Hour and rain of the mod's running clock (usm_look_state has the hour; CITY_NOW = address of daytime::now(), tests), else the four fixed lights of the game. The ground gets wet in 20 s and dries in 150 s
// A mission or a cut scene runs and time stands: the same places of the game's memory as time_stands() of the mod (daytime.cpp). Scripts pn and sh let the time run on ([DayTime] RunDuring)
static bool time_stands()
{
    const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; };
    if (at(0x970020) & 1) { const uint8_t* p = (const uint8_t*)host->guest(0x96FEB8); if (p[0xE1] || p[0xE2]) return true; }
    const uint32_t missions = at(0x968518), script = missions ? at(missions + 0x40) : 0; if (!script) return false;
    const uint32_t name = at(script + 8); const char* n = name ? (const char*)host->guest(name) : ""; return _strnicmp(n, "pn", 2) && _strnicmp(n, "sh", 2);
}
// How much of a look belongs to an hour, as hour_weights() of the mod. Rain comes and goes at every hour but not in deep night
static float look_share(uint32_t look, float hour)
{
    static const float AT[10] = {-2.75f, 5, 6.25f, 7, 8.5f, 17.5f, 19, 19.75f, 21.25f, 29}; static const uint8_t L[10] = {1, 1, 3, 3, 0, 0, 3, 3, 1, 1}; int i = 1; while (i < 9 && hour > AT[i]) ++i;
    const float x = std::min(std::max((hour - AT[i - 1]) / (AT[i] - AT[i - 1]), 0.0f), 1.0f), t = x * x * (3 - 2 * x); float w[4] = {}; w[L[i - 1]] += 1 - t; w[L[i]] += t; return look == 2 ? 1 - w[1] : w[look];
}
// The four light ramps of the game (0x0095632C) are its own ones: the look is not mixed by the clock of the mod (apply_ramps() writes one mixture into all four)
static bool look_is_pure() { uint32_t r[4]; memcpy(r, host->guest(0x0095632C), 16); return !(r[0] && r[0] == r[1] && r[0] == r[2] && r[0] == r[3]); }
// The first mission sets no look: the game chooses rain when it loads the new game, before the mission runs, and the clock of the mod makes that a rainy noon. It is the storm at night of the original
static bool first_fight()
{
    const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; }; const uint32_t missions = at(0x968518), script = missions ? at(missions + 0x40) : 0, name = script ? at(script + 8) : 0;
    return name && !_stricmp((const char*)host->guest(name), "s01_fathers_pride");
}
static void city_clock(const usm_frame* f, float& hour, float& rain, float& wet, bool& jump)
{
    static const float HOUR[4] = {14, 23, 14, 19.3f}; static const char* const fixed = getenv("CITY_HOUR"); static const uint32_t now = (uint32_t)strtoul(text_or("CITY_NOW", "0"), nullptr, 0); const uint32_t day = f->daytime & 3; hour = HOUR[day]; rain = day == 2 ? 1.0f : 0.0f;
    if (now) { if (const uint32_t p = host->call(now, 0, 0, nullptr)) { float v[3]; memcpy(v, host->guest(p), 12); if (v[0] >= 0 && v[0] <= 24 && v[2] >= 0 && v[2] <= 1) { hour = v[0]; rain = v[2]; } static int told; if (told++ < 2) say("CITY: clock of the mod: hour %.2f, rain %.2f", v[0], v[2]); } }
    else if (const auto l = look_now(); l && l->size >= offsetof(look_state, wearing)) {  // before build 225 the block has no rain: the game's light says yes or no, and it comes and goes in 12 s
        static float amount = -1; static double last; const float s = (float)std::min(std::max(f->time - last, 0.0), 1.0); last = f->time; if (amount < 0) amount = rain; else amount += rain > amount ? std::min(rain - amount, s / 12) : -std::min(amount - rain, s / 12); hour = l->hour; rain = l->size >= offsetof(look_state, torn) ? l->rain : amount;
    }
    // While a mission or a cut scene runs it may set the look of the game; the clock of the mod stands still and says nothing about that. Then the city takes the look's own hour. Without that sign the clock is always right,
    // also while look and clock differ for some time on the way from one to the other. The look of rain of the game is a gloomy evening close to night with lit windows (23:00 fits the original best), not a wet afternoon. Rain of the clock is always mixed with the look of
    // the hour (at most 85 of 100): then the four light ramps of the game are one and the same mixture. A mission sets the look pure
    static const float RAIN_HOUR = getenv("CITY_RAIN_HOUR") ? (float)atof(getenv("CITY_RAIN_HOUR")) : 23.0f; static uint32_t free_look; static bool forced; const bool was = forced;
    if (!time_stands()) { forced = false; free_look = day; } else if (day != free_look || look_share(day, hour) < 0.45f || (day == 2 && (look_is_pure() || first_fight()))) forced = true;
    const bool turned = forced != was; if (forced) hour = day == 2 ? RAIN_HOUR : HOUR[day];
    if (turned) { static uint32_t told; if (told++ < 200) say("CITY: %s, look %u, hour %.2f, rain %.2f", forced ? "a mission or scene sets the time of day" : "back to the clock", day, hour, rain); }
    if (fixed) hour = (float)atof(fixed);
    static float before = -1, ground; static double at; float d = fabsf(hour - before); if (d > 12) d = 24 - d; jump = before < 0 || d > 0.25f || turned; const float s = (float)std::min(f->time - at, 1.0); at = f->time; before = hour;
    if (jump) ground = rain; else ground += rain > ground ? std::min(rain - ground, s / 20) : -std::min(ground - rain, s / 150); wet = ground;
}
// Something the city needs cannot be had, or the renderer refuses a picture: the game draws its own city from the next picture on, and we try again after 2, 4, 8 ... 32 seconds. (Before, the meshes stayed left out
// without a city in their place, in every picture.) CITY_FAIL="N M": for tests, from picture N on M tries fail
static struct { double again; uint32_t in_row; } fail;
static bool city_failed(const usm_frame* f, const char* why)
{
    const uint32_t s = 2u << (fail.in_row < 4 ? fail.in_row : 4); ++fail.in_row; fail.again = f->time + s; ci.live = false; static uint32_t told; if (told++ < 40) say("CITY: %s, the game draws the city itself, next try in %u s", why, s); return false;
}
// This picture has no city, but its meshes are already left out: the last city picture once more, one picture old, instead of a hole
static void city_again(const usm_frame* f, const usm_targets* t) { if (ci.last && ci.last->color && ci.last->depth && mg.w == f->width && mg.h == f->height && mg.ps) { merge_draw(t->device, *ci.last); ++laid; hero_said(); ci.drawn = true; } }
static layer* city_layer(const usm_frame* f, const usm_targets* t, picture& game, picture& c, picture& z)
{
    static int from = -1, times; if (from < 0) { from = 0; if (const char* e = getenv("CITY_FAIL")) sscanf(e, "%d %d", &from, &times); } if (from && ci.pictures >= (uint32_t)from && times > 0) { --times; return nullptr; }
    if (!picture_of(t->depth, game)) return nullptr; layer* l = merge_layer(t->device, f->width, f->height, game.info.format); return l && picture_of(l->color, c) && picture_of(l->depth, z) ? l : nullptr;
}
// The player must not see the old city turn into the new one. If a level is there before the city is ready, its first picture waits (the loading picture stays, up to 15 s); after that, and after every
// failure, the change happens under a short dark fade: 0.25 s down, changed, 0.35 s up
static struct { int step; double at; float dark; bool held; } veil;  // step 1 going down, 2 dark until the city is there, 3 coming up
static void city_hold(const usm_frame* f)
{
    if (veil.held || !(f->hero[0] || f->hero[2])) return; veil.held = true; static const int most = number("CITY_HOLD", 15); if (ci.state == 2) { veil.step = 2; veil.dark = 1; veil.at = ms(); return; }  /* opened in the menu: the first picture of the level comes up out of the dark with the new city */ if (ci.state != 1 || most <= 0) return; const double t = ms();
#ifdef _WIN32
    while (ci.state == 1 && ms() - t < most * 1000.0) { MSG m; PeekMessageA(&m, nullptr, 0, 0, PM_NOREMOVE); Sleep(15); }  // looked at, not taken: the window counts as alive
#else
    while (ci.state == 1 && ms() - t < most * 1000.0) Sleep(15);
#endif
    say("CITY: the loading picture stayed %.1f s longer, the city is %s", (ms() - t) / 1e3, ci.state == 2 ? "ready" : "not ready yet"); if (ci.state == 2) veil.step = 2, veil.dark = 1, veil.at = ms();
}
static double veil_slow() { static const double k = number("CITY_VEIL", 1) == 2 ? 10 : 1; return k; }  // CITY_VEIL=2: ten times slower, to look at it
static bool veil_down()  // true: it is dark, change now
{
    static const bool on = number("CITY_VEIL", 1) != 0; if (!on) return true; if (veil.step == 0 || veil.step == 3) { veil.step = 1; veil.at = ms() - 250 * veil_slow() * veil.dark; say("CITY: fade to the city"); } if (veil.step == 1) { veil.dark = (float)std::min(1.0, (ms() - veil.at) / (250 * veil_slow())); if (veil.dark < 1) return false; veil.step = 2; veil.at = ms(); } return true;
}
static void veil_draw(IDirect3DDevice9* d)  // over the finished picture, at Present
{
    if (veil.step == 0) return; if (veil.step == 1 && ms() - veil.at > 1000 * veil_slow()) veil.step = 3, veil.at = ms(); if (veil.step == 2 && (laid || ms() - veil.at > 2000)) veil.step = 3, veil.at = ms(); if (veil.step == 3) { veil.dark = 1 - (float)((ms() - veil.at) / (350 * veil_slow())); if (veil.dark <= 0) { veil = {0, 0, 0, veil.held}; return; } }
    IDirect3DSurface9 *b = nullptr, *rt = nullptr, *ds = nullptr; IDirect3DStateBlock9* all = nullptr; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b)) || !b) return; if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &all))) { b->Release(); return; } D3DSURFACE_DESC q; b->GetDesc(&q); d->GetRenderTarget(0, &rt); d->GetDepthStencilSurface(&ds);
    const bool scene = SUCCEEDED(d->BeginScene()); d->SetRenderTarget(0, b); d->SetDepthStencilSurface(nullptr); d->SetVertexShader(nullptr); d->SetPixelShader(nullptr); d->SetTexture(0, nullptr); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    for (auto v : std::type_identity_t<const DWORD[14][2]>{{D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}, {D3DRS_BLENDOP, D3DBLENDOP_ADD}, {D3DRS_ZENABLE, 0}, {D3DRS_ZWRITEENABLE, 0}, {D3DRS_ALPHABLENDENABLE, 1}, {D3DRS_ALPHATESTENABLE, 0}, {D3DRS_CULLMODE, 1}, {D3DRS_COLORWRITEENABLE, 7}, {D3DRS_STENCILENABLE, 0}, {D3DRS_FOGENABLE, 0}, {D3DRS_SCISSORTESTENABLE, 0}, {D3DRS_SRGBWRITEENABLE, 0}, {D3DRS_LIGHTING, 0}}) d->SetRenderState((D3DRENDERSTATETYPE)v[0], v[1]);
    for (auto v : std::type_identity_t<const DWORD[4][2]>{{D3DTSS_COLOROP, D3DTOP_SELECTARG1}, {D3DTSS_COLORARG1, D3DTA_DIFFUSE}, {D3DTSS_ALPHAOP, D3DTOP_SELECTARG1}, {D3DTSS_ALPHAARG1, D3DTA_DIFFUSE}}) d->SetTextureStageState(0, (D3DTEXTURESTAGESTATETYPE)v[0], v[1]);
    const float k = veil.dark * veil.dark * (3 - 2 * veil.dark), w = (float)q.Width, h = (float)q.Height; struct { float x, y, z, r; DWORD c; } p[4] = {{-.5f, -.5f, 0, 1}, {w, -.5f, 0, 1}, {-.5f, h, 0, 1}, {w, h, 0, 1}}; for (auto& v : p) v.c = (DWORD)(k * 255 + .5f) << 24 | 0x06070C; d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, p, sizeof p[0]);
    if (scene) d->EndScene(); if (veil_slow() > 1) hole_picture("veil"); d->SetRenderTarget(0, rt); d->SetDepthStencilSurface(ds); all->Apply(); all->Release(); if (rt) rt->Release(); if (ds) ds->Release(); b->Release();
}
static bool city_world(const usm_frame* f, const usm_targets* t)
{
    if (!f->panel) hero_tour(f); ci.drawn = false; const bool asked = ci.fresh; if (asked && ci.live && ci.inside && !f->panel) { memcpy(ci.eye, f->eye, 12); return false; } if (asked && ci.live && !ci.inside && !f->panel && !ci.keep && mode == 2 && !main_city) return false;  /* figures were asked for but nothing of the city: a comic page, not the place for a city */ if (ci.state == 0) { city_in q; city_choice(q); city_start(f->width, f->height); } city_hold(f); if (ci.state != 2) { ci.live = false; return false; }
    if (static const bool by_hand = getenv("CITY_SMOOTH") != nullptr; !by_hand && smooth_wanted >= 0 && smooth_wanted != ci.levels.smoothing) { say("CITY: smoothing %d instead of %d, opened anew", smooth_wanted, ci.levels.smoothing); ci.live = false; city_end(); city_start(f->width, f->height); return false; }
    if ((!ci.live || !asked) && state_update(ci.match, (const uint8_t*)host->guest(0), ci.slots)) ++ci.gen;
    flat_tell = city_tell; city_in in; if (!city_choice(in)) { ci.live = false; return false; }
    picture game, c, z; if (!ci.live) { if (f->time < fail.again) return false; if (ci.w == f->width && ci.h == f->height && !city_layer(f, t, game, c, z)) return city_failed(f, "no picture to draw into"); if (veil_down()) ci.live = true; return false; }  // meshes are left out from the next picture on, never in the middle of one
    if (ci.w != f->width || ci.h != f->height) { ci.live = false; city_end(); city_start(f->width, f->height); return false; }
    layer* l = city_layer(f, t, game, c, z); if (!l) { if (!f->panel) city_again(f, t); return city_failed(f, "no picture to draw into"); }
    bool jump; float hour, rain, wet; city_clock(f, hour, rain, wet, jump); last_hour = hour; last_rain = rain;
    in.size = sizeof in; in.number = f->number; in.width = f->width; in.height = f->height; memcpy(in.clip, f->clip, 64); memcpy(in.eye, f->eye, 12); memcpy(in.offset, f->offset, 8);
    in.seconds = (float)f->time; in.hour = hour; in.rain = rain; in.wet = wet; in.levels = ci.levels; if (ci.room) { in.room = (uint32_t)ci.room; if (ci.room != 4) in.rain = 0, in.wet = 0; } uint32_t words = 0; in.parts = state_bits(ci.match, &words); if (ci.room && ci.through) in.parts = see_through(in.parts, words);
    const float dx = f->eye[0] - ci.eye[0], dy = f->eye[1] - ci.eye[1], dz = f->eye[2] - ci.eye[2]; cars_hand(hour, rain); if (!f->panel) hit_car(f); figures_hand(in, f->panel != 0); in.cut = dx * dx + dy * dy + dz * dz > 400 || jump; if (f->panel) { in.view = f->panel - 1; const float w = (float)f->width, h = (float)f->height; in.rect[0] = f->rect[0] / w; in.rect[1] = f->rect[1] / h; in.rect[2] = f->rect[2] / w; in.rect[3] = f->rect[3] / h; static float eyes[4][3]; float* e = eyes[in.view & 3]; in.cut = jump || (e[0] - f->eye[0]) * (e[0] - f->eye[0]) + (e[1] - f->eye[1]) * (e[1] - f->eye[1]) + (e[2] - f->eye[2]) * (e[2] - f->eye[2]) > 25; memcpy(e, f->eye, 12); } memcpy(ci.eye, f->eye, 12);
    static const double cams = getenv("CITY_CAMERAS") ? atof(getenv("CITY_CAMERAS")) : 0; static double told_at = -9; if (cams && f->time - told_at >= cams) { told_at = f->time; char q[400]; int n = snprintf(q, sizeof q, "CITY camera: eye %.3f %.3f %.3f hour %.2f rain %.2f wet %.2f clip", in.eye[0], in.eye[1], in.eye[2], in.hour, in.rain, in.wet); for (int i = 0; i < 16; ++i) n += snprintf(q + n, sizeof q - n, " %.6g", (&in.clip[0][0])[i]); say("%s", q); }
    const city_picture pc{c.image, c.info.format, c.layout}, pz{z.image, z.info.format, z.layout}; const double t0 = ms();
    if (!ci.part_draw(ci.c, &in, &pc, &pz)) { char why[300]; snprintf(why, sizeof why, "draw: %s", ci.part_error(ci.c)); if (!f->panel) city_again(f, t); return city_failed(f, why); }
    const double q = ms() - t0; ci.call += q; ci.card += ci.part_ms(ci.c, 1); ci.cpu += ci.part_ms(ci.c, 0); ++ci.n; if (!ci.pictures++) say("CITY: first picture, call %.1f ms, layouts %d %d, formats %d %d, eye %.1f %.1f %.1f, hour %.1f", q, c.layout, z.layout, c.info.format, z.info.format, f->eye[0], f->eye[1], f->eye[2], in.hour);
    const RECT part{f->rect[0], f->rect[1], f->rect[2], f->rect[3]}; merge_draw(t->device, *l, false, f->panel ? &part : nullptr); ++laid; if (!f->panel || main_city) hero_said();  /* a page with panels only: whether it gets its look decides the mod as always, else a figure drawn over the edge of its panel is lost */ fail.in_row = 0; ci.last = l; ci.drawn = true; ci.panel = f->panel != 0; if (f->panel && ci.laid_n < 8) { auto& q = ci.laid_at[ci.laid_n++]; q.l = l; memcpy(q.clip, f->clip, 64); q.r = part; } memcpy(ci.clip, f->clip, 64); memcpy(ci.hero, f->hero, 12); return true;
}
static void city_report()
{
    if (!b.wanted && wa.seen) say("WATCH %u pictures looked at, %u over half dark, %u black, %u flat, %u flashes, %u times begun anew", wa.seen, wa.half, wa.black, wa.flat, wa.flash, wa.resets);
    if (ci.match) { const auto q = state_report(ci.match); say("CITY state: regions %u (%u unknown), objects %u, ours %u, shown %u, hidden %u, moved %u, gone %u | asked %u, ours %u, turned %u %s", q.regions, q.regions_unknown, q.objects, q.objects_ours, q.shown, q.hidden, q.moved, q.gone, q.asked, q.ours, q.turned, state_last_turned(ci.match)); }
    if (!ci.n) return; say("CITY %u pictures: call %.3f ms, card %.3f ms, its own processor time %.3f ms, %.1f meshes of the game left out, %.1f kept, questions %.3f ms, of these the state %.3f ms, %.1f asked anew", ci.n, ci.call / ci.n, ci.card / ci.n, ci.cpu / ci.n, (double)ci.taken / ci.n, (double)ci.left / ci.n, ci.asked / ci.n, ci.update / ci.n, (double)ci.misses / ci.n);
    say("CITY cars: %.1f a picture ours, %zu known, %llu met, %.1f loose parts with the game", (double)ca.n / std::max(1u, ci.n), ca.all.size(), (unsigned long long)ca.born, (double)ca.loose / std::max(1u, ci.n)); ca.n = ca.loose = 0;
    say("CITY people: %.1f a picture ours, %zu known, %llu met", (double)pe.n / std::max(1u, ci.n), pe.all.size(), (unsigned long long)pe.born); pe.n = 0; if (fi.n + fi.none + fi.clear) say("CITY figures: %.1f a picture ours, %.1f with the game, %.1f of them see-through", (double)fi.n / ci.n, (double)(fi.none + fi.clear) / ci.n, (double)fi.clear / ci.n); fi.n = fi.none = fi.clear = 0;
    if (!ci.told && !ci.kept.empty()) { ci.told = true; int k = 0; for (auto& i : ci.kept) if (k++ < 60) say("CITY stays: %s x%u", i.first.c_str(), i.second); } ci.call = ci.card = ci.cpu = ci.asked = ci.update = 0; ci.misses = 0; ci.n = ci.taken = ci.left = 0;
}
