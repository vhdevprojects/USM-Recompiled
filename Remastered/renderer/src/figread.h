// Checks for the files of the figures (characters\FORMAT.md): .fig, .look and .dds. No graphics, no exceptions; every fault is printed once and gives false.
// After figCheck() all places in the file are known to lie inside it, so the reader may use them without checking again.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>
#include "usm_replace.h"
namespace figread {
using Bytes = std::vector<uint8_t>;
inline bool load(const std::string& f, Bytes& b) { b.clear(); FILE* h = fopen(usm_over(f).c_str(), "rb"); if (!h) return false; fseek(h, 0, SEEK_END); long n = ftell(h); fseek(h, 0, SEEK_SET); if (n > 0 && n < 512 << 20) { b.resize((size_t)n); if (fread(b.data(), 1, b.size(), h) != b.size()) b.clear(); } fclose(h); return !b.empty(); }
template <class T> inline T at(const Bytes& b, uint64_t o) { T x{}; if (o + sizeof x <= b.size()) memcpy(&x, &b[(size_t)o], sizeof x); return x; }
enum { MAXBONES = 256, MAXSECTIONS = 255, MAXSHAPES = 1024, MAXCORNERS = 400000 };

inline bool figCheck(const Bytes& b, const std::string& name) {
    auto bad = [&](const char* w, long long v) { printf("figure %s: %s (%lld)\n", name.c_str(), w, v); return false; };
    auto u = [&](uint64_t o) { return at<uint32_t>(b, o); }; auto fl = [&](uint64_t o) { return at<float>(b, o); }; auto in = [&](uint64_t o, uint64_t n) { return o <= b.size() && n <= b.size() - o; };
    if (b.size() < 128) return bad("file missing or too short, bytes", (long long)b.size()); if (u(0) != 0x31474946) return bad("not a FIG file", u(0)); if (u(4) != 1) return bad("version not known", u(4));
    uint32_t nb = u(8), ns = u(12), nl = u(16), nsh = u(20); if (!nb || nb > MAXBONES) return bad("too many bones or none", nb); if (!ns || ns > MAXSECTIONS) return bad("too many sections or none", ns); if (!nl || nl > 4) return bad("number of steps", nl); if (nsh > MAXSHAPES) return bad("too many face shapes", nsh);
    for (int i = 28; i < 60; i += 4) if (!std::isfinite(fl(i)) || fabsf(fl(i)) > 1000) return bad("size is no sensible number, byte", i);
    if (!in(u(60), nb * 48ull)) return bad("bones outside the file", u(60)); if (!in(u(64), ns * 40ull)) return bad("sections outside the file", u(64)); if (!in(u(68), nl * 64ull)) return bad("steps outside the file", u(68)); for (uint32_t i = 0; i < nb * 12; i++) if (!std::isfinite(fl(u(60) + i * 4ull))) return bad("rest matrix is no number, bone", i / 12);
    for (uint32_t k = 0; k < nl; k++) {
        uint64_t o = u(68) + k * 64ull; uint32_t nv = u(o), ni = u(o + 4), ib = u(o + 8), nd = u(o + 24), os = u(o + 28); uint64_t ov = u(o + 12), oi = u(o + 16), od = u(o + 20);
        if (!nv || nv > MAXCORNERS) return bad("corners of a step", nv); if (!ni || ni % 3) return bad("indices of a step", ni); if (ib != 2 && ib != 4) return bad("bytes for an index", ib); if (nd > 4096) return bad("draws of a step", nd);
        if (!in(ov, nv * 36ull)) return bad("corners outside the file, step", k); if (!in(oi, (uint64_t)ni * ib)) return bad("indices outside the file, step", k); if (!in(od, nd * 12ull)) return bad("draws outside the file, step", k);
        for (uint32_t i = 0; i < nv; i++) { const uint8_t* c = &b[(size_t)(ov + i * 36ull)]; float t[2]; memcpy(t, c + 16, 8); if (!std::isfinite(t[0]) || !std::isfinite(t[1])) return bad("texture place is no number, corner", i); int s = 0; for (int j = 0; j < 4; j++) { s += c[32 + j]; if (c[32 + j] && c[28 + j] >= nb) return bad("bone does not exist", c[28 + j]); } if (s != 255) return bad("weights do not add up, corner", i); }
        for (uint32_t i = 0; i < ni; i++) { uint32_t x = ib == 2 ? at<uint16_t>(b, oi + i * 2ull) : u(oi + i * 4ull); if (x >= nv) return bad("index past the last corner", x); }
        for (uint32_t i = 0; i < nd; i++) { uint32_t s = u(od + i * 12ull), f = u(od + i * 12ull + 4), n = u(od + i * 12ull + 8); if (s >= ns) return bad("draw of a section that does not exist", s); if ((uint64_t)f + n > ni || n % 3) return bad("draw past the last index", f); }
        if (os && nsh) { if (!in(os, nsh * 8ull)) return bad("face shapes outside the file, step", k); for (uint32_t i = 0; i < nsh; i++) { uint64_t so = u(os + i * 8ull); uint32_t sn = u(os + i * 8ull + 4); if (!sn) continue; if (sn > nv || !in(so, sn * 16ull)) return bad("face shape outside the file", i); for (uint32_t j = 0; j < sn; j++) if (u(so + j * 16ull) >= nv) return bad("face shape moves a corner that does not exist", i); } }
    }
    return true;
}

struct Dds { uint32_t w = 0, h = 0, mips = 0, format = 0; int block = 0, texel = 0; std::vector<uint64_t> off; uint64_t size = 0; }; // block: bytes of 4x4 texels, 0 = not packed, then texel bytes; pixels start at byte 148
inline bool ddsCheck(const Bytes& b, const std::string& name, Dds& d) {
    auto bad = [&](const char* w, long long v) { printf("picture %s: %s (%lld)\n", name.c_str(), w, v); return false; }; auto u = [&](uint64_t o) { return at<uint32_t>(b, o); };
    if (b.size() < 148) return bad("file missing or too short, bytes", (long long)b.size()); if (u(0) != 0x20534444 || u(84) != 0x30315844) return bad("not a DDS file with DX10 header", u(0));
    d.h = u(12); d.w = u(16); d.mips = u(28) ? u(28) : 1; d.format = u(128); d.block = d.texel = 0; d.off.clear(); d.size = 0; if (!d.w || !d.h || d.w > 16384 || d.h > 16384) return bad("size", d.w > d.h ? d.w : d.h);
    switch (d.format) { case 71: case 80: d.block = 8; break; case 77: case 83: case 98: d.block = 16; break; case 28: case 87: d.texel = 4; break; case 61: d.texel = 1; break; case 49: d.texel = 2; break; default: return bad("format not known", d.format); }
    uint32_t most = 1; while ((d.w | d.h) >> most) most++; if (d.mips > most) return bad("too many smaller sizes", d.mips); for (uint32_t i = 0; i < d.mips; i++) { uint64_t W = d.w >> i ? d.w >> i : 1, H = d.h >> i ? d.h >> i : 1; d.off.push_back(d.size); d.size += d.block ? (W + 3) / 4 * ((H + 3) / 4) * d.block : W * H * d.texel; }
    if (148 + d.size > b.size()) return bad("cut off, bytes missing", (long long)(148 + d.size - b.size())); return true;
}

// Pictures of figures out of other mods: mods\<mod>\characters\pictures\<the name it has here>.dds, found once by Scene::find_theirs. Besides our own kind (DX10 header) the
// three common kinds of paint programs are taken: DXT1, DXT5, 32 bit. A picture that cannot be read is named in the log and ours stays.
inline std::unordered_map<std::string, std::string>& theirs() { static std::unordered_map<std::string, std::string> t; return t; }
inline bool common(Bytes& b) {
    auto u = [&](uint64_t o) { return at<uint32_t>(b, o); }; if (b.size() < 128 || u(0) != 0x20534444) return false; const uint32_t code = u(84); if (code == 0x30315844) return true; uint32_t f = 0;
    if (u(80) & 4) f = code == 0x31545844 ? 71 : code == 0x35545844 ? 77 : 0; else if (u(88) == 32) f = u(92) == 0xff0000 ? 87 : u(92) == 0xff ? 28 : 0; if (!f) return false;
    if (f == 87) { for (size_t i = 128; i + 4 <= b.size(); i += 4) std::swap(b[i], b[i + 2]); f = 28; } const uint32_t more[5] = {f, 3, 0, 1, 0}, dx10 = 0x30315844, four = 4; memcpy(&b[84], &dx10, 4); memcpy(&b[80], &four, 4); b.insert(b.begin() + 128, (const uint8_t*)more, (const uint8_t*)more + 20); return true;
}
inline bool picture(const std::string& dir, const std::string& name, Bytes& b) {
    if (auto i = theirs().find(name); i != theirs().end()) { Dds d; if (load(i->second, b) && common(b) && ddsCheck(b, i->second, d)) return true; printf("figure picture of a mod cannot be used: %s\n", i->second.c_str()); }
    return load(dir + "pictures/" + name + ".dds", b);
}
inline std::string lookFile(const std::string& dir, const std::string& name) { auto i = theirs().find("look:" + name); return i != theirs().end() ? i->second : dir + "looks/" + name + ".look"; }  // mods\<mod>\characters\looks: other materials for a figure
struct Section { bool set = false; int shade = 0, base = 0, sheen = 0; std::string picture, line, sign, lens, area, ink; float light = 1; bool cut = false, arms = false, damagePlace = true; };
struct LookFile { std::vector<Section> s; float web[9] = {}, lens[8] = {}, line[2] = {-.0016f, .0032f}, sheen = 0, head[2] = {}, living[10] = {}; std::string mesh, face, damage; int skipped = 0; };
inline bool lookRead(const Bytes& b, const std::string& name, size_t sections, LookFile& L) { // sections: number in the mesh; keys and lines that are not known are counted and skipped
    L = LookFile(); L.s.resize(sections); std::vector<std::string> v; std::string x; bool first = true; int lost = 0;
    auto safe = [](const std::string& q) { return !q.empty() && q.size() < 128 && q.find_first_of("/\\:") == std::string::npos && q.find("..") == std::string::npos; }; // names only, never a path
    for (size_t i = 0; i <= b.size(); i++) { char c = i < b.size() ? (char)b[i] : '\n'; if (c != '\n' && c != ' ' && c != '\t' && c != '\r') { x += c; continue; } if (!x.empty()) v.push_back(x), x.clear(); if (c != '\n') continue; if (v.empty()) continue;
        if (first) { first = false; if (v[0] != "LOOK1") { printf("look %s: not a LOOK1 file\n", name.c_str()); return false; } v.clear(); continue; }
        if (v[0] == "mesh" && v.size() > 1) L.mesh = v[1];
        else if (v[0] == "section" && v.size() >= 6) { unsigned long n = strtoul(v[1].c_str(), 0, 10); if (n >= sections) { lost++; v.clear(); continue; } Section& s = L.s[n]; s.set = true; s.shade = atoi(v[2].c_str()); s.base = atoi(v[3].c_str()); s.sheen = atoi(v[4].c_str()); if (safe(v[5])) s.picture = v[5];
            for (size_t j = 6; j < v.size(); j++) { size_t e = v[j].find('='); std::string k = v[j].substr(0, e), w = e == std::string::npos ? "" : v[j].substr(e + 1); std::string* t = k == "line" ? &s.line : k == "sign" ? &s.sign : k == "lens" ? &s.lens : k == "area" ? &s.area : k == "ink" ? &s.ink : nullptr; if (t) { if (safe(w)) *t = w; } else if (k == "light") { float f = strtof(w.c_str(), 0); s.light = f > .1f && f < 5 ? f : 1; } else if (k == "cut") s.cut = w == "1"; else if (k == "arms") s.arms = w == "1"; else if (k == "at") s.damagePlace = w != "own"; else L.skipped++; } }
        else if (v[0] == "option" && v.size() > 2) { const std::string& k = v[1]; if (k == "face") { if (safe(v[2])) L.face = v[2]; } else if (k == "damage") { if (safe(v[2])) L.damage = v[2]; } else { float* t = k == "web" ? L.web : k == "lens" ? L.lens : k == "line" ? L.line : k == "sheen" ? &L.sheen : k == "head" ? L.head : k == "living" ? L.living : nullptr; size_t n = k == "web" ? 9 : k == "lens" ? 8 : k == "living" ? 10 : k == "sheen" ? 1 : 2; if (!t) L.skipped++; for (size_t i_ = 0; t && i_ < n && i_ + 2 < v.size(); i_++) { float f = strtof(v[i_ + 2].c_str(), 0); t[i_] = std::isfinite(f) ? f : 0; } } }
        else L.skipped++;
        v.clear(); }
    if (first) { printf("look %s: file missing or empty\n", name.c_str()); return false; } if (lost) printf("look %s: %d lines for sections the mesh does not have\n", name.c_str(), lost); int none = 0; for (auto& s : L.s) none += !s.set; if (none == (int)sections) { printf("look %s: no section at all\n", name.c_str()); return false; } if (none) printf("look %s: %d sections of the mesh have no material\n", name.c_str(), none);
    if (!(L.line[1] > L.line[0])) L.line[0] = -.0016f, L.line[1] = .0032f; return true;
}
}
