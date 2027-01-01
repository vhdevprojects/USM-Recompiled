// Reads the original packs of the game (PCPACK) directly: directory, meshes (PCM), materials, textures, placed objects.
#pragma once
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct Slice { const uint8_t* p = nullptr; uint32_t size = 0; };

struct Pack {
    struct Entry { uint32_t hash, type, off, size; };
    std::string name;
    std::vector<uint8_t> b;
    std::vector<Entry> res, tex, meshfile, matfile, skel, anim;
    uint32_t base = 0;
    uint32_t u(uint32_t o) const { uint32_t v; memcpy(&v, &b[o], 4); return v; }
    uint16_t w(uint32_t o) const { uint16_t v; memcpy(&v, &b[o], 2); return v; }
    float f(uint32_t o) const { float v; memcpy(&v, &b[o], 4); return v; }
    const Entry* mesh(uint32_t h) const { for (auto& e : meshfile) if (e.hash == h) return &e; return nullptr; }
};

uint32_t name_hash(const std::string& s);
void dict_load(const std::string& packs);
const char* dict(uint32_t h);                       // nullptr = unknown
std::shared_ptr<Pack> pack_open(const std::string& packs, const std::string& name);

struct SrcSection {
    uint32_t tint = 0xffffff; std::string mat, shader, tex, tex2;             // lower case
    uint32_t stride = 0;
    std::vector<float> pos, uv, uv2, nrm;           // 3,2,2,3 per corner
    std::vector<uint32_t> col;
    std::vector<uint8_t> bone; std::vector<float> weight; // 4 per corner, figures only
    std::vector<uint32_t> idx;
};
struct SrcMesh { std::string name; std::vector<SrcSection> secs; float center[3], radius; int nlods = 0, nbones = 0; std::vector<float> bones; };
// all meshes of one mesh file
std::vector<SrcMesh> mesh_read(const Pack& p, const Pack::Entry& e);

struct Placed { std::string mesh; float m[16]; const Pack* from; uint32_t over[4] = {}; };  // over: other material for the material whose name starts with the digit k
std::vector<Placed> placed_objects(const Pack& district, const Pack& arena);
struct MatInfo { std::string name, shader, tex, tex2; uint32_t tint = 0xffffff; };
uint32_t mat_tint(const Pack& p, uint32_t mat, const std::string& shader); // colour of a simple material in the light, 0xrrggbb
const std::unordered_map<uint32_t, MatInfo>& pack_materials(const Pack& p);         // by hash of the name
// the "lego" pieces of a district: ground floors, pavement corners, trees, canopies, roof things, rubbish
struct Lego { std::string mesh; const Pack* from; float p[3]; int angle; uint32_t over[4]; };
std::vector<Lego> lego_pieces(const Pack& district, const Pack& arena, const std::unordered_map<uint32_t, std::string>& names, const std::unordered_map<uint32_t, std::string>& arena_names);
