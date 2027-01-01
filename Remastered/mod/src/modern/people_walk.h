#pragma once

#include "city_pose.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

// Passers-by move more naturally. Works on the finished bone matrices of one figure (its own space: x right, y up,
// z forward), after the animation of the game and before the picture. Place, direction and speed of the figure are read,
// never changed: where people walk, how they flee and what missions need stays with the game.
//
// Order: 1. pictures between the 30 poses a second, 2. jumps between moves become soft, 3. own way of walking,
// 4. head: glances, looking at a point, 5. feet keep the place they touch.
namespace people_walk {

using namespace city_pose;

constexpr int BONES = 21;
constexpr int8_t PARENT[BONES]{-1, 0, 1, 2, 3, 2, 5, 6, 7, 2, 9, 10, 11, 0, 13, 14, 15, 0, 17, 18, 19};

struct quat {
    float x = 0, y = 0, z = 0, w = 1;
};
inline float dot(const quat &a, const quat &b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline quat normal(quat q)
{
    const float l = 1 / std::sqrt(std::max(dot(q, q), 1e-12f));
    return {q.x * l, q.y * l, q.z * l, q.w * l};
}
inline quat conj(const quat &q) { return {-q.x, -q.y, -q.z, q.w}; }
// first a, then b (row vectors)
inline quat operator*(const quat &a, const quat &b)
{
    return {b.w * a.x + b.x * a.w + b.y * a.z - b.z * a.y, b.w * a.y - b.x * a.z + b.y * a.w + b.z * a.x,
            b.w * a.z + b.x * a.y - b.y * a.x + b.z * a.w, b.w * a.w - b.x * a.x - b.y * a.y - b.z * a.z};
}
inline quat between(const quat &a, quat b, float t)
{
    if (dot(a, b) < 0) {
        b = {-b.x, -b.y, -b.z, -b.w};
    }
    return normal({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t});
}
inline quat to_quat(const rotation &m)
{
    const float a = m.r[0].x, b = m.r[1].y, c = m.r[2].z, t = a + b + c;
    quat q;
    if (t > 0) {
        const float s = std::sqrt(t + 1) * 2;
        q = {(m.r[1].z - m.r[2].y) / s, (m.r[2].x - m.r[0].z) / s, (m.r[0].y - m.r[1].x) / s, s / 4};
    } else if (a > b && a > c) {
        const float s = std::sqrt(1 + a - b - c) * 2;
        q = {s / 4, (m.r[0].y + m.r[1].x) / s, (m.r[2].x + m.r[0].z) / s, (m.r[1].z - m.r[2].y) / s};
    } else if (b > c) {
        const float s = std::sqrt(1 + b - a - c) * 2;
        q = {(m.r[0].y + m.r[1].x) / s, s / 4, (m.r[1].z + m.r[2].y) / s, (m.r[2].x - m.r[0].z) / s};
    } else {
        const float s = std::sqrt(1 + c - a - b) * 2;
        q = {(m.r[2].x + m.r[0].z) / s, (m.r[1].z + m.r[2].y) / s, s / 4, (m.r[0].y - m.r[1].x) / s};
    }
    return normal(q);
}
inline rotation to_rotation(const quat &q)
{
    const float f[4]{q.x, q.y, q.z, q.w};
    return from_quaternion(f);
}

struct pose {
    vec root;
    quat bone[BONES];
};

// What makes one person different, all from one number, so that it needs no memory and stays the same
struct person {
    float swing = 1;   // arms
    float bow = 0;     // stands bent forwards / upright
    float sway = 0;    // upper body from side to side with the steps
    float nosy = 1;    // how often he looks around
    uint32_t seed = 1;
};
inline float dice(uint32_t &s)
{
    s ^= s << 13, s ^= s >> 17, s ^= s << 5;
    return static_cast<float>(s & 0xFFFFFF) / 16777216.0f;
}
inline person make_person(uint32_t seed)
{
    person p;
    uint32_t s = seed * 2654435761u | 1;
    dice(s), dice(s);
    p.swing = 0.65f + 0.7f * dice(s);
    p.bow = -0.03f + 0.10f * dice(s);
    p.sway = 0.01f + 0.03f * dice(s);
    p.nosy = 0.6f + 0.9f * dice(s);
    p.seed = s;
    return p;
}

struct wish {
    float look = 0;  // 1 = look at the point
    vec look_at;     // in the space of the figure, seen from the head
};

struct foot_state {
    vec lock;            // place in the world
    float dx = 0, dz = 0;    // shift of the foot in the world, now
    float vx = 0, vz = 0;    // its speed
    float lead_x = 0, lead_z = 0;  // half of the way it slid in the last step, forwards / aside in the space of the figure
    float slid_x = 0, slid_z = 0;
    vec before;
    float lowest = 1e9f;
    float go_x = 0, go_z = 0;  // speed of the foot in the animation, in the world
    bool down = false, known = false;
};

struct walker {
    pose from, to;       // the last two poses of the game
    pose shown;          // after step 2
    vec off[BONES], off_speed[BONES], root_off, root_off_speed;
    foot_state foot[2];
    float since = 0, every = 0, usual = 0.02f;
    float drop = 0, drop_speed = 0;
    float look = 0, look_speed = 0, look_yaw = 0, look_yaw_speed = 0, look_pitch = 0, look_pitch_speed = 0;
    float glance_in = 2, glance_for = 0, glance_yaw = 0, glance_pitch = 0;
    float yaw = 0, turning = 0;
    vec at;
    uint32_t seed = 1;
    bool known = false;
};

// critically damped, exact for every length of a picture
inline void spring(float &x, float &v, float goal, float half, float dt)
{
    const float y = 2 * 0.6931472f / std::max(half, 1e-3f), e = std::exp(-y * dt), a = x - goal, b = v + a * y;
    x = goal + (a + b * dt) * e;
    v = (v - b * y * dt) * e;
}
inline void calm(vec &x, vec &v, float half, float dt)
{
    const float y = 2 * 0.6931472f / half, e = std::exp(-y * dt);
    const vec b = v + x * y;
    x = (x + b * dt) * e;
    v = (v - b * (y * dt)) * e;
}
inline vec turn_vector(const quat &q0)
{
    const quat q = q0.w < 0 ? quat{-q0.x, -q0.y, -q0.z, -q0.w} : q0;
    const float s = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
    const float k = s < 1e-5f ? 2.0f : 2 * std::atan2(s, q.w) / s;
    return {q.x * k, q.y * k, q.z * k};
}
inline quat from_vector(vec v)
{
    const float a = length(v);
    if (a < 1e-5f) {
        return {v.x / 2, v.y / 2, v.z / 2, 1};
    }
    const float s = std::sin(a / 2) / a;
    return {v.x * s, v.y * s, v.z * s, std::cos(a / 2)};
}
inline float apart(const quat &a, const quat &b)
{
    return 2 * std::sqrt(std::max(0.0f, 2 * (1 - std::min(1.0f, std::abs(dot(a, b))))));
}

inline rotation swing_to(vec from, vec to)
{
    const vec n = cross(from, to);
    return about(unit(n, {1, 0, 0}), std::atan2(length(n), city_pose::dot(from, to)));
}

// Ankle to a new place, foot keeps its direction
inline void place_foot(matrix *m, const leg_bones &leg, vec target)
{
    const vec hip = position(m[leg.thigh]), old_knee = position(m[leg.calf]), old_foot = position(m[leg.foot]);
    const float a = length(old_knee - hip), b = length(old_foot - old_knee);
    const rotation kept = axes(m[leg.foot]);
    const vec line = unit(old_foot - hip);
    vec pole = (old_knee - hip) - line * city_pose::dot(old_knee - hip, line);
    // a nearly straight leg says little about the direction of its knee: forwards then
    const float bent = length(pole);
    pole = pole * (std::min(bent / 0.05f, 1.0f) / std::max(bent, 1e-4f)) + vec{0, 0, 0.45f};
    const vec knee = bend(hip, target, a, b, pole);
    const rotation first = swing_to(old_knee - hip, knee - hip);
    for (const auto i : {leg.thigh, leg.calf, leg.foot, leg.toe}) {
        turn(m[i], first, hip);
    }
    const vec joint = position(m[leg.calf]);
    const rotation second = swing_to(position(m[leg.foot]) - joint, target - joint);
    for (const auto i : {leg.calf, leg.foot, leg.toe}) {
        turn(m[i], second, joint);
    }
    const rotation back = inverse(axes(m[leg.foot])) * kept;
    const vec ankle = position(m[leg.foot]);
    turn(m[leg.foot], back, ankle);
    turn(m[leg.toe], back, ankle);
}

// m: bones in the space of the figure. at, yaw: its place in the world (forwards = sin yaw, cos yaw). close_by: false = dist
// away, only the cheap first half
inline void step(walker &w, const person &p, const skeleton &s, matrix *m, vec at, float yaw, float dt, const wish &want, bool close_by = true)
{
    dt = std::clamp(dt, 0.0005f, 0.1f);
    pose in;
    vec arm[BONES];  // place of each bone, seen from the one before
    rotation given[BONES];
    in.root = position(m[0]);
    for (int i = 0; i < BONES; ++i) {
        given[i] = axes(m[i]);
        in.bone[i] = to_quat(given[i]);
        if (i > 0) {
            arm[i] = (position(m[i]) - position(m[PARENT[i]])) * inverse(given[PARENT[i]]);
        }
    }
    const bool fresh = !w.known || length(at - w.at) > 3;  // new, or put somewhere else by the game
    if (fresh) {
        const uint32_t seed = p.seed;
        w = walker{};
        w.from = w.to = w.shown = in;
        w.seed = seed | 1;
        w.glance_in = 1 + 5 * dice(w.seed);
        w.at = at, w.yaw = yaw, w.known = true;
    }

    // ---- 1. between the poses, 2. soft changes
    float change = 0;
    for (int i = 0; i < BONES; ++i) {
        change += apart(w.to.bone[i], in.bone[i]);
    }
    change /= BONES;
    w.since += dt;
    if (change > 1e-4f || length(in.root - w.to.root) > 1e-4f) {
        if (change > 0.07f + 2.2f * w.usual) {  // another move: keep what was seen and let the difference fade away
            for (int i = 0; i < BONES; ++i) {
                w.off[i] = turn_vector(conj(in.bone[i]) * w.shown.bone[i]);
                w.off_speed[i] = {};
            }
            w.root_off = w.shown.root - in.root;
            w.root_off_speed = {};
            w.from = w.to = in;
        } else {
            w.usual += (change - w.usual) * 0.2f;
            w.from = w.to;
            w.to = in;
        }
        w.every = std::min(w.since, 0.05f);
        w.since = 0;
    }
    const float t = w.every > dt * 1.4f ? std::min((w.since + dt) / w.every, 1.0f) : 1.0f;
    pose now;
    now.root = mix(w.from.root, w.to.root, t);
    calm(w.root_off, w.root_off_speed, 0.07f, dt);
    now.root = now.root + w.root_off;
    for (int i = 0; i < BONES; ++i) {
        now.bone[i] = between(w.from.bone[i], w.to.bone[i], t);
        if (city_pose::dot(w.off[i], w.off[i]) > 1e-8f) {
            calm(w.off[i], w.off_speed[i], 0.07f, dt);
            now.bone[i] = now.bone[i] * from_vector(w.off[i]);
        }
    }
    w.shown = now;
    for (int i = 0; i < BONES; ++i) {
        const rotation r = to_rotation(now.bone[i]);
        const vec o = i == 0 ? now.root : position(m[PARENT[i]]) + arm[i] * axes(m[PARENT[i]]);
        for (int k = 0; k < 3; ++k) {
            m[i][k * 4] = r.r[k].x, m[i][k * 4 + 1] = r.r[k].y, m[i][k * 4 + 2] = r.r[k].z;
        }
        m[i][12] = o.x, m[i][13] = o.y, m[i][14] = o.z;
    }

    const float cy = std::cos(yaw), sy = std::sin(yaw);
    const vec moved = at - w.at;
    const float speed = std::sqrt(moved.x * moved.x + moved.z * moved.z) / dt;
    float turned = yaw - w.yaw;
    turned -= 6.2831853f * std::round(turned / 6.2831853f);
    w.turning += (std::clamp(turned / dt, -4.0f, 4.0f) - w.turning) * (1 - std::exp(-dt * 8));
    w.at = at, w.yaw = yaw;
    if (!close_by) {
        return;
    }
    const float walking = smooth((speed - 0.3f) / 0.7f) * (1 - smooth((speed - 2.4f) / 1.2f));  // running stays as it is

    // ---- 3. own way of walking
    for (int i = 0; i < 2 && walking > 0; ++i) {
        const auto &a = s.arm[i];
        const vec shoulder = position(m[a.upper]), d = position(m[a.fore]) - shoulder;
        const float now_at = std::atan2(d.z, -d.y);
        if (std::abs(now_at) < 1.0f) {
            const rotation r = about({1, 0, 0}, -(now_at - 0.03f) * (p.swing - 1) * walking);
            turn(m[a.upper], r, shoulder), turn(m[a.fore], r, shoulder), turn(m[a.hand], r, shoulder);
        }
    }

    // ---- 4. head
    w.glance_in -= dt, w.glance_for -= dt;
    if (w.glance_in < 0) {
        w.glance_for = 0.7f + 1.4f * dice(w.seed);
        w.glance_in = w.glance_for + (3 + 7 * dice(w.seed)) / p.nosy;
        w.glance_yaw = (dice(w.seed) < 0.5f ? -1.0f : 1.0f) * (0.35f + 0.55f * dice(w.seed));
        w.glance_pitch = -0.15f + 0.35f * dice(w.seed);
    }
    float to_yaw = std::clamp(w.turning * 0.35f, -0.6f, 0.6f), to_pitch = -0.04f, weight = 0.35f;
    if (want.look > 0) {
        const vec l = unit(want.look_at, {0, 0, 1});
        to_yaw = std::clamp(std::atan2(l.x, l.z), -1.1f, 1.1f), to_pitch = std::asin(std::clamp(l.y, -1.0f, 1.0f)), weight = want.look;
    } else if (w.glance_for > 0) {
        to_yaw += w.glance_yaw, to_pitch = w.glance_pitch, weight = 0.9f;
    }
    spring(w.look_yaw, w.look_yaw_speed, to_yaw, 0.13f, dt);
    spring(w.look_pitch, w.look_pitch_speed, to_pitch, 0.13f, dt);
    spring(w.look, w.look_speed, weight, 0.15f, dt);
    pose_goal g;
    g.look = std::clamp(w.look, 0.0f, 1.0f);
    g.look_at = {std::sin(w.look_yaw) * std::cos(w.look_pitch), std::sin(w.look_pitch), std::cos(w.look_yaw) * std::cos(w.look_pitch)};
    const float left = position(m[s.leg[0].foot]).z - position(m[s.leg[1].foot]).z;
    g.bow = p.bow * walking;
    g.lean = (p.sway * std::clamp(left * 1.6f, -1.0f, 1.0f) + std::clamp(w.turning * speed * 0.02f, -0.08f, 0.08f)) * walking;
    g.twist = -0.18f * std::clamp(w.look_yaw, -1.0f, 1.0f) * g.look;
    apply(s, m, g);

    // ---- 5. feet
    const auto to_world = [&](vec v) { return vec{v.x * cy + v.z * sy + at.x, v.y + at.y, -v.x * sy + v.z * cy + at.z}; };
    const auto turn_back = [&](float x, float z) { return vec{x * cy - z * sy, 0, x * sy + z * cy}; };
    vec aim[2];
    float need = 0;
    for (int i = 0; i < 2; ++i) {
        auto &f = w.foot[i];
        const auto &leg = s.leg[i];
        const vec ball = position(m[leg.toe]), ankle = position(m[leg.foot]);
        const vec place = to_world(ball);
        f.lowest = std::min(f.lowest + dt * 0.04f, ball.y);  // somebody who stood has lower toes than while walking
        // in the air the foot passes low as well, but fast
        const float share = 1 - std::exp(-dt * 24);  // the keys are uneven, one alone says little
        if (f.known) {
            f.go_x += (std::clamp((place.x - f.before.x) / dt, -9.0f, 9.0f) - f.go_x) * share;
            f.go_z += (std::clamp((place.z - f.before.z) / dt, -9.0f, 9.0f) - f.go_z) * share;
        }
        const float fast = std::sqrt(f.go_x * f.go_x + f.go_z * f.go_z);
        const bool down = speed < 2.6f && ball.y < f.lowest + (f.down ? 0.075f : 0.060f) && fast < (f.down ? 1.5f : 1.2f);
        if (down && !f.down) {
            f.lock = place + vec{f.dx, 0, f.dz};
            f.slid_x = f.slid_z = 0;
        } else if (down && f.known) {
            const vec d = turn_back(place.x - f.before.x, place.z - f.before.z);
            f.slid_x += d.x, f.slid_z += d.z;
        } else if (!down && f.down) {  // where it slides, the next step starts half of the way earlier
            f.lead_x += (std::clamp(-0.5f * f.slid_x, -0.06f, 0.06f) - f.lead_x) * 0.7f * walking;
            f.lead_z += (std::clamp(-0.5f * f.slid_z, -0.16f, 0.16f) - f.lead_z) * 0.7f * walking;
        }
        if (down) {
            float x = f.lock.x - place.x, z = f.lock.z - place.z;
            const float dist = std::sqrt(x * x + z * z), most = 0.24f;
            if (dist > most) {  // gives way slowly instead of being torn off
                x *= most / dist, z *= most / dist;
                f.lock.x = place.x + x, f.lock.z = place.z + z;
            }
            f.dx = x, f.dz = z;
            f.vx = -f.go_x, f.vz = -f.go_z;
        } else {
            const float gx = (f.lead_x * cy + f.lead_z * sy) * walking, gz = (-f.lead_x * sy + f.lead_z * cy) * walking;
            spring(f.dx, f.vx, gx, 0.055f, dt), spring(f.dz, f.vz, gz, 0.055f, dt);
        }
        f.before = place, f.down = down, f.known = true;
        aim[i] = ankle + turn_back(f.dx, f.dz);
        // a leg that would have to be longer than it is lowers the hip instead
        const vec hip = position(m[leg.thigh]);
        const float most = 0.990f * (length(position(m[leg.calf]) - hip) + length(ankle - position(m[leg.calf])));
        const float fx = aim[i].x - hip.x, fz = aim[i].z - hip.z, down_now = hip.y - aim[i].y;
        const float can = std::sqrt(std::max(most * most - fx * fx - fz * fz, 0.01f));
        need = std::max(need, down_now - can);
    }
    spring(w.drop, w.drop_speed, std::min(need, 0.07f), need > w.drop ? 0.02f : 0.10f, dt);
    if (w.drop > 1e-4f) {
        for (int i = 0; i < BONES; ++i) {
            m[i][13] -= w.drop;
        }
    }
    for (int i = 0; i < 2; ++i) {
        place_foot(m, s.leg[i], aim[i]);
    }
}

}  // namespace people_walk
