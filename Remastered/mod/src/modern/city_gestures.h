#pragma once

#include "city_pose.h"
#include "motion_data.h"

// The gestures themselves: goals for arms, head and body over time. See city_pose.h.
namespace city_pose {

#include "city_gestures.inc"

enum gesture_id {
    NO_GESTURE,
    WAVE,         // recorded: one hand, beside the head
    FIST,         // recorded: one arm up high (the woman crosses her hands on her chest afterwards)
    THANKS,       // recorded: hands on the heart
    CALM,         // recorded: backs away with raised hands
    FRIGHT,       // recorded: looks around in fear, hands up
    HEAD,         // recorded: both hands over the head
    BIG_WAVE,     // both arms above the head
    SMALL_WAVE,   // from the elbow
    PICTURE,      // holds a phone with one or both hands and follows the hero
    HIGH_FIVE,    // one hand up, meets the other one
    SELFIE,       // holds the phone at arm's length
    SELFIE_POSE,  // the other person in the picture
    HERO_WAVE, HERO_FIVE, HERO_SELFIE, HERO_STAND,
    LOOK,         // only the head follows the hero, the rest goes on with whatever it does
    GESTURE_COUNT
};

inline constexpr float FIVE_CONTACT = 0.78f;  // seconds until the hands meet

struct gesture_input {
    float time = 0;      // since the start
    float length = 3;    // whole time, with fading in and out
    float fade = 1;      // additional weight, for breaking off
    float variant = 0;   // 0 to 1, different for everybody
    vec target{0, 1.7f, 3};  // what it is about (head of the other one), seen from the figure's origin
    vec meet{0, 0, 0};       // high five: where the palms meet; selfie: where the phone is held
    bool left_handed = false;
    bool woman = false;
};

inline arm_goal mirrored(arm_goal g)
{
    g.hand.x = -g.hand.x, g.elbow.x = -g.elbow.x, g.fingers.x = -g.fingers.x, g.palm.x = -g.palm.x;
    return g;
}

inline constexpr float PI = 3.14159265f;

// The waving repeats the part in which the hand goes to and fro once. The other gestures are played once or, if they end
// as they begin, over and over.
inline float recorded_frame(int index, const clip &c, float t, float end)
{
    const float rate = static_cast<float>(c.frames - 1) / c.seconds;
    float frame = t * rate;
    if (index == 0) {
        constexpr float FROM = 6, TO = 14;
        const float turns = std::max(std::round((end * rate - static_cast<float>(c.frames - 1)) / (TO - FROM)), 0.0f);
        const float extra = turns * (TO - FROM);
        frame = frame < TO ? frame : frame < TO + extra ? FROM + std::fmod(frame - FROM, TO - FROM) : frame - extra;
    } else if (index >= 3) {
        frame = std::fmod(frame, static_cast<float>(c.frames - 1));
    }
    return frame;
}

// Length that fits: whole turns of the hand
inline float good_length(gesture_id id, bool woman, float wanted)
{
    if (id == WAVE || id == HERO_WAVE) {
        const clip &c = CLIPS[0][woman ? 1 : 0];
        const float turn = 8 * c.seconds / static_cast<float>(c.frames - 1);
        return c.seconds + std::max(std::round((wanted - c.seconds) / turn), 0.0f) * turn;
    }
    if (id == FIST || id == THANKS) {
        return CLIPS[id - WAVE][woman ? 1 : 0].seconds;
    }
    return wanted;
}

// How the right hand holds the phone, seen by the person: x right, y up, z away from the face. The phone stands upright, the
// fingers lie behind it, and its upper part looks out over the hand, so that it is seen from all sides.
struct grip {
    vec fingers, palm;
    vec middle;  // of the phone, from the wrist
};

inline grip make_grip(vec fingers, vec palm, float along, float above, float aside)
{
    grip g;
    g.fingers = unit(fingers);
    g.palm = unit(palm - g.fingers * dot(palm, g.fingers));
    g.middle = g.fingers * along + g.palm * aside + vec{0, above, 0};
    return g;
}

inline grip one_hand() { return make_grip({-0.72f, 0.62f, 0.3f}, {-0.1f, 0, -1}, 0.13f, 0.045f, 0.037f); }
inline grip both_hands() { return make_grip({-0.08f, 0.62f, 0.75f}, {-1, 0, 0}, 0.10f, 0.055f, 0.076f); }

inline bool uses_both_hands(const gesture_input &in) { return in.variant > 0.5f; }

inline grip mirrored(grip g)
{
    g.fingers.x = -g.fingers.x, g.palm.x = -g.palm.x, g.middle.x = -g.middle.x;
    return g;
}

// Axes of the look along "sight": right, up, forwards
inline rotation view_along(vec sight)
{
    const vec right = unit(cross({0, 1, 0}, sight), {1, 0, 0});
    return {{right, cross(sight, right), sight}};
}

// head and shoulders: positions in the pose of this moment
inline pose_goal make_goal(gesture_id id, const gesture_input &in, const skeleton &s, const matrix *m)
{
    pose_goal g;
    const float t = in.time;
    const float end = in.length;
    const float whole = ramp(0, 0.35f, t) * (1 - ramp(end - 0.4f, end, t)) * in.fade;
    const int main = in.left_handed ? LEFT : RIGHT;
    const int other = 1 - main;
    const float side = in.left_handed ? -1.0f : 1.0f;
    const vec head = position(m[s.head]) + vec{0, 0.06f, 0.04f};
    const auto &arm = s.arm[main];
    const vec shoulder = position(m[arm.upper]);
    const float reach = length(position(m[arm.fore]) - shoulder) + length(position(m[arm.hand]) - position(m[arm.fore]));
    const auto to_arm = [&](vec point) { return (point - shoulder) * (1 / reach); };
    const vec toward = unit(in.target - head, {0, 0, 1});
    const auto put = [&](int which, arm_goal goal) { g.arm[which] = in.left_handed ? mirrored(goal) : goal; };

    g.look = whole * 0.9f;
    g.look_at = toward;

    switch (id) {
    case WAVE:
    case HERO_WAVE:
    case FIST:
    case THANKS:
    case CALM:
    case FRIGHT:
    case HEAD: {
        const int index = id == HERO_WAVE ? 0 : id - WAVE;
        const clip &c = CLIPS[index][in.woman ? 1 : 0];
        g.recorded = &c;
        g.frame = recorded_frame(index, c, t, end);
        // CALM to HEAD start in the middle of the movement, the others with hanging arms
        g.recorded_weight = (index >= 3 ? ramp(0, 0.45f, t) * (1 - ramp(end - 0.5f, end, t)) : ramp(0, 0.2f, t) * (1 - ramp(end - 0.25f, end, t))) * in.fade;
        g.look = whole * (index >= 3 || index == 2 ? 0.0f : 0.8f);
        if (id == HERO_WAVE) {
            g.higher = 0.2f * whole;
            g.open_hands = 1;
        }
        break;
    }
    case BIG_WAVE: {
        const float phase = (t - 0.3f) * (1.35f + 0.35f * in.variant) * 2 * PI;
        const float size = ramp(0.25f, 0.6f, t) * (1 - ramp(end - 0.6f, end - 0.25f, t));
        const float swing = std::sin(phase) * size, late = std::sin(phase - 0.6f) * size;
        arm_goal a;
        a.weight = whole;
        a.hand = {0.24f + 0.24f * swing, 0.9f, 0.12f};
        a.elbow = {1, 0.1f, 0.15f};
        a.fingers = {0.1f + 0.5f * late, 1, 0};
        a.palm = {0, 0, 1};
        a.raise = 0.35f;
        g.arm[RIGHT] = a;
        a.hand.x = 0.24f - 0.24f * swing;  // both to the same side
        a.fingers.x = 0.1f - 0.5f * late;
        g.arm[LEFT] = mirrored(a);
        g.lean = 0.06f * swing;
        g.higher = 0.02f * std::abs(std::sin(phase * 0.5f)) * size;
        break;
    }
    case SMALL_WAVE: {
        const float phase = (t - 0.3f) * (2.0f + 0.5f * in.variant) * 2 * PI;
        const float size = ramp(0.25f, 0.5f, t) * (1 - ramp(end - 0.5f, end - 0.2f, t));
        const float swing = std::sin(phase) * size;
        arm_goal a;
        a.weight = whole;
        a.hand = {0.42f + 0.05f * swing, 0.02f, 0.52f};
        a.elbow = {0.55f, -1, -0.3f};
        a.fingers = {0.1f + 0.45f * swing, 1, 0.1f};
        a.palm = {-0.1f, 0, 1};
        put(main, a);
        break;
    }
    case PICTURE: {
        // Phone in front of the face, on the line of sight
        const float up = ramp(0, 0.5f, t) * (1 - ramp(end - 0.5f, end, t)) * in.fade;
        const float yaw = std::clamp(std::atan2(toward.x, toward.z), -0.7f, 0.7f);
        const float pitch = std::clamp(std::asin(std::clamp(toward.y, -1.0f, 1.0f)), -0.4f, 0.75f);
        const vec sight{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
        const rotation view = view_along(sight);
        const bool both = uses_both_hands(in);
        const vec phone = head + sight * 0.44f + view.r[0] * (both ? 0.0f : 0.09f * side) + vec{0, -0.15f, 0};
        for (const int i : {LEFT, RIGHT}) {
            if (!both && i != main) {
                continue;
            }
            const float k = i == RIGHT ? 1.0f : -1.0f;
            const grip hold = i == RIGHT ? (both ? both_hands() : one_hand()) : mirrored(both ? both_hands() : one_hand());
            arm_goal a;
            a.weight = up;
            a.fingers = hold.fingers * view;
            a.palm = hold.palm * view;
            a.hand = (phone - hold.middle * view - position(m[s.arm[i].upper])) * (1 / reach);
            a.elbow = {0.45f * k, -1, 0};
            a.raise = 0.05f;
            g.arm[i] = a;
        }
        g.look = up;
        g.bow = -0.04f * up;
        break;
    }
    case HIGH_FIVE:
    case HERO_FIVE: {
        // Up, a little back, then to the meeting point, a short stop, down
        const vec wrist = in.meet - vec{0, 0.10f, 0};
        const vec hit = to_arm(wrist);
        const vec back = hit + vec{0.14f * side, 0.08f, -0.36f};
        const float strike = ramp(FIVE_CONTACT - 0.16f, FIVE_CONTACT, t);
        const float after = ramp(FIVE_CONTACT + 0.05f, FIVE_CONTACT + 0.42f, t);
        arm_goal a;
        a.hand = mix(mix(back, hit, strike * strike), hit + vec{0.12f * side, 0.02f, -0.3f}, after);
        a.hand.x *= side;
        a.elbow = {0.8f, -0.8f, -0.25f};
        a.fingers = {0.05f, 1, -0.25f + 0.33f * strike};
        a.palm = {0, 0.05f, 1};
        a.raise = 0.2f;
        a.open = 1;
        a.weight = ramp(0, 0.42f, t) * (1 - ramp(end - 0.5f, end, t)) * in.fade;
        put(main, a);
        g.twist = side * (-0.16f + 0.34f * strike - 0.18f * after) * a.weight;
        g.bow = 0.05f * strike * (1 - after) * a.weight;
        if (id == HERO_FIVE) {
            g.higher = 0.22f * a.weight;
            g.upright = 0.85f * a.weight;
        }
        break;
    }
    case SELFIE: {
        const float up = ramp(0, 0.55f, t) * (1 - ramp(end - 0.55f, end, t)) * in.fade;
        const vec lens = unit(in.meet - head, {0, 0.2f, 1});
        // The phone looks at the middle between the two heads
        const bool near_by = length(in.target - head) < 1.3f;
        const rotation view = view_along(unit(in.meet - (near_by ? mix(head, in.target, 0.5f) : head), {0, 0, 1}));
        const grip hold = in.left_handed ? mirrored(one_hand()) : one_hand();
        arm_goal a;
        a.weight = up;
        a.hand = to_arm(in.meet - hold.middle * view);
        a.elbow = {0.5f * side, -1, 0};
        a.fingers = hold.fingers * view;
        a.palm = hold.palm * view;
        a.raise = 0.12f;
        g.arm[main] = a;
        g.look = up;
        g.look_at = lens;
        g.lean = -0.09f * side * up;  // the heads come together
        arm_goal b;  // the other hand greets into the picture
        b.weight = up * in.variant;
        b.hand = {0.12f, -0.22f, 0.5f};  // not into the face of the hero
        b.elbow = {0.5f, -1, -0.2f};
        b.fingers = {0.12f, 1, 0.1f};
        b.palm = {0, 0, 1};
        g.arm[other] = in.left_handed ? b : mirrored(b);
        break;
    }
    case SELFIE_POSE:
    case HERO_SELFIE: {
        // The hand on the outer side makes the web sign, the head leans in
        const float up = ramp(0.1f, 0.6f, t) * (1 - ramp(end - 0.5f, end, t)) * in.fade;
        const vec lens = unit(in.meet - head, {0, 0.2f, 1});
        arm_goal a;
        a.weight = up;
        a.hand = {0.46f, 0.16f, 0.42f};
        a.elbow = {0.7f, -1, -0.2f};
        a.fingers = {0.1f, 0.55f, 0.85f};
        a.palm = {-0.1f, 1, -0.5f};
        a.sign = 1;
        a.raise = 0.06f;
        put(main, a);
        g.look = up;
        g.look_at = lens;
        g.lean = -0.1f * side * up;
        if (id == HERO_SELFIE) {
            g.higher = 0.22f * up;
            g.upright = 0.7f * up;
        }
        break;
    }
    case HERO_STAND:
        g.higher = 0.16f * whole;
        break;
    case LOOK:  // nobody turns the head backwards
        g.look *= 1 - ramp(1.45f, 2.1f, std::abs(std::atan2(toward.x, toward.z)));
        break;
    default:
        g.look = 0;
        break;
    }
    return g;
}

// The phone in the hand that holds it: middle and axes (right, up, out of the screen), size from 0 to 1
struct phone_place {
    vec middle, up, right, out;
    float size = 0;
    bool visible = false;
};

// It is fixed to the finished hand, so it follows every movement of it
inline phone_place phone_of(gesture_id id, const gesture_input &in, const skeleton &s, const matrix *m)
{
    phone_place p;
    if (id != PICTURE && id != SELFIE) {
        return p;
    }
    const grip right_hand = id == PICTURE && uses_both_hands(in) ? both_hands() : one_hand();
    const grip hold = in.left_handed ? mirrored(right_hand) : right_hand;
    const auto &bone = m[s.arm[in.left_handed ? LEFT : RIGHT].hand];
    const rotation planned{{hold.fingers * -1, cross(hold.palm, hold.fingers), hold.palm * -1}};
    const rotation to_figure = inverse(planned) * axes(bone);
    p.right = vec{-1, 0, 0} * to_figure;  // seen from the front, from where the screen looks
    p.up = vec{0, 1, 0} * to_figure;
    p.out = vec{0, 0, -1} * to_figure;
    p.middle = position(bone) + hold.middle * to_figure;
    p.size = ramp(0.08f, 0.26f, in.time) * (1 - ramp(in.length - 0.24f, in.length - 0.08f, in.time)) * ramp(0, 0.4f, in.fade);
    p.visible = p.size > 0.05f;
    return p;
}

}  // namespace city_pose
