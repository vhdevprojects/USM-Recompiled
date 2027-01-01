// What flies and burns around a costume: the flame of a burning skull, sparks of broken armour, scraps of cloth and splinters of metal. Free strands of the living suits: struct Strands, bent by fig.comp like a figure.
// Cast calls begin(), then burn() / torn() for each figure, then end(). Flames and sparks are light: drawn after the smoothing, before the bloom. Scraps and splinters are solid: they take light, shadow and rain like everything else.
#pragma once
#include "damage.h"
#include "render.h"
struct Strands { // corners of strands_*.fig at rest; the thickness of each follows from how far the openings are, so it is made anew for each picture
    struct Corner { V3 mid, out; float radius, along, row; int number; }; struct End { V3 p{}; uint8_t bone[4]{}, weight[4]{}; bool there = false; }; std::vector<Corner> corner; std::vector<std::array<End, 2>> ends;
    void read(const uint8_t* corners, const std::vector<Vertex>& v);          // corners: 36 bytes each, as in the file
    void bend(float* moves, const Damage::Slot& s, const float* pose, V3 eye, float pix) const; // moves: 8 floats a corner (fig.comp), pose: matrices in the world
};
struct Fx {
    static constexpr int PIECES = 72, PIECE = 192, ROOM = 9000; // solid pieces at once, corners of one, corners of the light in one picture
    Fx(Renderer& r_, Scene& s_, const std::string& d) : r(r_), s(s_), dir(d) {}
    void start(); void begin(float seconds, float dt); void end();
    bool burns(const std::string& model) const { return styles.count(model) != 0; }
    void burn(uint32_t id, const std::string& model, const float* pose, int picture); // bones in the world, three rows of four for each
    void torn(Damage::Slot& s, const float* pose);                                    // sparks, scraps, splinters
    int corners = 0; double ms = 0;                                                   // of the last picture
private:
    struct Corner { V3 p; float u, v; uint32_t col, core; float kind, more; }; // kind 0 flame, 1 soft light, 2 spark (more: seed + phase)
    struct Style { V3 core, edge, tip; float height = 1, head[11] = {}; bool own = false; }; struct Head { V3 at{}, speed{}; float seen = 0; bool known = false, now = false; }; struct Place { float level; V3 p, n; uint8_t bone[4], weight[4]; uint8_t col[4]; };
    struct Piece { V3 p{}, v{}; float t = -1, wait = 0, live = 1, size = .03f, a = 0, b = 0; bool metal = false; const Place* from = nullptr; uint32_t owner = 0; uint8_t col[3]{}; bool out = false; };
    Renderer& r; Scene& s; std::string dir; std::map<std::string, Style> styles; std::map<uint32_t, Head> heads; std::map<std::string, std::vector<Place>> places; std::vector<Corner> list; Buf ring, solid; VkPipeline pipe = 0; int shapes = -1; float time = 0, dt = 0, clock = 0, night = 0; Piece piece[PIECES]; uint32_t vfirst = 0, solidAt = 0; int mat0 = 0; size_t mover = 0; std::vector<Vertex> body; bool flying = false; uint32_t count = 0;
    void disc(V3 at, float size, V3 col, float strength); void draw(VkCommandBuffer cb, int frame, bool mirror); void shape(Piece& p, int k);
};
