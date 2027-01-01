#pragma once

// What a finishing attack is made of. finisher.cpp plays them, every hero has a file of his own with his list:
// finisher_spider.cpp (Spider-Man and Peter), finisher_venom.cpp, finisher_carnage.cpp, each with the tables of its poses
// from tools/bake.js in the .inc file of the same name.
//
// Stage: hero at the origin, looks along +z, x = to his right, the enemy stands at z = 2.6 and looks at him. Heights are
// above the ground. All times are seconds of the table; frozen and slow moments are added while it plays.

#include "city_pose.h"
#include "motion_data.h"
#include "string_hash.h"

#include <array>
#include <cstdint>

namespace finisher {

using city_pose::vec;

enum who_t : uint8_t { HERO, FOE, STAGE, ANCHOR };

// Poses of one figure: 50 steps per second, way of the pelvis on the stage, rotation of each bone relative to its parent
struct table {
    const float *way;
    const int16_t *turn;
    const int8_t *parent;
    int bones;
};

// A place that goes with a figure: bone of its table and distance from it in the axes of the bone. STAGE: at is a place on
// the stage, ANCHOR: from the wall or post of need::wall along the axes of the stage. bone is not used then
struct point_t {
    who_t who;
    int bone;
    vec at;
};

enum class line_t : uint8_t {
    web,       // two pale strokes with ink, taut after a moment
    tentacle,  // thick, dark, pointed towards the end, with ink around it and a light along the side
    tendril,   // the same in the red of Carnage, thinner and more restless
};

// Something between two places
struct link_t {
    line_t kind;
    point_t from, to;
    float begin, end;     // it shoots out in the first moment and is drawn back in the last one, webs just go
    float thick = 0;      // metres at the root, 0 = as usual for the kind
    float bow = 0;        // how far its middle hangs to the side, metres
};

struct sound_t {
    float at;
    uint32_t name;        // to_hash("name") as in string_hash_dictionary.txt; not every name plays, see Log=2
    float volume, pitch;
};

// Hits besides the contact: no damage, only strokes, dust and a knock of the controller and the camera
struct tap_t {
    float at;
    point_t where;
    float strength;       // 0-1
    bool ground;          // dust instead of strokes
};

enum class ending : uint8_t {
    web,     // the game wraps the beaten one up at the time "tie"
    beaten,  // he counts as beaten as well, but nothing is seen on him
};

// Whom it is for
enum foes : uint8_t {
    NORMAL = 1,
    HEAVY = 2,  // survives it (bosses, their helpers) or is too heavy to be thrown: ends on his feet, "tie" is not used then
    EVERYBODY = 3,
};

enum class need : uint8_t {
    nothing,
    wall,  // a wall or a post behind the enemy or at his side; its place is ANCHOR
};

// For drawing something of one's own, between the figures and in front of them, hidden by whatever is nearer
class painter {
public:
    virtual vec place(const point_t &p) const = 0;   // in the world
    virtual vec eye() const = 0;
    virtual void triangle(vec a, vec b, vec c, uint32_t argb) = 0;
    virtual void stroke(vec a, vec b, float half_from, float half_to, uint32_t argb) = 0;  // flat, faces the camera
    virtual void line(const link_t &link, float grown) = 0;

protected:
    ~painter() = default;
};

enum foe_bone { FOE_HIP = 0, FOE_CHEST = 3, FOE_NECK = 5, FOE_HEAD = 6, FOE_HAND_L = 12, FOE_HAND_R = 28, FOE_FOOT_L = 43, FOE_FOOT_R = 47 };
constexpr point_t FOE_BREAST{FOE, FOE_CHEST, {0, 0.08f, 0.1f}};

constexpr float WALL_Z = 5.2f;

struct move_t {
    const char *name;             // for TestMove and the log
    table hero, foe;
    int steps;
    float contact;                // the hit that counts: damage, freeze, slow motion, the bar is paid
    float tie;                    // when the beaten one gets his ending
    float release;                // the player has the hero back, the enemy goes on until the end of the table
    float fix_hero[2];            // from, to: while this the real place is brought to the one of the table. Only while feet
    float fix_foe[2];             // do not stand still: in a leap, while he is pulled. The one that ends first is the origin
    float turn = 25;              // how far the stage may be turned away from the line between both if there is no room, degrees
    float squeeze = 1;            // least part of the way of the enemy after the contact, 1 = his whole way is needed
    float free_way = 6;           // metres along the stage that have to be free
    float height = 2.6f;          // that has to be free above the ground
    float width = 0;              // metres to each side of where the enemy stands that have to be free
    float around = 0;             // metres around the hero that have to be free, above 1.4 m and up to "height"
    bool compact = false;         // only if no other move has room: both stay where they stand, nothing around them is checked
    bool slam = false;            // the contact is on the ground: rings of dust, others near by stagger
    float freeze = 0.09f;         // seconds almost without movement at the contact
    float slow = 0.25f;           // speed after it
    float slow_time = 0.45f;      // seconds until it is back to normal
    vec eye[2]{{3, 0.8f, 0}, {3, 0.8f, 2}};  // of the camera at the start and at the end. x = the side, mirrored if it is free there
    float look_at_foe = 0.5f;     // share of the enemy in the point the camera looks at
    ending finish = ending::web;
    uint8_t whom = NORMAL;
    need needs = need::nothing;   // need::wall: the stage is turned to a wall, which then is at z = WALL_Z
    float hook = 0;               // height of the point ANCHOR on that wall
    bool hangs = false;           // he stays there by the feet, two lines hold him at ANCHOR
    std::array<link_t, 6> links{};    // unused ones stay empty (end = 0)
    std::array<sound_t, 10> sounds{};
    std::array<tap_t, 6> taps{};
    void (*draw)(painter &to, const move_t &move, float time) = nullptr;
    point_t mark = FOE_BREAST;  // the strokes of the contact come from here
};

struct set_t {
    const move_t *moves;
    int count;
    void (*patch)() = nullptr;         // once at the start of the program, for hooks of one's own. Not called if [Finisher] is off
    bool (*load)() = nullptr;          // reads the numbers of the poses out of the mod; false: no finishing attacks at all
    void (*step)(float dt) = nullptr;  // before every step of the game, whoever is the hero, not in the pause while one runs
};

// What runs right now, for hooks of one's own. move = nullptr: nothing
struct now_t {
    const move_t *move = nullptr;
    float time = 0;
    uint32_t hero = 0;  // actor
};
now_t playing();

// A place of the running one in the world, after the poses of this step. Only while playing().move is set
vec place(const point_t &p);

// The lists. An empty one: there is no finishing attack for him, Peter then has those of Spider-Man
extern const set_t SPIDER_SET, PETER_SET, VENOM_SET, CARNAGE_SET;

// Bones in the tables of the enemies (figures of the gangs, GSS_ animations)
constexpr int FOE_TABLE_BONES = 49;
}  // namespace finisher
