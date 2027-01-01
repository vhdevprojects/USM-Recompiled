// Battle damage of the worn costume: which pictures it needs, how far it is torn, and the numbers for damage.glsl. The files: characters\FORMAT.md, "Battle damage of the costumes".
// The pictures of a costume are read by a thread as soon as a figure wears it (CastIn::suit), handed to the card one in each picture, and given back when the figure wears something else.
#pragma once
#include "vk.h"
#include <atomic>
#include <map>
#include <memory>
#include <thread>
struct TornGpu { float body[4], head[4], how[4], how2[4], mass[4], mass_head[4], gloss[4], line[4]; int32_t pic[24]; uint32_t spot_at, rest_at, part, pad; uint64_t spots, pad2; }; // damage.glsl, Torn
static_assert(sizeof(TornGpu) == 256);
struct Damage {
    static constexpr int SLOTS = 4, PICS = 23; static constexpr uint64_t PLENTY = 50ull << 20; // figures that can be torn at once (the game has one player); above PLENTY the pictures of the loose pieces are halved
    enum Kind { NONE, CLOTH, MIXED, ARMOR, LIVING };
    struct Rules { float open = .5f, open_head = .6f, close = 1.3f, head_from = .49f, head_side = 99, lip = .0075f; int face_from = 3; bool helmet = false, sparks = false; int scraps = 3; float swing = 0, piece[3] = {-1, 0, 0}; /* colour of splinters */ float mass[3] = {.24f, .24f, .33f}, mass_head[3] = {-1, 0, 0}, gloss[3] = {.72f, .74f, .82f}, line[3] = {.933f, .949f, 1}; };
    struct Slot { // one worn costume
        uint32_t id = 0; std::string suit, face; Kind kind = NONE; Rules rule; bool may_face = true; Img img[PICS]; int pic[PICS]; std::vector<uint8_t> file[PICS]; std::thread reader; std::atomic<int> state{0}; /* 0 free, 1 being read, 2 on the way to the card, 3 ready, 4 stays whole */ int next = 0; uint64_t bytes = 0, full = 0; bool halved = false;
        float body = 0, head = 0; int target = 0; bool fresh = true, closing = false; float open_b[3] = {}, open_h[3] = {}, unseen = 0; bool seen = false; uint64_t last_part = 0;
        int start = 0; /* something comes off now: 1..3 cloth, 12, 13 metal; fx.cpp takes it */ bool whips = false, wild = false; float since = 9, shaken = 0, wave = 0, pause = .4f; int wanted = 0; struct Spark { float t = -1, seed = 0; int place = -1; } spark[2]; std::string strands, strandLook; // sparks; free strands of a living suit
        bool torn() const { return state == 3 && (open_b[0] > 0 || open_h[0] > 0); }
        bool shows_face() const { return torn() && may_face && rule.face_from <= 3 && open_h[rule.face_from - 1] > 0; }
    };
    struct Want { const char* suit; float level, level_head; uint32_t flags; }; // see CastIn
    Damage(Gpu& g_, const std::string& d) : g(g_), dir(d) {} ~Damage();
    Slot* follow(uint32_t id, const Want& w, float dt); // each picture for each figure with a costume; nullptr: none or no slot free
    void end(float dt);                                 // after the last follow of a picture
    void record(VkCommandBuffer cb);                    // copies what is on the way to the card
    void fill(const Slot& s, TornGpu& t, float seconds) const; int number(const Slot* s) const { return int(s - slot); }
    bool busy() const { for (auto& s : slot) if (s.state == 1 || s.state == 2) return true; return false; } // pictures still on their way
    Slot slot[SLOTS];
private:
    Gpu& g; std::string dir; struct Suit { std::string text; bool face = true; float line[3] = {-1, 0, 0}, mass[3] = {-1, 0, 0}, gloss[3] = {1, 1, 1}; }; std::map<std::string, Suit> suits; bool listed = false; std::map<std::string, bool> missing;
    struct Copy { Buf from; VkImage to; uint32_t w, h; std::vector<uint64_t> off; }; std::vector<Copy> copies; struct Old { int wait; Buf b; Img i; }; std::vector<Old> old;
    bool start(Slot& s, uint32_t id, const char* suit); void clear(Slot& s); void step(Slot& s); void read(Slot& s, std::vector<std::string> names);
};
