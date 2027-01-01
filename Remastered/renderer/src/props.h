// Moving things: cars from their parts, figures (UFIG + poses)
#pragma once
#include "render.h"
#include <functional>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <set>
#include <thread>
struct Kit; /* a vehicle on its way to the card, kits.cpp */
struct Figure { std::vector<Vertex> rest; std::vector<uint8_t> bone; std::vector<float> weight; std::vector<uint32_t> idx; struct Skin { int bones = 0, frames = 0; std::vector<float> m; float low = 0, secs = 1; }; std::map<std::string, Skin> skins; };
struct Actor { V3 anchor{}; float rope = 0, swYaw = 0, sw0 = 0, swT = 1, swA = 0;  Figure* f; std::string anim; float phase, speed; V3 p, dir; float walk; float yaw; uint32_t vfirst = 0; size_t mover = 0; float scale = 1; std::vector<V3> path; };
struct Car { std::vector<Draw> parts; std::vector<Draw> wheels; };
// Colours of private cars by the shares in cars\FORMAT.md
struct CarColours { uint32_t seed; struct Done { V3 p; }; std::vector<Done> white; int since = 9; CarColours(uint32_t s) : seed(s) {}
    int below(int n) { seed = seed * 1664525u + 1013904223u; return (int)((seed >> 12) % (uint32_t)n); }
    V3 next(V3 p) { static const struct { int share; V3 c[4]; } T[8] = {{28, {{.055f, .06f, .075f}, {.10f, .11f, .13f}, {.17f, .18f, .21f}, {.035f, .035f, .045f}}}, {20, {{.24f, .26f, .29f}, {.17f, .185f, .21f}, {.20f, .22f, .235f}, {.135f, .15f, .17f}}}, {15, {{.05f, .14f, .42f}, {.10f, .26f, .58f}, {.03f, .07f, .22f}, {.16f, .36f, .56f}}}, {12, {{.62f, .05f, .04f}, {.42f, .03f, .05f}, {.72f, .11f, .06f}, {.30f, .03f, .05f}}}, {10, {{.80f, .80f, .78f}, {.82f, .79f, .72f}, {.78f, .80f, .82f}, {.80f, .80f, .78f}}}, {7, {{.05f, .22f, .12f}, {.10f, .32f, .22f}, {.16f, .28f, .10f}, {.04f, .15f, .13f}}}, {5, {{.34f, .22f, .12f}, {.52f, .42f, .28f}, {.22f, .13f, .08f}, {.44f, .36f, .26f}}}, {3, {{.80f, .42f, .05f}, {.72f, .60f, .10f}, {.30f, .08f, .34f}, {.05f, .40f, .42f}}}};
        for (;;) { int k = below(100), i = 0; while (i < 7 && k >= T[i].share) k -= T[i++].share; since++; if (i == 4) { bool near_ = since < 3; for (auto& w : white) if (len(w.p - p) < 15) near_ = true; if (near_) continue; white.push_back({p}); since = 0; } if (i == 1) { bool near_ = false; for (auto& w : white) if (len(w.p - p) < 9) near_ = true; if (near_) continue; } return T[i].c[below(4)]; } } };
std::string side_file(const std::string& root, const std::string& name); /* beside the renderer, else two folders up */
struct VehicleState { float steer = 0; /* radians, left positive */ uint32_t lamps = 0; /* 1 headlamps, 2 brake, 4 left, 8 right, 16 reverse, 32 emergency */ uint32_t damage = 0; /* 0..2 */ };
struct Props {
    Renderer& r; Scene& s; std::string root; std::map<std::string, Figure> figs; std::vector<Actor> actors; std::map<std::string, std::shared_ptr<Pack>> packs; std::map<std::string, std::vector<Draw>> cars; std::vector<Vertex> scratch; std::vector<Vertex> cv;
    struct Drive { size_t mover; V3 a, b; float t0, speed; float up = .9f; }; std::vector<Drive> drives; size_t ngen = 0; struct Web { size_t actor; V3 to; uint32_t first; }; std::vector<Web> webs; int webmat = -1, inkTex = -1; void web(V3 to);
    Props(Renderer& r_, Scene& s_, const std::string& root_) : r(r_), s(s_), root(root_) {}
    Figure& figure(const std::string& dir, const std::string& name, const std::vector<std::string>& anims);
    int blob(bool person, float w, float l, std::vector<Draw>& out); int shade[2] = {-1, -1}; bool fresh = true; float ground = 0; struct NewCar { int paint = -1; /* its material "paint" as built */ std::vector<Draw> shade; V3 half{}; std::vector<Draw> l[3]; float ground = 0; struct Wheel { std::vector<Draw> l[3]; V3 piv{}; float r = 0; }; std::vector<Wheel> w; }; std::map<std::string, NewCar> ncars; NewCar* new_car(const std::string& kind, bool on); std::map<size_t, int> own; /* material with the paint of this one car */ void dress(size_t mover, const NewCar& c, V3 paint); void repaint(size_t mover, V3 paint); std::vector<Draw>& car(const std::string& kind, int variant, V3 paint);
    size_t place_car(const std::string& kind, int variant, V3 paint, V3 p, float yaw, bool lights = true);
    void add_actor(Figure& f, const std::string& anim, float phase, float speed, V3 p, float yaw, float scale = 1, std::vector<V3> path = {});
    struct Feet { float front = 1.4f, rear = -1.4f, side = .8f, up = .9f; }; std::map<size_t, Feet> feet; std::function<float(float, float, float)> road; // height of the road at x, z near a given height
    M4 stand(size_t mover, V3 p, float yaw); // on all four wheels: height, slope along and across from the road below each of them
    struct Turn { size_t mover, body; V3 piv; uint32_t axis; float speed; }; std::vector<Turn> turns; // rotors and wheels of the special vehicles
    size_t place_special(const std::string& name, V3 p, float yaw, bool on, bool wheels);
    struct Special { bool bad = false; float ground = 0; Mover body; std::vector<Turn> turns; std::vector<Mover> parts; std::vector<std::array<float, 7>> lights; }; std::map<std::string, Special> specials; Special* special(const std::string& name, bool on);
    // made ready beside the pictures (kits.cpp): 1 ready, 0 on its way, -1 never. first: before all others. step takes over for about ms milliseconds
    int ask(const std::string& name, bool special, bool on, bool first = true); void step(double ms); void prepare(); static std::string car_kind(const std::string& kind, int variant); std::vector<std::string> said; /* lines for the log */ bool patient = false; /* a stage of damage waits until it is ready */ ~Props();
    int have(const std::string& key, bool special); bool now_(const std::string& name, bool special, bool on); void install(Kit& k); void tell(const Kit& k); void work(); std::shared_ptr<Kit> taking; std::set<std::string> asked, hurried; std::deque<std::shared_ptr<Kit>> todo, done; std::string reading; std::mutex gate; std::condition_variable bell; std::thread maker; bool stop_ = false;
    std::map<size_t, float> rolled; void roll(size_t mover, float metres); struct Ride { std::string base, kind; int first = 0, stage = 0; V3 paint{}; bool on = false, driven = false, blink = false; float steer = 0, phase = 0; uint32_t lamps = 0; }; std::map<size_t, Ride> rides; void drive(size_t mover, const VehicleState& a); void ride(size_t mover, const std::string& kind, V3 paint, bool on); void pose_part(size_t mover, size_t w); bool lamp_role(const std::string& kind, const char* mat, uint32_t lod, V3 p, float& role, float& across); bool siren(size_t mover) const; void lamp_lights(); /* drive.cpp */ // turns the wheels of a car that something else moves
    void sights(); /* the statue island of our mod with its ships */ void update(float t);
};
