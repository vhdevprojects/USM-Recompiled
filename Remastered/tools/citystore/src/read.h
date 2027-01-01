// read.h: the packs of the game as they are on disk (reading only)
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct bytes {
    std::vector<uint8_t> b;
    uint32_t u(uint64_t o) const { uint32_t v = 0; if (o + 4 <= b.size()) memcpy(&v, &b[o], 4); return v; }
    uint16_t w(uint64_t o) const { uint16_t v = 0; if (o + 2 <= b.size()) memcpy(&v, &b[o], 2); return v; }
    float    f(uint64_t o) const { float v = 0; if (o + 4 <= b.size()) memcpy(&v, &b[o], 4); return v; }
    uint8_t  c(uint64_t o) const { return o < b.size() ? b[o] : 0; }
    std::string s(uint64_t o, uint32_t n = 28) const { std::string r; for (uint32_t i = 0; i < n && c(o + i); ++i) r += (char)tolower(c(o + i)); return r; }  // text of a fixed string (its number stands 4 before)
};
struct entry { uint32_t hash, type, off, size; };
struct pack_file : bytes {
    std::string name; uint32_t index = 0;
    std::vector<entry> res, tex, meshfile, matfile;
    struct mesh_ref { uint32_t file, at; }; std::unordered_map<uint32_t, mesh_ref> mesh;      // number of the name -> place
    struct mat_ref { uint32_t file, at; }; std::unordered_map<uint32_t, mat_ref> mat;
    std::unordered_map<uint32_t, uint32_t> tex_by;
    bool open(const std::string& dir, const std::string& n);
};
uint32_t name_hash(const std::string& s);

struct piece { float p[3]; uint32_t angle, flags, group, over[4]; uint32_t mesh_hash; uint32_t at; };
struct placed { uint32_t mesh_hash; float m[16]; uint32_t owner, flags, ext, cls; bool capsule; float cap[3]; uint32_t entity; };  // entity: number of the name of the whole object
struct lamp { float m[16]; uint32_t at, owner, object_flags; const pack_file* from; uint32_t texture; std::string texture_name; };  // at: place of the light's own numbers
struct scene {
    std::vector<lamp> lamps; uint32_t lamps_lost = 0;
    uint32_t objects = 0, no_mesh = 0, clones = 0, clones_missing = 0, odd = 0, parents_guessed = 0, matrix_guessed = 0, regions_more = 0, frame_maps = 0, triggers = 0; bool whole = false;
    std::vector<uint32_t> group_of_region_mesh;          // number of region meshes = size
    std::vector<float> distance_sq; std::vector<float> centre;
    std::vector<piece> pieces; std::vector<uint32_t> lego_mats;
    std::vector<placed> placed_;
    void miss(int why, const std::string& pack, uint32_t cls, uint32_t f8) { ++odd; if (getenv("ODD")) printf("odd %d %s class %u object %u shared %u\n", why, pack.c_str(), cls, objects - 1, f8); }
};
scene read_scene(const pack_file& p, const pack_file& arena);
