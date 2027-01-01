#pragma once

// What side_jobs.cpp (jobs of the mod) and custom_jobs.cpp (jobs from text files) have in common: access to the world, figures and
// props out of the packs of the game, the stack of packs, and the parts of the HUD both draw. No state of a job is kept here.
// Everything is used from the thread of the game only, except for the two functions that write files.

#include "ui_canvas.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct resource_pack_slot;

namespace job_tools {

using ui::vec2;

inline constexpr float PI = 3.14159265f;

// ---- Files. Opening a file can take half a second, so a thread of its own writes. Names are relative to the folder of the game.
void append_file(const char *name, const std::string &text);
void replace_file(const char *name, std::string text);  // complete new file first, so that a crash never leaves half of it
void write_log(const char *section, const char *format, va_list args);  // one line of usm_modern.log
// Lines of this file itself ("[Jobs]"), on as soon as one of the modules wants a log
void log_shared();

// ---- Access to the game
template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename R, typename... Args>
R tcall(uint32_t address, uint32_t object, Args... args)
{
    using func_t = R(__fastcall *)(uint32_t, uint32_t, Args...);
    return reinterpret_cast<func_t>(address)(object, 0, args...);
}

template <typename R, typename... Args>
R ccall(uint32_t address, Args... args)
{
    using func_t = R(__cdecl *)(Args...);
    return reinterpret_cast<func_t>(address)(args...);
}

struct vec3 {
    float x = 0;
    float y = 0;
    float z = 0;

    vec3 operator+(vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    vec3 operator-(vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    vec3 operator*(float f) const { return {x * f, y * f, z * f}; }
};

float dot(vec3 a, vec3 b);
float length(vec3 a);
float flat(vec3 a);
inline double precise(float f) { return static_cast<double>(f); }
int dice(int sides);
float between(float low, float high);

uint32_t world();
uint32_t hero();
uint32_t matrix_of(uint32_t entity);
vec3 position_of(uint32_t entity);

float *variable(uint32_t pointer, uint32_t offset);  // script variables, see crimes.cpp
bool city_is_there();                                 // the script variables exist
bool is_free_roam(uint32_t missions);

struct hit_t {
    vec3 point;
    vec3 normal;
    uint32_t entity = 0;
};

bool ray(vec3 from, vec3 to, hit_t &hit);
bool ray_down(vec3 from, float depth, hit_t &hit);
bool is_free_between(vec3 from, vec3 to);
bool is_flat(vec3 middle, float reach);
bool is_usable(vec3 position);  // loaded, not locked, no interior

struct camera_t {
    vec3 right, up, forward, position;
    float tan_x = 1;
    float tan_y = 1;
};

bool get_camera(camera_t &c);
// x, y: -1 to 1 inside of the picture. false = behind the camera
bool project(const camera_t &c, vec3 point, vec2 &out);
bool in_picture(vec3 point, float border = 1.1f);

// ---- Functions of the script library, called without a script

class script_call {
public:
    script_call &entity(uint32_t handle) { return put(handle); }
    script_call &text(const char *value) { return put(value); }
    script_call &number(float value) { return put(value); }
    script_call &vector(vec3 value) { return put(value.x).put(value.y).put(value.z); }

    // false = not finished, has to be repeated in the next picture with again = true
    bool run(uint32_t function, bool again = false)
    {
        alignas(16) static uint8_t s_thread[0x800]{};
        alignas(16) uint8_t stack[0x200]{};
        std::memcpy(stack + 0x40, data_, used_);
        const auto end = reinterpret_cast<uint32_t>(stack) + 0x40 + used_;
        const auto thread = reinterpret_cast<uint32_t>(s_thread);
        std::memcpy(stack + 0x184, &end, 4);
        std::memcpy(stack + 0x188, &thread, 4);
        using func_t = bool(__fastcall *)(void *, void *, void *, int);
        const bool finished = reinterpret_cast<func_t>(function)(nullptr, nullptr, stack, again ? 1 : 0);
        uint32_t top = 0;
        std::memcpy(&top, stack + 0x184, 4);
        if (finished && top > reinterpret_cast<uint32_t>(stack) + 0x40 && top <= reinterpret_cast<uint32_t>(stack) + 0x184) {
            std::memcpy(&result, reinterpret_cast<const void *>(top - 4), 4);
        }
        return finished;
    }

    float result = 0;

private:
    template <typename T>
    script_call &put(T value)
    {
        static_assert(sizeof(T) == 4);
        std::memcpy(data_ + used_, &value, 4);
        used_ += 4;
        return *this;
    }

    uint8_t data_[64]{};
    uint32_t used_ = 0;
};

inline constexpr uint32_t PUSH_MACHINE = 0x0066AD70;
inline constexpr uint32_t POP_MACHINE = 0x0066AF20;
inline constexpr uint32_t SET_PARAM_INT = 0x0067C7F0;
inline constexpr uint32_t SET_PARAM_HASH = 0x0066A880;
inline constexpr uint32_t SET_POSITION = 0x0067AFF0;
inline constexpr uint32_t SET_XZ_FACING = 0x0067B150;
inline constexpr uint32_t SET_IMMOBILE = 0x0066E290;
inline constexpr uint32_t SET_PARENT = 0x00665D30;
inline constexpr uint32_t IFL_LOCK = 0x006695E0;  // one picture of a texture that is a list
inline constexpr uint32_t ENABLE_COLLISIONS = 0x00668F70;
inline constexpr uint32_t SAY_FILE = 0x0066D1F0;  // a single line of the sound bank
inline constexpr uint32_t SET_AI_PARAM_HASH = 0x0066A080;
inline constexpr uint32_t INHIBIT_ABILITY = 0x0067C9E0;   // of the AI of a fighter
inline constexpr uint32_t SAY_GAB = 0x0066DBB0;   // a group of lines, fitting to the voice of the figure

// ---- Packs. They lie on the same stack as those of the missions: a mission can only start when ours are gone.
struct pack_t {
    std::string name;
    bool optional = false;
    bool pushed = false;
    bool skipped = false;
};
using packs_t = std::vector<pack_t>;
enum class pack_state { working, done, failed };

bool stack_is_busy();
resource_pack_slot *slot_of(const char *pack);
bool any_pack(const packs_t &packs);
pack_state load_packs(packs_t &packs);
bool unload_packs(packs_t &packs);     // one per call. true = all of them are gone
void unload_packs_now(packs_t &packs);  // within this call: the world goes away or a script is loaded on top

// While packs of ours lie on the stack: asks the game in place of the chain of get_script(). true = a mission wants to start and
// ours have to go; it is found again afterwards. Never starts one.
bool mission_waits(void *missions, void *result);

// ---- Figures and props
struct figure_kind {
    const char *pack;
    const char *entity;
    float soles;  // origin above the ground
    float head;   // origin to the top of the head
};

enum figure_id { MAN, WOMAN, BUSINESSMAN, JOGGER, OWNER, VENDER, STUDENT_F, STUDENT_M, WORKER, CHILD, FIGURE_COUNT };

inline constexpr figure_kind FIGURES[FIGURE_COUNT] = {
    {"city_gmu_man", "gmu_man_ct", 1.07f, 1.00f},
    {"city_gmu_woman", "gmu_woman_ct", 1.10f, 0.89f},
    {"city_gmu_businessman", "gmu_businessman", 1.08f, 1.00f},
    {"city_gmu_jogger_fem", "gmu_jogger_fem", 1.11f, 0.88f},
    {"city_gmu_storeowner", "gmu_storeowner", 1.02f, 0.95f},
    {"city_gmu_street_vender", "gmu_street_vendor", 1.02f, 0.98f},
    {"city_gmu_student_female", "gmu_student_female", 1.02f, 0.95f},
    {"city_gmu_student_male", "gmu_student_male", 1.02f, 0.91f},
    {"city_gmu_utility_worker_male", "gmu_utilityworker_male", 1.08f, 1.06f},
    {"city_gmu_child_male", "gmu_child_male", 0.56f, 0.73f},
};

struct prop_kind {
    const char *pack;
    const char *entity;
    float lift;  // origin above the ground
};

enum prop_id { BRIEFCASE, SHOPPING, PURSE, MONEYBAG, BALLOON_RED, BALLOON_SPIDEY, PROP_COUNT, NO_PROP = -1 };

inline constexpr prop_kind PROPS[PROP_COUNT] = {
    {"city_item_briefcase", "itm_briefcasea", 0.35f},   {"city_item_shopping_bag", "itm_shopbaga", 0.55f},
    {"city_item_purse", "purse", 0.40f},                {"city_item_moneybag", "moneybag", 0.37f},
    {"city_item_balloon", "itm_balloona", 0.04f},        {"city_item_balloon", "itm_balloon_spidey", 0.49f},
};

// Stands of the street vendors: complete in the data of the game (ca05_venders), but never seen in it
inline constexpr const char *STANDS[2][2] = {{"city_item_hotdog_stand", "mission_hotdogstand"}, {"city_item_balloon_stand", "ballooncart"}};
inline constexpr float STAND_LIFT = 0.51f;

struct actor_t {
    uint32_t handle = 0;
    const figure_kind *kind = nullptr;
    const char *wanted = nullptr;  // animation
    bool wanted_loop = true;
    const char *playing = nullptr;
    bool in_service = false;       // the machine for single animations is on top
    int stage = 0;                 // 0 nothing to do, 1 takes the old one away, 2 puts it on
    bool again = false;
    int tries = 0;
    float yaw = 0;
    float wanted_yaw = 0;

    bool exists() const { return handle != 0; }
};

uint32_t find(uint32_t handle);
uint32_t create(const char *pack, const char *name, vec3 at);
void remove(uint32_t &handle);
bool create(actor_t &a, const figure_kind &kind, vec3 ground, float yaw);
void play(actor_t &a, const char *animation, bool loop);
void move(actor_t &a, float dt);  // once per picture
vec3 head_of(const actor_t &a);

// Lines of the game. Some figures cannot speak, then nothing happens
void say(const actor_t &a, const char *line);
void say_group(const actor_t &a, const char *group);

// ---- Keys
bool is_foreground();
bool key_down(int key);
int parse_key(const std::string &text);  // A-Z, F1-F24, otherwise 0
std::string key_name(int key);

struct button_t {
    bool down = true;  // must be let go first
    bool pressed(bool now)
    {
        const bool result = now && !down;
        down = now;
        return result;
    }
};

// Key and button for talking and accepting: Key and Pad of [SideJobs]
struct talk_keys {
    int key = 'T';
    std::string pad = "dpad_up";
};
talk_keys read_talk_keys();
bool talk_is_down(const talk_keys &keys);
std::string talk_name(const talk_keys &keys);  // of the device in use

// ---- Drawing
struct banner_t {
    char title[64] = "";
    char text[400] = "";
    bool good = false;
    int tokens = 0;
    float left = 0;
    float age = 0;
};

ui::text_style over_picture(float size);
// Position on the screen; at the edge when the point is outside. inside = visible
vec2 to_screen(const ui::canvas &p, vec3 point, bool &inside, float &angle);
// Sign above a head: a burst with "!", from close by the key for talking, further away what the person calls (may be null)
void draw_caller(ui::canvas &p, vec3 head, vec3 hero, float talk_distance, const std::string &key, const char *call);
void draw_target(ui::canvas &p, vec3 point, vec3 hero, uint32_t color, const char *label);
void draw_ring(ui::canvas &p, vec3 point, float radius, uint32_t color);
// Speech box in the middle at the bottom. key: asks the question "I'm on it", empty = none
void draw_speech(ui::canvas &p, const char *name, const char *text, const std::string &key, float in);
void draw_banner(ui::canvas &p, const banner_t &banner, float &y);
// What has to be done now, one line. left = seconds, below 0 = no clock
void draw_order(ui::canvas &p, const char *text, float left, float &y);
void draw_note(ui::canvas &p, const char *text, float &y);  // second, smaller line

// ---- Patches
uint32_t call_target(uint32_t address);  // of the call that stands there now, 0 = no call
bool code_is_known();

}  // namespace job_tools
