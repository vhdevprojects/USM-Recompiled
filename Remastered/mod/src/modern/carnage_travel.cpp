#include "carnage_travel.h"

#include "carnage_anim.h"
#include "carnage_moves.h"
#include "carnage_pack.h"
#include "carnage_travel_pose.h"
#include "controller_ini.h"
#include "finisher.h"
#include "photo.h"

#include "utility.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <vector>

extern "C" void usm_log_note(const char *text);

namespace {

using carnage_travel::clip;
using carnage_travel::CLIP_COUNT;
using carnage_travel::point;

constexpr float VENOM_GROUND = 0.9375f;  // as in carnage_anim.cpp

template <typename T>
T &at(const void *object, uint32_t offset)
{
    return *reinterpret_cast<T *>(const_cast<char *>(static_cast<const char *>(object)) + offset);
}

void *hero()
{
    void *world = *reinterpret_cast<void **>(0x0095C770);
    return world != nullptr ? at<void *>(world, 0x230) : nullptr;
}

// ---------------------------------------------------------------------------------------------
// The clips. The game unpacks an animation only forwards, so all pictures are taken once in their order and kept as poses
// of Venom's skeleton; afterwards any moment can be shown without it.

struct frames_t {
    std::vector<ct_pose> poses;
    float seconds = 1;
};

std::array<frames_t, CLIP_COUNT> g_clips;
enum class state_t { unread, good, failed } g_state = state_t::unread;

// data: a complete pose of the game, for everything his animations do not have
bool read_clip(const std::vector<uint8_t> &file, void *skeleton, const void *data, frames_t &out)
{
    void *own = carnage_anim_skeleton();
    void *own_pose = carnage_anim_pose();
    if (file.size() < 0x60 || own == nullptr || own_pose == nullptr) {
        return false;
    }
    auto *anim = static_cast<uint8_t *>(_aligned_malloc(file.size() + 64, 64));  // stays, the instance refers to it
    if (anim == nullptr) {
        return false;
    }
    // As the loader does it: vtable of nalCharAnim, then Process
    std::memcpy(anim, file.data(), file.size());
    at<uint32_t>(anim, 0x04) = 0;
    at<void *>(anim, 0x30) = own;
    at<uint32_t>(anim, 0x3C) = 0;
    at<uint32_t>(anim, 0) = 0x00891FD0;
    reinterpret_cast<void(__fastcall *)(void *, void *)>(0x005EC3C0)(anim, nullptr);
    using create_t = void *(__fastcall *)(void *, void *, void *);
    void *instance = (*reinterpret_cast<create_t *>(0x00891FE0))(anim, nullptr, own);
    if (instance == nullptr) {
        return false;
    }
    void *base = reinterpret_cast<void *(__fastcall *)(void *, void *)>(0x00743820)(own, nullptr);

    const unsigned *dir = static_cast<const unsigned *>(data) + 1;
    alignas(16) static uint8_t buffer[0x1000];
    size_t size = 0;
    for (int i = 0; i < 7; ++i) {
        size = std::max<size_t>(size, dir[i]);
    }
    size += 16 + (24 + 99) * 4;
    if (size > sizeof(buffer)) {
        return false;
    }
    std::memcpy(buffer, data, size);

    const int count = std::clamp(at<int>(anim, 0x50), 2, 200);
    out.seconds = std::max(at<float>(anim, 0x38), 0.1f);
    out.poses.resize(static_cast<size_t>(count));
    using get_pose_t = void(__fastcall *)(void *, void *, float, float, void *, void *);
    const auto get_pose = at<get_pose_t>(at<void *>(instance, 0), 4);
    float last = 0;
    for (int i = 0; i < count; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(count - 1);
        get_pose(instance, nullptr, t, last, own_pose, base);
        last = t;
        carnage_retarget(at<void *>(static_cast<uint8_t *>(own_pose) - 4, 8), own, buffer, skeleton, VENOM_GROUND);
        ct_copy(&out.poses[static_cast<size_t>(i)], buffer, 0);
    }
    return true;
}

void read_clips(void *skeleton, const void *data)
{
    g_state = state_t::failed;
    for (int i = 0; i < CLIP_COUNT; ++i) {
        if (!read_clip(carnage_pack::clip(i), skeleton, data, g_clips[static_cast<size_t>(i)])) {
            usm_log_note("[Carnage] own poses for moving are not there");
            return;
        }
    }
    g_state = state_t::good;
}

// ---------------------------------------------------------------------------------------------
// What is shown

struct {
    bool on = false;
    clip what = carnage_travel::FLY;
    float time = 0, from = 0, to = 1, speed = 1;  // seconds of the clip
    bool loop = false;
    float blend = 0, blended = 0;
    float weight = 0, rate = 12;  // over the pose of the game
    float lean = 0, lean_to = 0, lean_speed = 12;
    ct_pose last{};               // what was drawn last
    ct_pose before{};             // where the running blend comes from
    bool has_last = false;
} g;

struct {
    enum { none, rope, blade } kind = none;
    point to[2]{};
    float grown = 0;
} g_tubes;

void sample(const frames_t &frames, float seconds, ct_pose &out)
{
    const float last = static_cast<float>(frames.poses.size() - 1);
    const float t = std::clamp(seconds / frames.seconds, 0.0f, 1.0f) * last;
    const auto i = std::min(static_cast<size_t>(t), frames.poses.size() - 2);
    out = frames.poses[i];
    ct_mix(&out, &frames.poses[i + 1], t - static_cast<float>(i));
}

using matrices_t = void(__fastcall *)(void *, void *, void *, float *);
matrices_t g_matrices = nullptr;
int g_unasked = 0;  // pictures since the last advance: somebody else moves him now (a scene, another hero)

// nalCharSkeleton: finished pose of a figure to the matrices of its bones
void __fastcall matrices(void *skeleton, void *edx, void *pose, float *m)
{
    void *actor = hero();
    if (pose == nullptr || m == nullptr || actor == nullptr || m != at<float *>(actor, 0xE0) || g_state == state_t::failed ||
        !carnage_is_active()) {
        g_matrices(skeleton, edx, pose, m);
        return;
    }
    void *data = at<void *>(static_cast<uint8_t *>(pose) - 4, 8);
    if (data != nullptr && g_state == state_t::unread && carnage_pack::has_own_animations()) {
        read_clips(skeleton, data);
    }
    if (g.weight > 0 && ++g_unasked > 20 && !photo_is_active()) {
        carnage_travel::off();
    }
    if (data == nullptr || g_state != state_t::good || g.weight <= 0 || finisher::is_running()) {
        g.has_last = false;
        g_matrices(skeleton, edx, pose, m);
        return;
    }
    static ct_pose original, own;
    ct_copy(&original, data, 0);
    sample(g_clips[g.what], g.time, own);
    if (std::abs(g.lean) > 0.001f) {
        const float turn[4]{-std::sin(g.lean * 0.5f), 0, 0, std::cos(g.lean * 0.5f)};
        ct_turn(&own, turn);
    }
    if (g.blended < g.blend && g.has_last) {
        const ct_pose now = own;
        own = g.before;
        ct_mix(&own, &now, cd_smooth(g.blended / g.blend));
    }
    g.last = own;
    g.has_last = true;
    ct_pose result = original;
    ct_mix(&result, &own, cd_smooth(g.weight));
    ct_copy(&result, data, 1);
    g_matrices(skeleton, edx, pose, m);
    // The game asks for the width of the tentacles later in this frame (0x004E02A0): that part stays
    std::copy(std::begin(result.tube), std::end(result.tube), std::begin(original.tube));
    ct_copy(&original, data, 1);
}

// ---------------------------------------------------------------------------------------------
// Tentacles, as in finisher_carnage.cpp: the game lays them along their bones, here two of them get another course

constexpr uint32_t FOREARM[2]{10, 32}, HAND[2]{11, 33};

point bone_at(void *actor, uint32_t bone)
{
    const float *m = at<const float *>(actor, 0xE0) + bone * 16;
    const float *w = at<const float *>(actor, 0x14);
    const float x = m[12], y = m[13], z = m[14];
    return {x * w[0] + y * w[4] + z * w[8] + w[12], x * w[1] + y * w[5] + z * w[9] + w[13], x * w[2] + y * w[6] + z * w[10] + w[14]};
}

point mix(point a, point b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }

using place_t = void(__fastcall *)(uint32_t, void *, int, uint32_t);
place_t g_place = nullptr;

void __fastcall place_tube(uint32_t tendrils, void *edx, int index, uint32_t info)
{
    g_place(tendrils, edx, index, info);
    void *actor = hero();
    if (g_tubes.kind == g_tubes.none || index < 0 || actor == nullptr || g.weight <= 0 ||
        *reinterpret_cast<void **>(tendrils + 4) != actor || !carnage_is_active() || finisher::is_running()) {
        return;
    }
    const auto tube = (*reinterpret_cast<uint32_t **>(tendrils + 0x24))[index];
    const auto *m = tube != 0 ? *reinterpret_cast<const float **>(tube + 0x14) : nullptr;
    const auto first = tube != 0 ? *reinterpret_cast<uint32_t *>(tube + 0x84) : 0;
    const int count = first != 0 ? static_cast<int>((*reinterpret_cast<uint32_t *>(tube + 0x88) - first) / 12) : 0;
    if (m == nullptr || count < 2 || count > 64) {
        return;
    }
    using width_t = void(__fastcall *)(uint32_t, void *, float);
    const auto set_width = (*reinterpret_cast<width_t *>(*reinterpret_cast<uint32_t *>(tube) + 0x210));
    if (index > 1) {
        // The animation of the throw has a long tentacle of its own, straight ahead: the two real ones take its place
        const auto *a = reinterpret_cast<const float *>(first), *b = a + (count - 1) * 3;
        const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
        if (g_tubes.kind == g_tubes.rope && x * x + y * y + z * z > 2.5f * 2.5f) {
            set_width(tube, nullptr, 0);
        }
        return;
    }
    const point hand = bone_at(actor, HAND[index]);
    point from = hand, to;
    float radius = 0.085f;
    const bool rope = g_tubes.kind == g_tubes.rope;
    if (rope) {
        to = mix(hand, g_tubes.to[index], g_tubes.grown);
    } else {
        const point arm = bone_at(actor, FOREARM[index]);
        const float dx = hand.x - arm.x, dy = hand.y - arm.y, dz = hand.z - arm.z;
        const float length = std::max(std::sqrt(dx * dx + dy * dy + dz * dz), 0.05f), more = g_tubes.grown / length;
        from = mix(arm, hand, 0.45f);
        to = {hand.x + dx * more, hand.y + dy * more, hand.z + dz * more};
        radius = 0.15f;
    }
    const float whole = std::sqrt((to.x - from.x) * (to.x - from.x) + (to.y - from.y) * (to.y - from.y) + (to.z - from.z) * (to.z - from.z));
    const float loose = rope ? std::min(whole * 0.05f, 0.7f) * (1.15f - g_tubes.grown) : 0;  // tight as soon as it holds
    for (int i = 0; i < count; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(count - 1);
        point p = mix(from, to, t);
        const float wave = loose * cd_wave(t * 1.7f + g.time * 2.3f + static_cast<float>(index) * 0.4f) * std::min(1.0f, 4 * t);
        p.y += wave;
        p.x += wave * 0.6f;
        const float dx = p.x - m[12], dy = p.y - m[13], dz = p.z - m[14];
        auto *out = reinterpret_cast<float *>(first + static_cast<uint32_t>(i) * 12);
        out[0] = dx * m[0] + dy * m[1] + dz * m[2];
        out[1] = dx * m[4] + dy * m[5] + dz * m[6];
        out[2] = dx * m[8] + dy * m[9] + dz * m[10];
    }
    *reinterpret_cast<uint8_t *>(tube + 0xBD) = *reinterpret_cast<uint8_t *>(tube + 0xBE) = 1;
    // Its width is a factor of the radius it was made with
    const float own = *reinterpret_cast<float *>(tube + 0xF0);
    set_width(tube, nullptr, own > 0.01f ? radius * 1.3f / own : 0);
}

}  // namespace

namespace carnage_travel {

bool ready() { return g_state == state_t::good; }
bool shows(clip what) { return g.on && g.what == what; }
bool shown() { return g.on; }

float progress()
{
    return g.on && g.to > g.from ? std::clamp((g.time - g.from) / (g.to - g.from), 0.0f, 1.0f) : 1.0f;
}

void show(clip what, float from, float to, float speed, float blend, bool loop)
{
    if (!ready()) {
        return;
    }
    const float seconds = g_clips[what].seconds;
    if (!g.on && g.weight <= 0) {
        g.has_last = false;
        g.lean = g.lean_to;
    }
    g.before = g.last;
    g.blend = g.has_last ? blend : 0;
    g.blended = 0;
    g.on = true;
    g.what = what;
    g.from = g.time = from * seconds;
    g.to = to * seconds;
    g.speed = speed;
    g.loop = loop;
    g.rate = 1 / std::max(blend, 0.02f);
}

void lean(float angle, float speed)
{
    g.lean_to = angle;
    g.lean_speed = speed;
}

void leave(float seconds)
{
    if (g.on) {
        g.on = false;
        g.rate = 1 / std::max(seconds, 0.02f);
        g_tubes.kind = g_tubes.none;
    }
}

void ropes(point left, point right, float grown)
{
    g_tubes.kind = g_tubes.rope;
    g_tubes.to[0] = left;
    g_tubes.to[1] = right;
    g_tubes.grown = std::clamp(grown, 0.02f, 1.0f);
}

void blades(float length)
{
    g_tubes.kind = g_tubes.blade;
    g_tubes.grown = length;
}

void no_tubes() { g_tubes.kind = g_tubes.none; }

void advance(float dt)
{
    g_unasked = 0;
    g.weight = std::clamp(g.weight + (g.on ? dt : -dt) * g.rate, 0.0f, 1.0f);
    if (!g.on && g.weight <= 0) {
        g.lean = g.lean_to = 0;
        return;
    }
    g.lean += (g.lean_to - g.lean) * (1 - std::exp(-g.lean_speed * dt));
    g.blended += dt;
    g.time += dt * g.speed;
    if (g.time > g.to) {
        if (g.loop) {
            const float blend = 0.09f;
            g.before = g.last;
            g.blend = blend;
            g.blended = 0;
            g.time = g.from;
        } else {
            g.time = g.to;
        }
    }
}

void off()
{
    g.on = false;
    g.weight = 0;
    g.has_last = false;
    g.lean = g.lean_to = 0;
    g_tubes.kind = g_tubes.none;
}

}  // namespace carnage_travel

void carnage_travel_patch()
{
    // Slot 6 of the table of nalCharSkeleton: the original or the own version of nalChar_patch in the DLL of the base
    auto *slot = reinterpret_cast<matrices_t *>(0x00891FA0);
    DWORD old = 0;
    const auto now = *reinterpret_cast<const uint32_t *>(slot);
    const bool own_version = now >= 0x01000000;  // behind the program, in a DLL
    if (!carnage_anim_available() || (now != 0x005FB520 && !own_version) ||
        !VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
        g_state = state_t::failed;
        char text[96];
        std::snprintf(text, sizeof(text), "[Carnage] own poses for moving are off, animations %d, slot %08lX", carnage_anim_available(),
                      static_cast<unsigned long>(now));
        usm_log_note(text);
        return;
    }
    g_matrices = *slot;
    *slot = &matrices;
    VirtualProtect(slot, sizeof(*slot), old, &old);

    // The call that lays a tentacle along its bones, finisher_carnage.cpp and finisher_venom.cpp may be in front
    constexpr uint32_t CALL = 0x004F8BB9;
    if (*reinterpret_cast<uint32_t *>(CALL - 4) == 0xCF8B5650 && *reinterpret_cast<uint8_t *>(CALL) == 0xE8 &&
        (*reinterpret_cast<uint32_t *>(CALL + 5) & 0xFFFFFF) == 0x24578B) {
        const uint32_t target = CALL + 5 + *reinterpret_cast<uint32_t *>(CALL + 1);
        MEMORY_BASIC_INFORMATION own{}, theirs{};
        VirtualQuery(reinterpret_cast<const void *>(&place_tube), &own, sizeof(own));
        VirtualQuery(reinterpret_cast<const void *>(target), &theirs, sizeof(theirs));
        if (target == 0x004E02A0 || theirs.AllocationBase == own.AllocationBase) {
            g_place = reinterpret_cast<place_t>(target);
            REDIRECT(CALL, place_tube);
        }
    }
    if (g_place == nullptr) {
        usm_log_note("[Carnage] tentacles stay where the game puts them");
    }
}
