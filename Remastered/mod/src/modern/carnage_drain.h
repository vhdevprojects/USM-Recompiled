#pragma once

// The energy drain, made from Venom's feeding: Carnage pulls the victim close with his tentacles as Venom does, but
// stays upright and holds it in front of him instead of bending over it to swallow it. The victim keeps its own
// animations: it hangs curled up in front of the hips and falls to the ground at the end.
// Plain C without dependencies like carnage_retarget.h, work\carnage\emu runs the same code.

#include "carnage_retarget.h"

enum { CD_START = 1, CD_LOOP, CD_RELEASE };

#define CD_HOLD_TIME 0.45f    // of the first animation: upright, all tentacles out, victim has arrived
#define CD_CATCH_TIME 0.34f   // from here on the tentacles close around the victim
#define CD_RELEASE_TIME 0.4f  // share of the last animation until the tentacles are back

typedef struct {
    int valid;
    float torso[27], legs[24], arms[24], fingers[48], tube[15], back[4][3];
} carnage_drain_hold;

// First position of each tentacle, tip first: upper right, upper left, lower left, lower right
static const unsigned char CD_TENTACLES[4] = {3, 9, 21, 27};

CARNAGE_RETARGET_FN float cd_smooth(float t)
{
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

// Sine for a full turn = 1, exact enough for a movement
CARNAGE_RETARGET_FN float cd_wave(float t)
{
    t -= (float)(int)t;
    if (t < 0.0f) {
        t += 1.0f;
    }
    return t < 0.5f ? 16.0f * t * (0.5f - t) : -16.0f * (t - 0.5f) * (1.0f - t);
}

// to = to + (from - to) * weight; the first `quats` groups of four are rotations.
CARNAGE_RETARGET_FN void cd_mix(float *to, const float *from, int count, int quats, float weight)
{
    int i, k;
    for (i = 0; i < quats; ++i) {
        float *a = to + i * 4;
        const float *b = from + i * 4;
        float sign = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0.0f ? -1.0f : 1.0f, length = 0.0f;
        for (k = 0; k < 4; ++k) {
            a[k] += (b[k] * sign - a[k]) * weight;
            length += a[k] * a[k];
        }
        length = CR_SQRT(length);
        for (k = 0; k < 4 && length > 0.001f; ++k) {
            a[k] /= length;
        }
    }
    for (i = quats * 4; i < count; ++i) {
        to[i] += (from[i] - to[i]) * weight;
    }
}

CARNAGE_RETARGET_FN void cd_copy(float *to, const float *from, int count)
{
    while (count-- > 0) {
        to[count] = from[count];
    }
}

// pose: complete pose data on Venom's skeleton, as the animation gives it. time: 0 to 1. clock: seconds.
CARNAGE_RETARGET_FN void carnage_drain(void *pose, int kind, float time, float clock, carnage_drain_hold *hold)
{
    const unsigned *dir = (const unsigned *)pose + 1;
    float *torso = CR_F(pose, dir[CR_POSE_TORSO]), *legs = CR_F(pose, dir[CR_POSE_LEGS]);
    float *arms = CR_F(pose, dir[CR_POSE_ARMS]), *fingers = CR_F(pose, dir[CR_POSE_FINGERS]);
    float *tube = CR_F(pose, dir[CR_POSE_TENTACLES]);
    float *quat = CR_F(pose, dir[CR_POSE_BONES] + 16), *pos = quat + 6 * 4, *root = pos + 2 * 3;
    float body = 1.0f, grip = 1.0f;
    int n, k, i;

    if (kind == CD_START) {
        body = time > CD_HOLD_TIME ? 1.0f : 0.0f;
        grip = cd_smooth((time - CD_CATCH_TIME) / 0.24f);
        if (body < 0.5f) {
            hold->valid = 1;
            cd_copy(hold->torso, torso, 27);
            cd_copy(hold->legs, legs, 24);
            cd_copy(hold->arms, arms, 24);
            cd_copy(hold->fingers, fingers, 48);
            cd_copy(hold->tube, tube, 15);
            for (n = 0; n < 4; ++n) {
                for (i = 0; i < 3; ++i) {
                    hold->back[n][i] = pos[(CD_TENTACLES[n] + 5) * 3 + i] + root[i];
                }
            }
        }
    } else if (kind == CD_RELEASE) {
        body = grip = 1.0f - cd_smooth(time / CD_RELEASE_TIME);
    }
    // The tentacles hang on one bone, never turned in Venom's animations
    if (!hold->valid || quat[15] < 0.99f || grip <= 0.0f) {
        return;
    }

    if (body > 0.0f) {
        // He breathes the energy in: the upper body leans back and forth
        float lean[4] = {0.0f, 0.0f, 0.03f * cd_wave(clock * 0.9f), 1.0f}, bent[27];
        cd_copy(bent, hold->torso, 27);
        for (k = 1; k < 3; ++k) {
            const float *q = hold->torso + k * 4;
            float *b = bent + k * 4;
            b[0] = q[0] + q[1] * lean[2];
            b[1] = q[1] - q[0] * lean[2];
            b[2] = q[2] + q[3] * lean[2];
            b[3] = q[3] - q[2] * lean[2];
        }
        cd_mix(torso, bent, 27, 6, body);
        cd_mix(legs, hold->legs, 24, 4, body);
        cd_mix(arms, hold->arms, 24, 4, body);
        cd_mix(fingers, hold->fingers, 48, 2, body);
        cd_mix(tube, hold->tube, 15, 0, body);
    }

    // Shape around the victim: from the back in an arc to the side, forward and once around it. From root to tip.
    static const float SHAPE[2][5][3] = {
        {{0.50f, 1.45f, -0.15f}, {0.95f, 1.35f, 0.45f}, {0.80f, 0.60f, 1.05f}, {0.38f, 0.02f, 1.42f}, {-0.30f, 0.08f, 1.05f}},
        {{0.55f, 0.35f, -0.25f}, {0.95f, -0.10f, 0.30f}, {0.80f, -0.50f, 0.90f}, {0.32f, -0.40f, 1.40f}, {-0.32f, -0.22f, 1.10f}},
    };
    for (n = 0; n < 4; ++n) {
        float side = n == 0 || n == 3 ? 1.0f : -1.0f;
        for (k = 0; k < 6; ++k) {
            float *p = pos + (CD_TENTACLES[n] + 5 - k) * 3;
            float want[3] = {hold->back[n][0], hold->back[n][1], hold->back[n][2]};
            if (k > 0) {
                const float *s = SHAPE[n >= 2][k - 1];
                // a wave that runs from the victim to the back
                float wave = cd_wave(clock * 1.4f + k * 0.21f + n * 0.25f) * (k < 4 ? 0.09f : 0.03f);
                want[0] = side * (s[0] + wave);
                want[1] = s[1] + wave;
                want[2] = s[2];
            }
            for (i = 0; i < 3; ++i) {
                p[i] += (want[i] - root[i] - p[i]) * grip;
            }
        }
    }
    // and they swell with it
    for (i = 0; i < 10; ++i) {
        if (i != 7 && i != 8) {
            tube[i] *= 1.0f + 0.18f * grip * cd_wave(clock * 1.4f + i * 0.13f);
        }
    }
}
