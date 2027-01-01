#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// Gestures the game has no animation for (waving, taking a picture, high five, selfie). They are put on top of the pose
// of a running animation: arms by inverse kinematics, head towards a point, stance a little higher. Everything works on
// the finished bone matrices of a figure, in its own space (x right, y up, z forward, row vectors, position in row 3).
// No dependency on the game, so work\people\pose can show the same gestures as pictures.
namespace city_pose {

struct vec {
    float x = 0, y = 0, z = 0;
};

inline vec operator+(vec a, vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline vec operator-(vec a, vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline vec operator*(vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(vec a, vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline vec cross(vec a, vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(vec a) { return std::sqrt(dot(a, a)); }
inline vec unit(vec a, vec otherwise = {0, 1, 0})
{
    const float l = length(a);
    return l > 1e-5f ? a * (1 / l) : otherwise;
}
inline vec mix(vec a, vec b, float t) { return a + (b - a) * t; }
inline float smooth(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
// 0 before a, 1 behind b
inline float ramp(float a, float b, float t) { return smooth((t - a) / (b - a)); }

struct rotation {
    vec r[3]{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
};

inline vec operator*(vec v, const rotation &m) { return m.r[0] * v.x + m.r[1] * v.y + m.r[2] * v.z; }
inline rotation operator*(const rotation &a, const rotation &b) { return {{a.r[0] * b, a.r[1] * b, a.r[2] * b}}; }
inline rotation inverse(const rotation &a)
{
    return {{{a.r[0].x, a.r[1].x, a.r[2].x}, {a.r[0].y, a.r[1].y, a.r[2].y}, {a.r[0].z, a.r[1].z, a.r[2].z}}};
}

inline rotation about(vec axis, float angle)
{
    const float c = std::cos(angle), s = std::sin(angle), k = 1 - c;
    const vec a = unit(axis);
    return {{{c + a.x * a.x * k, a.x * a.y * k + a.z * s, a.x * a.z * k - a.y * s},
             {a.x * a.y * k - a.z * s, c + a.y * a.y * k, a.y * a.z * k + a.x * s},
             {a.x * a.z * k + a.y * s, a.y * a.z * k - a.x * s, c + a.z * a.z * k}}};
}

// Axis and angle of a rotation, angle from 0 to pi
inline float angle_of(const rotation &m, vec &axis)
{
    const float c = std::clamp((m.r[0].x + m.r[1].y + m.r[2].z - 1) * 0.5f, -1.0f, 1.0f);
    const float angle = std::acos(c);
    axis = {m.r[1].z - m.r[2].y, m.r[2].x - m.r[0].z, m.r[0].y - m.r[1].x};
    if (length(axis) < 1e-3f && c < 0) {  // half a turn: the axis is on the diagonal
        const float x = m.r[0].x + 1, y = m.r[1].y + 1, z = m.r[2].z + 1;
        axis = x > y && x > z ? vec{x, m.r[0].y, m.r[0].z} : y > z ? vec{m.r[1].x, y, m.r[1].z} : vec{m.r[2].x, m.r[2].y, z};
    }
    axis = unit(axis);
    return angle;
}

inline rotation part_of(const rotation &m, float t)
{
    vec axis;
    const float angle = angle_of(m, axis);
    return about(axis, angle * t);
}

using matrix = float[16];

inline vec position(const matrix &m) { return {m[12], m[13], m[14]}; }
inline rotation axes(const matrix &m) { return {{unit({m[0], m[1], m[2]}), unit({m[4], m[5], m[6]}), unit({m[8], m[9], m[10]})}}; }

inline void turn(matrix &m, const rotation &r, vec pivot)
{
    for (int i = 0; i < 3; ++i) {
        const vec v = vec{m[i * 4], m[i * 4 + 1], m[i * 4 + 2]} * r;
        m[i * 4] = v.x, m[i * 4 + 1] = v.y, m[i * 4 + 2] = v.z;
    }
    const vec p = (position(m) - pivot) * r + pivot;
    m[12] = p.x, m[13] = p.y, m[14] = p.z;
}

// ---------------------------------------------------------------------------------------------

struct range {
    uint8_t first, last;
};

struct arm_bones {
    uint8_t clavicle, upper, fore, hand;
    range hand_part;   // hand and fingers
    uint8_t extra[4];  // clavicle pivot, upper arm pivot, two bones that share the twist of the forearm. 0 = none
    uint8_t first_finger;  // four times three bones from the index finger on, without the thumb. 0 = a hand in one piece
};

struct leg_bones {
    uint8_t thigh, calf, foot, toe;
};

struct skeleton {
    int bones;
    uint8_t spine[3];  // the lowest first
    uint8_t neck, head;
    uint8_t neck_end;  // last bone of neck and head
    uint8_t first_above;  // first and last bone that follow the lowest spine bone
    uint8_t last_above;
    arm_bones arm[2];  // left (-x), right
    leg_bones leg[2];
    float tilt[4];     // how far spine, chest, neck and head lean back in the bind pose, radians
};

// Signs of the axes of a hand, the same on both sides (seen in work\people pictures)
inline constexpr float FINGER_BEND = -1;
inline constexpr float FINGER_SPREAD = 1;

inline constexpr skeleton PEDESTRIAN{
    21, {1, 2, 2}, 3, 4, 4, 1, 12,
    {{5, 6, 7, 8, {8, 8}, {}, 0}, {9, 10, 11, 12, {12, 12}, {}, 0}},
    {{13, 14, 15, 16}, {17, 18, 19, 20}}, {0, 0, 0.01f, -0.16f}};

inline constexpr skeleton PEDESTRIAN_WOMAN{
    21, {1, 2, 2}, 3, 4, 4, 1, 12,
    {{5, 6, 7, 8, {8, 8}, {}, 0}, {9, 10, 11, 12, {12, 12}, {}, 0}},
    {{13, 14, 15, 16}, {17, 18, 19, 20}}, {0, 0, -0.33f, -0.25f}};

// Spider-Man and his other suits
inline constexpr skeleton SPIDER_MAN{
    66, {1, 2, 3}, 4, 5, 6, 1, 57,
    {{7, 8, 9, 10, {10, 26}, {30, 27, 28, 29}, 14},
     {31, 32, 33, 34, {34, 50}, {54, 51, 52, 53}, 38}},
    {{58, 59, 60, 61}, {62, 63, 64, 65}}, {0.09f, 0.13f, -1.0f, -0.31f}};

// Peter Parker, with and without the hood: one more bone on place 4, a fixed root of the neck that goes with the chest. All
// bones behind it have a number one higher; the game gives them exactly the turns of Spider-Man's bones
inline constexpr skeleton PETER{
    67, {1, 2, 3}, 5, 6, 7, 1, 58,
    {{8, 9, 10, 11, {11, 27}, {31, 28, 29, 30}, 15},
     {32, 33, 34, 35, {35, 51}, {55, 52, 53, 54}, 39}},
    {{59, 60, 61, 62}, {63, 64, 65, 66}}, {0.09f, 0.13f, -1.0f, -0.31f}};
inline constexpr int NECK_ROOT = 4;

// Is this figure built like PETER? His bone 8 is the short collar bone, Spider-Man's the upper arm
inline bool is_peter(const matrix *m, int count)
{
    if (m == nullptr || count < PETER.bones || count > PETER.bones + 4) {
        return false;
    }
    for (const auto &a : PETER.arm) {
        const float collar = length(position(m[a.upper]) - position(m[a.clavicle])), upper = length(position(m[a.fore]) - position(m[a.upper])),
                    fore = length(position(m[a.hand]) - position(m[a.fore]));
        if (!(collar > 0.05f && collar < 0.19f && upper > 0.2f && upper < 0.34f && fore > 0.18f && fore < 0.34f)) {
            return false;
        }
    }
    return true;
}

enum side_id { LEFT, RIGHT };

struct arm_goal {
    float weight = 0;
    vec hand;                  // wrist, seen from the shoulder, in arm lengths
    vec elbow{0, -1, 0};       // where the elbow points
    vec fingers{0, 1, 0};
    vec palm{0, 0, 1};
    float raise = 0;           // shoulder, radians upwards
    float open = 0;            // 1 = fingers straight
    float sign = 0;            // 1 = middle and ring finger bent, the others straight: Spider-Man's web sign
};

// A recorded gesture of the game for the upper body, see city_gestures.inc
struct clip {
    const int16_t *data;
    int frames;
    float seconds;
};

struct pose_goal {
    const clip *recorded = nullptr;  // below everything else
    float frame = 0;
    float recorded_weight = 0;
    float open_hands = 0;      // on top of it
    arm_goal arm[2];
    float look = 0;            // weight
    vec look_at{0, 0, 1};      // direction from the head
    float lean = 0;            // upper body: radians to the right
    float bow = 0;             // forwards
    float twist = 0;           // to the left
    float upright = 0;         // share of a straight back, for Spider-Man, who crouches while he waits
    float higher = 0;          // pelvis, metres; the feet stay where they are
};

// Where the hands are afterwards, for the phone and for hands that meet
struct result {
    matrix hand[2];
};

template <typename Bones>
void turn_range(Bones *m, range r, const rotation &by, vec pivot)
{
    for (int i = r.first; i <= r.last; ++i) {
        turn(m[i], by, pivot);
    }
}

inline void turn_extra(matrix *m, uint8_t bone, const rotation &by, vec pivot)
{
    if (bone != 0) {
        turn(m[bone], by, pivot);
    }
}

// The middle joint of two bones with the lengths a and b from "from" to "to"
inline vec bend(vec from, vec &to, float a, float b, vec pole)
{
    vec d = to - from;
    const float reach = std::clamp(length(d), std::abs(a - b) + 0.02f, (a + b) * 0.992f);
    d = unit(d);
    to = from + d * reach;
    const float along = (a * a - b * b + reach * reach) / (2 * reach);
    const float aside = std::sqrt(std::max(a * a - along * along, 0.0f));
    const vec side = unit(pole - d * dot(pole, d), unit(cross(d, {1, 0, 0}), {0, 0, 1}));
    return from + d * along + side * aside;
}

// Frame of an arm bone: x against its direction, y = axis of the elbow
inline rotation bone_frame(vec direction, vec hinge)
{
    const vec x = unit(direction) * -1;
    const vec y = unit(hinge - x * dot(hinge, x), {1, 0, 0});
    return {{x, y, cross(x, y)}};
}

// From the shoulder outwards, each bone by its share. A half blended arm bends as an arm does.
inline void set_arm(matrix *m, const arm_bones &a, const rotation &upper, const rotation &fore, const rotation &hand, float weight)
{
    const vec shoulder = position(m[a.upper]);
    const rotation by_upper = part_of(inverse(axes(m[a.upper])) * upper, weight);
    turn(m[a.upper], by_upper, shoulder);
    turn_extra(m, a.extra[1], by_upper, shoulder);
    turn(m[a.fore], by_upper, shoulder);
    turn_extra(m, a.extra[2], by_upper, shoulder);
    turn_extra(m, a.extra[3], by_upper, shoulder);
    turn_range(m, a.hand_part, by_upper, shoulder);

    const vec joint = position(m[a.fore]);
    const rotation by_fore = part_of(inverse(axes(m[a.fore])) * fore, weight);
    turn(m[a.fore], by_fore, joint);
    turn_extra(m, a.extra[2], by_fore, joint);
    turn_extra(m, a.extra[3], by_fore, joint);
    turn_range(m, a.hand_part, by_fore, joint);

    const vec wrist = position(m[a.hand]);
    const rotation by_hand = part_of(inverse(axes(m[a.hand])) * hand, weight);
    // The part of it that is a twist of the forearm goes into the forearm, as it does in a real arm
    vec axis;
    const float angle = angle_of(by_hand, axis);
    const vec along = unit(wrist - joint);
    const float twist = std::clamp(2 * std::atan2(std::sin(angle / 2) * dot(axis, along), std::cos(angle / 2)), -2.6f, 2.6f);
    if (a.extra[2] != 0) {
        turn_extra(m, a.extra[2], about(along, twist * 0.33f), joint);
        turn_extra(m, a.extra[3], about(along, twist * 0.66f), joint);
    } else {
        turn(m[a.fore], about(along, twist * 0.45f), joint);
    }
    turn_range(m, a.hand_part, by_hand, wrist);
}

// weight 1: straight, slightly bent as a relaxed hand is, or the web sign
inline void pose_fingers(matrix *m, const arm_bones &a, float weight, float sign)
{
    if (weight <= 0 || a.first_finger == 0) {
        return;
    }
    static constexpr float RELAXED[] = {0.05f, 0.16f, 0.14f};
    static constexpr float BENT[] = {1.35f, 1.45f, 0.8f};
    static constexpr float SPREAD[] = {0.13f, 0.03f, -0.06f, -0.17f};
    const rotation hand = axes(m[a.hand]);
    for (int finger = 0; finger < 4; ++finger) {
        const bool bent = finger == 1 || finger == 2;
        float angle = 0;
        for (int i = 0; i < 3; ++i) {
            const int bone = a.first_finger + finger * 3 + i;
            angle += bent ? RELAXED[i] + (BENT[i] - RELAXED[i]) * sign : RELAXED[i];
            const rotation wanted = about({0, 1, 0}, angle * FINGER_BEND) * about({0, 0, 1}, SPREAD[finger] * FINGER_SPREAD) * hand;
            const rotation by = part_of(inverse(axes(m[bone])) * wanted, weight);
            const vec knuckle = position(m[bone]);
            for (int k = i; k < 3; ++k) {
                turn(m[a.first_finger + finger * 3 + k], by, knuckle);
            }
        }
    }
}

inline void turn_clavicle(matrix *m, const arm_bones &a, const rotation &by)
{
    const vec pivot = position(m[a.clavicle]);
    turn(m[a.clavicle], by, pivot);
    turn(m[a.upper], by, pivot);
    turn(m[a.fore], by, pivot);
    turn_range(m, a.hand_part, by, pivot);
    for (const auto bone : a.extra) {
        turn_extra(m, bone, by, pivot);
    }
}

inline rotation from_quaternion(const float (&q)[4])
{
    const float l = 1 / std::sqrt(std::max(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3], 1e-6f));
    const float x = q[0] * l, y = q[1] * l, z = q[2] * l, w = q[3] * l;
    return {{{1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)},
             {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)},
             {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)}}};
}

inline rotation bind_of(float tilt)
{
    const float c = std::cos(tilt), n = std::sin(tilt);
    return {{{0, -c, n}, {-1, 0, 0}, {0, -n, -c}}};
}

// Upper body of a recorded gesture; hips and legs stay with the animation of the game
inline void play(const skeleton &s, matrix *m, const clip &c, float frame, float weight)
{
    frame = std::clamp(frame, 0.0f, static_cast<float>(c.frames - 1));
    const int first = std::min(static_cast<int>(frame), c.frames - 2);
    const float part = frame - static_cast<float>(first);
    rotation bone[12];
    for (int i = 0; i < 12; ++i) {
        const int16_t *a = c.data + (first * 12 + i) * 4;
        const int16_t *b = a + 48;
        float q[4];
        for (int k = 0; k < 4; ++k) {
            q[k] = (static_cast<float>(a[k]) * (1 - part) + static_cast<float>(b[k]) * part) / 32767.0f;
        }
        bone[i] = from_quaternion(q);
    }

    const auto follow = [&](int from, int to, float tilt, const rotation &by) {
        turn_range(m, {static_cast<uint8_t>(from), static_cast<uint8_t>(to)},
                   part_of(inverse(axes(m[from])) * (bind_of(tilt) * by), weight), position(m[from]));
    };
    follow(s.spine[0], s.last_above, s.tilt[0], bone[0]);
    if (s.spine[1] != s.spine[2]) {
        follow(s.spine[1], s.last_above, 0, bone[0] * part_of(inverse(bone[0]) * bone[1], 0.5f));
    }
    follow(s.spine[2], s.last_above, s.tilt[1], bone[1]);
    follow(s.neck, s.neck_end, s.tilt[2], bone[2]);
    follow(s.head, s.neck_end, s.tilt[3], bone[3]);
    for (int i = 0; i < 2; ++i) {
        const auto &arm = s.arm[i];
        const rotation *b = bone + 4 + i * 4;
        turn_clavicle(m, arm, part_of(inverse(axes(m[arm.clavicle])) * b[0], weight));
        set_arm(m, arm, b[1], b[2], b[3], weight);
    }
}

inline void apply_arm(matrix *m, const arm_bones &a, bool right, const arm_goal &g)
{
    if (g.weight <= 0) {
        return;
    }
    if (std::abs(g.raise) > 1e-5f) {
        turn_clavicle(m, a, about({0, 0, 1}, (right ? g.raise : -g.raise) * g.weight));
    }

    const vec shoulder = position(m[a.upper]);
    const float upper = length(position(m[a.fore]) - shoulder);
    const float fore = length(position(m[a.hand]) - position(m[a.fore]));
    vec hand = shoulder + g.hand * (upper + fore);
    const vec elbow = bend(shoulder, hand, upper, fore, g.elbow);
    const vec hinge = unit(cross(elbow - shoulder, hand - elbow), {1, 0, 0});

    const vec fingers = unit(g.fingers);
    const vec palm = unit(g.palm - fingers * dot(g.palm, fingers), {0, 0, 1});
    set_arm(m, a, bone_frame(elbow - shoulder, hinge), bone_frame(hand - elbow, hinge), {{fingers * -1, cross(palm, fingers), palm * -1}}, g.weight);

    pose_fingers(m, a, std::max(g.open, g.sign) * g.weight, g.sign);
}

// For motion.cpp: his own stance gives way while a greeting or a pizza moves the arms of this figure
inline const matrix *g_watched = nullptr;
inline bool g_watched_moved = false;

inline void apply(const skeleton &s, matrix *m, const pose_goal &g, result *out = nullptr)
{
    g_watched_moved = g_watched_moved || m == g_watched;
    if (std::abs(g.higher) > 1e-5f) {
        vec feet[2];
        for (int i = 0; i < 2; ++i) {
            feet[i] = position(m[s.leg[i].foot]);
        }
        for (int i = 0; i < s.bones; ++i) {
            m[i][13] += g.higher;
        }
        for (int i = 0; i < 2; ++i) {
            const auto &leg = s.leg[i];
            const vec hip = position(m[leg.thigh]);
            const vec old_knee = position(m[leg.calf]);
            const vec old_foot = position(m[leg.foot]);
            const float a = length(old_knee - hip), b = length(old_foot - old_knee);
            const rotation foot_old = axes(m[leg.foot]);
            const vec line = unit(old_foot - hip);
            vec foot = feet[i];
            const vec knee = bend(hip, foot, a, b, (old_knee - hip) - line * dot(old_knee - hip, line));
            const auto swing = [](vec from, vec to) {
                const vec n = cross(from, to);
                return about(unit(n, {1, 0, 0}), std::atan2(length(n), dot(from, to)));
            };
            const rotation first = swing(old_knee - hip, knee - hip);
            for (const auto bone : {leg.thigh, leg.calf, leg.foot, leg.toe}) {
                turn(m[bone], first, hip);
            }
            const vec joint = position(m[leg.calf]);
            const rotation second = swing(position(m[leg.foot]) - joint, foot - joint);
            for (const auto bone : {leg.calf, leg.foot, leg.toe}) {
                turn(m[bone], second, joint);
            }
            const rotation back = inverse(axes(m[leg.foot])) * foot_old;  // flat on the ground again
            const vec ankle = position(m[leg.foot]);
            turn(m[leg.foot], back, ankle);
            turn(m[leg.toe], back, ankle);
        }
    }

    if (g.recorded != nullptr && g.recorded_weight > 0) {
        play(s, m, *g.recorded, g.frame, g.recorded_weight);
        for (const auto &arm : s.arm) {
            pose_fingers(m, arm, g.open_hands * g.recorded_weight, 0);
        }
    }

    if (g.upright > 0) {
        const auto straighten = [&](int from, int to, float tilt) {
            turn_range(m, {static_cast<uint8_t>(from), static_cast<uint8_t>(to)}, part_of(inverse(axes(m[from])) * bind_of(tilt), g.upright),
                       position(m[from]));
        };
        straighten(s.spine[0], s.last_above, s.tilt[0]);
        straighten(s.spine[2], s.last_above, s.tilt[1]);
        straighten(s.neck, s.neck_end, s.tilt[2]);
    }

    if (std::abs(g.lean) + std::abs(g.bow) + std::abs(g.twist) > 1e-5f) {
        // Half in each of two joints. The neck takes most of it back, people keep their head upright.
        const rotation part = about({0, 0, 1}, -g.lean * 0.5f) * about({1, 0, 0}, g.bow * 0.5f) * about({0, 1, 0}, -g.twist * 0.5f);
        for (const int joint : {0, 1}) {
            const vec pivot = position(m[s.spine[joint]]);
            for (int i = s.spine[joint]; i <= s.last_above; ++i) {
                turn(m[i], part, pivot);
            }
        }
        turn_range(m, {s.neck, s.neck_end}, inverse(part), position(m[s.neck]));
    }

    if (g.look > 0) {
        const vec now = vec{0, 0, 1} * (inverse(bind_of(s.tilt[3])) * axes(m[s.head]));
        const vec to = unit(g.look_at, {0, 0, 1});
        const float yaw_now = std::atan2(now.x, now.z), pitch_now = std::asin(std::clamp(now.y, -1.0f, 1.0f));
        const float yaw = std::clamp(std::atan2(to.x, to.z), -1.15f, 1.15f);
        const float pitch = std::clamp(std::asin(std::clamp(to.y, -1.0f, 1.0f)), -0.55f, 0.7f);
        const float dy = (yaw - yaw_now) * g.look, dp = (pitch - pitch_now) * g.look;
        const auto part = [&](float share) {
            const float middle = yaw_now + dy * 0.5f;
            const vec right{std::cos(middle), 0, -std::sin(middle)};
            return about(right, -dp * share) * about({0, 1, 0}, dy * share);
        };
        turn_range(m, {s.neck, s.neck_end}, part(0.4f), position(m[s.neck]));
        turn_range(m, {s.head, s.neck_end}, part(0.6f), position(m[s.head]));
    }

    for (int i = 0; i < 2; ++i) {
        apply_arm(m, s.arm[i], i == RIGHT, g.arm[i]);
        if (out != nullptr) {
            std::copy_n(m[s.arm[i].hand], 16, out->hand[i]);
        }
    }
}

}  // namespace city_pose
