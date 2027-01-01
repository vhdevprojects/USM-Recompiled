#include "carnage_anim.h"

#include "carnage_drain.h"
#include "carnage_pack.h"
#include "carnage_retarget.h"
#include "controller_ini.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" void usm_log_note(const char *text);

namespace {

// nalChar::nalCharAnim
constexpr uint32_t ANIM_VTABLE = 0x00891FD0;
constexpr size_t ANIM_SLOTS = 9;
constexpr size_t ANIM_PROCESS = 1;
constexpr size_t ANIM_CREATE_INSTANCE = 4;
constexpr size_t ANIM_SKELETON = 0x30;
constexpr size_t ANIM_SECONDS = 0x38;

// nalChar::nalCharInstance
constexpr size_t INSTANCE_SLOTS = 6;
constexpr size_t INSTANCE_GET_POSE = 1;
constexpr size_t INSTANCE_SKELETON = 0x0C;
constexpr size_t INSTANCE_ANIM = 0x10;

// Height of the origin above the ground in Venom's animations
constexpr float VENOM_GROUND = 0.9375f;

template <typename T>
T &field(void *object, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

using process_t = void(__fastcall *)(void *, void *);
using create_instance_t = void *(__fastcall *)(void *, void *, void *);
using get_pose_t = void(__fastcall *)(void *, void *, float, float, void *, void *);

process_t g_process = nullptr;
create_instance_t g_create_instance = nullptr;
get_pose_t g_get_pose = nullptr;

void *g_anim_vtable[ANIM_SLOTS]{};
void *g_instance_vtable[INSTANCE_SLOTS]{};

void *g_drain_anim_vtable[ANIM_SLOTS]{};
void *g_drain_instance_vtable[INSTANCE_SLOTS]{};
carnage_drain_hold g_hold{};
float g_drain_clock = 0.0f;

// The skeleton of Carnage stays for the whole run, the game's own copy only exists in the boss levels.
alignas(16) uint8_t g_skeleton[0x2000]{};
void *g_pose = nullptr;

bool g_installed = false;

// The game handles poses by a pointer behind their vtable.
void *pose_object(void *pose)
{
    return static_cast<uint8_t *>(pose) - 4;
}

void *default_pose(void *skeleton)
{
    using function_t = void *(__fastcall *)(void *, void *);
    return reinterpret_cast<function_t>(0x00743820)(skeleton, nullptr);
}

bool prepare_skeleton()
{
    if (g_pose != nullptr) {
        return true;
    }

    const auto &data = carnage_pack::skeleton();
    if (data.empty() || data.size() > sizeof(g_skeleton)) {
        return false;
    }

    // As the loader does it: vtable of nalCharSkeleton, then Process
    std::memcpy(g_skeleton, data.data(), data.size());
    field<uint32_t>(g_skeleton, 0) = 0x00891F88;
    using function_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<function_t>(0x005F28C0)(g_skeleton, nullptr);

    using create_pose_t = void *(__fastcall *)(void *, void *);
    g_pose = reinterpret_cast<create_pose_t>(0x005FE380)(g_skeleton, nullptr);
    return g_pose != nullptr;
}

// For everything outside of these calls animation and instance belong to Venom's skeleton.
class carnage_skeleton {
public:
    explicit carnage_skeleton(void *anim) : skeleton(field<void *>(anim, ANIM_SKELETON)), original(skeleton)
    {
        this->skeleton = g_skeleton;
    }

    ~carnage_skeleton() { this->skeleton = this->original; }

    carnage_skeleton(const carnage_skeleton &) = delete;
    carnage_skeleton &operator=(const carnage_skeleton &) = delete;

private:
    void *&skeleton;
    void *original;
};

void __fastcall get_pose(void *self, void *, float time, float last_time, void *pose, void *base)
{
    void *skeleton = field<void *>(self, INSTANCE_SKELETON);
    if (pose == nullptr) {
        return;
    }

    {
        const carnage_skeleton use(field<void *>(self, INSTANCE_ANIM));
        field<void *>(self, INSTANCE_SKELETON) = g_skeleton;
        g_get_pose(self, nullptr, time, last_time, g_pose, default_pose(g_skeleton));
        field<void *>(self, INSTANCE_SKELETON) = skeleton;
    }

    // Bones Carnage does not have keep the values of the base pose. Allocates the data on the first use.
    using copy_t = void(__fastcall *)(void *, void *, void *);
    void *target = pose_object(pose);
    reinterpret_cast<copy_t>(0x00731E40)(target, nullptr, pose_object(base != nullptr ? base : default_pose(skeleton)));

    void *from = field<void *>(pose_object(g_pose), 0x8);
    void *to = field<void *>(target, 0x8);
    if (from != nullptr && to != nullptr) {
        carnage_retarget(from, g_skeleton, to, skeleton, VENOM_GROUND);
    }
}

void *__fastcall create_instance(void *anim, void *, void *skeleton)
{
    if (!prepare_skeleton()) {
        return g_create_instance(anim, nullptr, skeleton);
    }

    void *instance = nullptr;
    {
        const carnage_skeleton use(anim);
        instance = g_create_instance(anim, nullptr, g_skeleton);
    }
    if (instance == nullptr) {
        return nullptr;
    }

    if (g_instance_vtable[INSTANCE_GET_POSE] == nullptr) {
        std::memcpy(g_instance_vtable, field<void *>(instance, 0), sizeof(g_instance_vtable));
        g_get_pose = reinterpret_cast<get_pose_t>(g_instance_vtable[INSTANCE_GET_POSE]);
        g_instance_vtable[INSTANCE_GET_POSE] = reinterpret_cast<void *>(&get_pose);
    }
    field<void *>(instance, 0) = g_instance_vtable;
    field<void *>(instance, INSTANCE_SKELETON) = skeleton;
    return instance;
}

// Venom's own pose first, then the changes of the energy drain.
void __fastcall get_drain_pose(void *self, void *, float time, float last_time, void *pose, void *base)
{
    g_get_pose(self, nullptr, time, last_time, pose, base);
    if (pose == nullptr) {
        return;
    }

    void *anim = field<void *>(self, INSTANCE_ANIM);
    void *data = field<void *>(pose_object(pose), 0x8);
    const auto kind = field<uint32_t>(anim, carnage_pack::ANIMATION_MARK_OFFSET) - carnage_pack::DRAIN_MARK;
    if (data == nullptr || kind < CD_START || kind > CD_RELEASE) {
        return;
    }

    // Both times run from 0 to 1, a new turn of the loop starts at 0
    float step = time - last_time;
    if (step < 0.0f) {
        step = time;
    }
    g_drain_clock = std::fmod(g_drain_clock + std::min(step, 1.0f) * field<float>(anim, ANIM_SECONDS), 100.0f);
    carnage_drain(data, static_cast<int>(kind), time, g_drain_clock, &g_hold);
}

void *__fastcall create_drain_instance(void *anim, void *, void *skeleton)
{
    void *instance = g_create_instance(anim, nullptr, skeleton);
    if (instance == nullptr) {
        return nullptr;
    }

    if (g_drain_instance_vtable[INSTANCE_GET_POSE] == nullptr) {
        std::memcpy(g_drain_instance_vtable, field<void *>(instance, 0), sizeof(g_drain_instance_vtable));
        g_get_pose = reinterpret_cast<get_pose_t>(g_drain_instance_vtable[INSTANCE_GET_POSE]);
        g_drain_instance_vtable[INSTANCE_GET_POSE] = reinterpret_cast<void *>(&get_drain_pose);
    }
    field<void *>(instance, 0) = g_drain_instance_vtable;
    return instance;
}

// Runs for every character animation while its file is loaded.
void __fastcall process(void *anim, void *)
{
    g_process(anim, nullptr);
    const auto mark = field<uint32_t>(anim, carnage_pack::ANIMATION_MARK_OFFSET);
    const bool drain = mark > carnage_pack::DRAIN_MARK && mark <= carnage_pack::DRAIN_MARK + CD_RELEASE;
    if (!drain && mark != carnage_pack::ANIMATION_MARK) {
        return;
    }

    if (g_create_instance == nullptr) {
        std::memcpy(g_anim_vtable, field<void *>(anim, 0), sizeof(g_anim_vtable));
        g_create_instance = reinterpret_cast<create_instance_t>(g_anim_vtable[ANIM_CREATE_INSTANCE]);
        std::memcpy(g_drain_anim_vtable, g_anim_vtable, sizeof(g_drain_anim_vtable));
        g_anim_vtable[ANIM_CREATE_INSTANCE] = reinterpret_cast<void *>(&create_instance);
        g_drain_anim_vtable[ANIM_CREATE_INSTANCE] = reinterpret_cast<void *>(&create_drain_instance);
    }
    field<void *>(anim, 0) = drain ? g_drain_anim_vtable : g_anim_vtable;
}

}  // namespace

bool carnage_anim_available()
{
    return g_installed;
}

void *carnage_anim_skeleton()
{
    return g_installed && prepare_skeleton() ? g_skeleton : nullptr;
}

void *carnage_anim_pose()
{
    return carnage_anim_skeleton() != nullptr ? g_pose : nullptr;
}

void carnage_anim_patch()
{
    // Start of Process, CreateInstance, GetPose, skeleton Process, CreatePose, default pose, copy of a pose
    static constexpr struct {
        uint32_t address;
        uint8_t bytes[8];
        size_t count;
    } EXPECTED[]{
        {0x005EC3C0, {0x8B, 0x01, 0x51, 0xFF, 0x50, 0x1C, 0xC3}, 7},
        {0x005FB5FE, {0xC7, 0x06, 0xF4, 0x1F, 0x89, 0x00}, 6},
        {0x005FCB60, {0x8B, 0x44, 0x24, 0x10, 0x85, 0xC0}, 6},
        {0x005FE380, {0xE8, 0x0B, 0x00, 0x00, 0x00, 0x85, 0xC0}, 7},
        {0x00743820, {0x8B, 0x81, 0x80, 0x00, 0x00, 0x00, 0x85, 0xC0}, 8},
        {0x00731E40, {0x8B, 0x44, 0x24, 0x04, 0x56, 0x57}, 6},
    };
    for (const auto &e : EXPECTED) {
        // A jump at the start is our own version of the same function
        if (!modern_ini::bytes_match(e.address, e.bytes, e.count) && *reinterpret_cast<const uint8_t *>(e.address) != 0xE9) {
            char text[96];
            std::snprintf(text, sizeof(text), "[Carnage] own animations off, bytes at %06lx", static_cast<unsigned long>(e.address));
            usm_log_note(text);
            return;
        }
    }

    auto *slot = reinterpret_cast<process_t *>(ANIM_VTABLE + ANIM_PROCESS * 4);
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
        return;
    }
    g_process = *slot;
    *slot = &process;
    VirtualProtect(slot, sizeof(*slot), old, &old);
    g_installed = true;
}
