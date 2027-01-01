// Passers-by from people.bin (tools\people_pack.js) and traffic, for the window: places them on pavements and lanes found in the city itself.
#pragma once
#include "props.h"
#include <atomic>
#include <thread>
struct Crowd {
    Renderer& r; Scene& s; Props& props;
    struct Lod { uint32_t first = 0, count = 0, src = 0, nv = 0, bones = 0; };
    struct Body { std::string name; bool woman = false; Lod l[3]; int n = -1, place = -1, pattern = -1, fn = -1, fplace = -1, eye[3] = {-1, -1, -1}; };
    struct Person { uint32_t code; int body; V3 a, b; float start; bool idle, seat = false; float yaw; int near_, far_, eye; uint32_t dst, obj; size_t mover, blob; V3 now{}; float turn = 0; bool given = false, shown = true; uint32_t hid = 0; /* in which picture it was hidden */ float phase = 0; std::vector<float> own; }; /* given: place, heading and step come from outside (cast.cpp); own: pose of the game, 21 matrices, model space */
    struct Car { size_t mover; float h, l, w; V3 paint; }; std::vector<Car> cars; std::vector<Body> bodies; std::vector<Person> people; struct Skin { uint32_t bones = 0, frames = 0; std::vector<float> m; } skin[4]; // man walk, woman walk, man stands, woman stands
    static constexpr uint32_t POOL = 2500000; uint32_t pool = 0; std::vector<uint32_t> weights; std::vector<float> tints; Buf bones, pose, tint; VkPipeline pipe = 0; struct Job { uint32_t src, bones, n, dst, pose, body, eye, obj; }; std::vector<Job> jobs; std::vector<Draw> shade;
    struct Grid { float x0, z0; int n; std::vector<float> y; std::vector<uint8_t> k, cross; }; // cell .5 m; k 0 nothing, 1 road, 2 pavement, 3 something stands here
    static constexpr float CELL = .5f;
    Crowd(Renderer& r_, Scene& s_, Props& p) : r(r_), s(s_), props(p) {}
    bool full = false; /* no room for them: not tried again */ bool load(const std::string& file); bool read(const std::string& file); Grid grid(float x, float z, float rad) { kinds(); return grid(x, z, rad, s.on); } Grid grid(float x, float z, float rad, const uint32_t* bits) const; std::vector<uint8_t> kind; /* of each material: 1 road, 2 pavement, 128 zebra crossing */ void kinds();
    // The road around the camera, made by a thread of its own: 25 to 45 ms of work after every 40 m. The old one stays in use until then; after a jump, when it does not reach, a small one is made at once
    std::thread maker; std::atomic<bool> made{false}; bool making = false; Grid fresh; std::vector<uint32_t> bitsThen; V3 freshAt{}; void follow(float x, float z, bool anew, V3& at); void take() { if (!making) return; maker.join(); making = false; known.clear(); known.push_back(std::move(fresh)); roads(); } void roads(); ~Crowd() { if (maker.joinable()) maker.join(); }
    static float height(const Grid& g, float x, float z, float ref, float reach); void roads(float x, float z, float rad); std::vector<Grid> known; int at(const Grid& g, float x, float z, float* y = nullptr);
    void people_at(const Grid& g, int count, uint32_t seed); void traffic(const Grid& g, int count, uint32_t seed); void dress(Person& p, uint32_t code); uint32_t picture = 0; void add(uint32_t code, V3 a, V3 b, float start, bool idle, float yaw, bool seat); void update(float t); void finish(); static constexpr uint32_t PEOPLE = 1024; int guest(uint32_t code); void guest_at(int i, V3 p, float yaw, float metres, bool walks, const float* pose, uint32_t bones); void guest_off(int i) { people[i].shown = false; people[i].hid = picture; } bool dirty = false;
};
