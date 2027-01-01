// The city as one big static world: merged corners, materials, draws, lights.
#pragma once
#include <unordered_map>
#include "pack.h"
#include "vk.h"
#include "city_store.h"
#include <map>
#include <array>
#include <cstring>
#include <functional>
struct V3 { float x = 0, y = 0, z = 0; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; } inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; } inline float len(V3 a) { return sqrtf(dot(a, a)); } inline V3 norm(V3 a) { float l = len(a); return l > 1e-12f ? a * (1 / l) : V3{0, 1, 0}; }

enum Class { C_GENERIC, C_BRICK, C_STONE, C_OFFICE, C_SHOPWIN, C_METAL, C_ASPHALT, C_SIDEWALK, C_ROOF, C_SIGN, C_LEAVES, C_WATER, C_CAR, C_FIGURE, C_WOOD, C_BULB, C_GRASS, C_GLASS, C_INK };
struct Vertex { V3 p; float u, v; uint32_t col, nrm, id; };                 // id = material | object << 16, only for moving things; the city takes both from the instance
struct Material { int32_t tex = -1, night = -1; uint32_t cls = 0, flags = 0; float r = 1, g = 1, b = 1, emit = 0; float run[2] = {}; int32_t aux = 0; float room = 0; }; // flags: 1 windows by alpha, 2 two sided, 4 figure outline
struct Inst { float m[12]; V3 c; float r; uint32_t first, count; int voff; uint32_t mat; uint32_t obj; float rank; uint32_t mode, pad; uint32_t dir = 0; float shift = 0; }; // one submesh of one part; same layout in common.glsl
struct Chunk { V3 c; float r; uint32_t first, n; int mode; float small_; };      // up to 64 instances that lie together
static const float ON_GROUND = 4.5f; // Draw::r of the drawn shade below cars and people: comes before all panes, else it darkens a pane through which the ground is seen
struct Draw { uint32_t first, count; V3 c; float r; int mode; int voff = 0; };             // mode 0 solid, 1 with holes, 2 blended onto the surface
struct Light { V3 p; float range; V3 col; float cone; V3 dir; uint32_t kind; }; // kind 0 street lamp, 1 shop window, 2 sign, 3 car
inline bool own_room(const char* n) { static const std::string all = [] { const char* e = getenv("CITY_ROOMS"); return "," + std::string(e ? e : "") + ","; }(); return n && *n && all.find("," + std::string(n) + ",") != std::string::npos; } // rooms of the game that are drawn here, by name of their district
inline bool own_light(const char* n) { return !strncmp(n, "DG_INT_A", 8) || !strncmp(n, "ZG_", 3) || !strncmp(n, "DF_", 3) || !strcmp(n, "QH_INT_A"); } // rooms lit by our lamps alone (looked at and approved so). All others: the light the game has painted into the corners is the base, our lamps, shadows and lines come on top
struct TexInfo { int id = -1; int alpha = 0; float mean[3] = {}; uint32_t w = 0, h = 0; };   // alpha 0 none, 1 holes, 2 soft
struct Part { std::vector<Vertex> v; std::vector<uint32_t> i; };

struct Scene {
    int tinted = 0; uint32_t parts = 0; /* of the store */ std::vector<uint32_t> basis, can; const uint32_t* on = nullptr; /* one bit for each part: shown in the base state of the city (what the viewer draws), can be drawn at all; on: what is shown now */ bool live(uint32_t part1) const { return live(part1, on); } static bool live(uint32_t part1, const uint32_t* on) { return !part1 || !on || (on[(part1 - 1) >> 5] >> ((part1 - 1) & 31) & 1); } /* 1 + number of the part, 0: our own */ std::vector<uint32_t> lightPart, lakePart; std::vector<std::array<V3, 2>> lakeBox; /* least and greatest corner of the water */
    Gpu* g; std::string game, packs; std::unordered_map<uint32_t, std::string> theirs; /* pictures of the player and of other mods: whole path */ void find_theirs(); std::vector<std::string> mods; /* folders with better pictures, the first one wins */ std::shared_ptr<Pack> arena; std::vector<std::shared_ptr<Pack>> keep;
    std::vector<Vertex> cv; std::vector<uint32_t> ci; std::vector<Inst> inst; std::vector<Chunk> chunks;   // the city
    std::string own; /* folder of our own models */ void own_model(const std::string& file, const std::function<void(const Inst&)>& out); void add_store(const std::string& file); std::string state(const std::string& name);  void shores(const std::vector<std::array<float, 4>>& houses, const std::vector<Inst>& tree, const std::function<void(const Inst&)>& out); void triangles(float x, float z, float r, const std::function<void(const Inst&, V3, V3, V3)>& f) const { triangles(x, z, r, f, on); } void triangles(float x, float z, float r, const std::function<void(const Inst&, V3, V3, V3)>& f, const uint32_t* bits) const; /* reads only what stays the same after the opening, so another thread may call it with bits of its own */
    std::vector<Vertex> v; std::vector<uint32_t> idx; std::vector<Material> mats; std::vector<Draw> draws; std::vector<Light> lights; std::vector<Img> images;
    struct Moving { int mat; float speed[2]; std::vector<int> frames; int step, first; }; std::vector<Moving> moving; struct Tube { V3 p; int mat; float u; float k; uint32_t light; }; std::vector<Tube> tubes; // light that follows a running strip of colours
    std::vector<V3> chairs, tables; // of cafes on the pavement
    std::vector<std::array<float, 4>> lakes; void animate(float time); // signs with frames, pictures that run
    std::map<std::string, int> matmap; std::unordered_map<uint32_t, TexInfo> tex; std::unordered_map<uint32_t, std::vector<uint8_t>> ahead; /* files of pictures that another thread has read already */ std::unordered_map<uint32_t, std::array<uint32_t, 2>> ifl; std::unordered_map<uint32_t, Slice> packtex; uint32_t nobj = 1; std::map<int, std::vector<uint32_t>> bucket[3];
    std::map<std::string, std::vector<V3>> where; std::vector<std::pair<V3, std::string>> notes; std::vector<std::array<float, 16>> parked; int lego = 0, unknown = 0, missing = 0, from_mod = 0, from_game = 0, placed = 0;
    void open(Gpu& gpu, const std::string& game_dir);
    void note_textures(const std::shared_ptr<Pack>& p);
    int seaMask = -1; /* picture of the game: where there is sea */ TexInfo texture(uint32_t hash);
    int material(const SrcSection& s);
    void add_mesh(const SrcMesh& m, const float* mat, bool one_object, const char* only_skip = nullptr);
    void find_parked();
    static constexpr size_t MATS = 65536; /* a corner has 16 bits for it */ int add_material(const Material& m) { if (mats.size() >= MATS) return 0; mats.push_back(m); return (int)mats.size() - 1; }
    // moving things: a box of corners at the end of the buffer
};
uint32_t oct(V3 n);
