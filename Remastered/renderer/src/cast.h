// Everything that moves and belongs to the game: heroes, enemies, people, vehicles. The game says which model, where it stands, how it is posed and
// what state it is in, once for each picture; this part only draws. It keeps no rules of its own: no walking, no stopping, no collisions.
//   cast.begin(); cast.put(a) for each thing; cast.end(seconds);  then Renderer::render
// A thing keeps its id over the pictures. What is not put any more disappears; its places are used again.
#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include "crowd.h"
#include "damage.h"
#include "fx.h"
#include "cloth.h"
struct CastIn {
    uint32_t id = 0;               // the same for the same thing in every picture (address of the object in the game); 0 is not allowed
    const char* model = "";        // "v08": a figure (figs\v08.fig); "car:taxi", "car:mod3": a car of our kinds; "special:helicarrier": a special vehicle; "person:123": a passer-by with this code (people\walk\people_colours.h)
    const char* look = nullptr;    // materials of a figure when they are not those of the model (costumes that share a mesh)
    float world[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; // model -> world, three rows of four
    const float* pose = nullptr;   // figures: skin matrices (three rows of four for each bone, numbered like the bones of the mesh in the game). 0 = rest pose
    uint32_t bones = 0;            // how many matrices pose holds
    uint64_t blocks = ~0ull;       // figures made of building blocks: one bit for each block that is shown
    const float* face = nullptr; uint32_t faces = 0; // weights of the face shapes, numbered like in the game (0 = rest)
    float paint[3] = {-1, 0, 0};   // private cars: colour in linear light; below 0 = as built
    float speed = 0;               // vehicles: metres a second, forwards positive; turns the wheels
    float steer = 0;               // vehicles: angle of the front wheels, radians, left positive
    uint32_t lamps = 0;            // vehicles: 1 headlamps, 2 brake, 4 left, 8 right, 16 reverse, 32 emergency
    uint32_t damage = 0;           // vehicles: 0 whole, 1 dented, 2 wrecked
    float ground = 0;              // figures: height of the ground below, used with state 16
    const char* suit = nullptr;    // the player's costume as damage\\suits.txt names it ("spider-man_2099" ...), for battle damage. Give it also while he is unhurt: its pictures are read then. 0 = cannot be torn
    float torn = 0, torn_head = -1; // how torn, 0..3. torn_head below 0: torn is the level the game wants and Cast opens and closes in the times of the costume. Otherwise both are taken as they are (battle_damage::level(false), level(true))
    uint32_t torn_flags = 0;       // 1 closing (only with torn_head), 2 nobody may see his face, 4 at once (loading, cutscene, photo), 8 a living suit throws its strands out (Carnage in his rage) though it is whole
    uint32_t state = 0;            // bits 8 to 10: 0 to 6, step of the marks on the bare face (only with 32; the mod's face_expression, g_now.marks); 64 the burning skull does not burn; 32 without the mask (only costumes named in unmasked.txt): Peter's head, face holds his moods then (faces 15: 0 unused, 1 calm, 2 focus, 3 fight, 4 strike, 5 hit, 6 hit_2, 7 smile, 8 grin, 9 tired, 10 breath, 11 blink, 12 left, 13 right, 14 down); 16 stands or walks on the ground: gets a contact shade; 1 lamps on, 2 stands on its wheels (height and slope come from the road), 4 blinks or siren, 8 walks (passers-by without a pose of the game: steps follow speed)
    const float* cloth = nullptr; uint32_t cloth_n = 0; // a coat or cape that hangs loose: the corners of the old piece as motion::cloth_buffer gives them for this picture, 16 floats each (place, normal, texture, 4 bones of the piece, 4 weights), and how many. 0 = the piece follows the bones. Only models with a file in cloth\\ use it
    const char* attach[4] = {};    // figures that move with this one, on the same bones: "web_homemade" (web shooters; attach.txt knows the size for each costume) or the name of any .fig with the bones of this one. What is not loaded yet is left out, the figure is drawn at once
};
struct Cast {
    static constexpr uint32_t ROOM = 1500000, BONES = 40000, MODELV = 2600000, SHAPED = 6 * 40000;  // corners bent in one picture, matrices in one picture, corners of all loaded models, corners with face shapes in one picture
    struct Level { uint32_t src = 0, nv = 0, first = 0, skin = 0; struct D { uint32_t section, first, count; }; std::vector<D> d; struct Move { uint32_t v; int16_t m[3]; int8_t n[3], s[3]; }; std::vector<std::vector<Move>> shape; };
    struct Fig { bool ok = false; uint32_t bones = 0; float rad = 1.2f, most = 0; std::vector<uint16_t> block, kind; bool spots = false, below = false; /* has a head below its own mask */ Level l[4]; int n = 0; float area = 1; std::shared_ptr<Cloth> cloth; std::shared_ptr<Strands> ways; /* free strands: bent anew in each picture */ int hem = -1; /* section in the colour of the costume */ };
    struct Look { int base = -1; };
    struct Thing { std::string model; size_t mover = 0; uint32_t obj = 0; int look = -1; Fig* fig = nullptr; bool car = false, seen = false; size_t blob = 0; /* mover of the contact shade */ int person = -1; std::vector<size_t> all; float far_ = 0; std::vector<float> then; /* matrices of the last picture */ };
    Renderer& r; Scene& s; Props& props; Crowd& crowd; std::string dir; // folder with figs, looks, pictures
    size_t shown() const { return things.size(); }
    int people = 3, cars = 3;      // how many of them are drawn and how far, see entry.h
    int levels = 0;                // 0 all, 1: figures start at the second step (weaker cards), 2: third
    Cast(Renderer& r_, Scene& s_, Props& p, Crowd& c, const std::string& d) : r(r_), s(s_), props(p), crowd(c), dir(d), damage(r_.g, d), fx(r_, s_, d) {}
    Damage damage; Buf torn_, spot; // battle damage
    Fx fx; // flame, sparks, scraps
    int can(const std::string& model, const std::string& look); // 1 ready, 0 being loaded, -1 never. Asking starts the loading: files are read and checked beside the pictures, begin() then takes over one piece in each picture
    ~Cast();
    bool loading() { std::lock_guard<std::mutex> l(gate); for (auto& w : wants) if (w.second.state == 0 || w.second.state == 1) return true; return false; }
    void begin(); void put(const CastIn& a); void end(float seconds);
    int wild = 0; /* things left out for bad numbers */ int figures = 0; uint32_t corners = 0; // of the last picture
private:
    std::map<std::string, Fig> figs; std::map<std::string, Look> looks; std::map<std::string, int> pics; std::map<uint32_t, Thing> things; std::map<std::string, std::vector<Thing>> idle; std::vector<CastIn> in; std::vector<float> poses, faces_, cloth_; std::vector<std::array<size_t, 2>> at; float last = -1;
    struct Fit { int bone; float to[12], back[12]; }; std::vector<Fit> onVenom; /* the played Carnage stands on Venom's bones, see carnage_bones.txt */
    Buf skin, pose, move, look_, was; uint32_t nskin = 0, pool = 0; std::vector<float> lookv; std::vector<Draw> shade_; std::map<std::string, int> inks; std::vector<uint8_t> soft_; int inkOf(const std::string& name); /* light maps of garments: two pictures one behind the other, drawn and soft */ std::map<std::string, std::string> heads; /* costume without mask -> look of its head */ std::map<std::string, std::string> fits; /* "web_homemade spider-esu" -> figure */ std::map<std::string, int> own_; /* costumes with web shooters of their own */ VkPipeline pipe = 0; int ink = -1;
    struct Job { uint32_t src, skin, n, dst, pose, base, obj, move, old, bare; }; std::vector<Job> jobs;
    struct Want { std::string model, look; std::vector<std::string> pics; int state = 0; /* 0 being read, 1 read, 2 ready, -1 never */ size_t step = 0; }; std::map<std::string, Want> wants; std::vector<std::string> todo; std::map<std::string, std::vector<uint8_t>> ahead_; std::mutex gate; std::condition_variable bell; std::thread worker; std::atomic<bool> stop_{false}; void work(); void step(); bool taken(const std::string& path, std::vector<uint8_t>& b);
    void start(); Fig& fig(const std::string& name); int look(const std::string& name, const Fig& f, int torn = -1); int picture(const std::string& name); Thing make(const CastIn& a); void hide(Thing& t); void drop(Thing& t);
};
