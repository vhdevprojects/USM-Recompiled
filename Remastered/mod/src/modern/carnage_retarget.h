#pragma once

// Carnage's pose data brought onto Venom's skeleton. Plain C without dependencies, so that the offline check in
// work\carnage\emu runs the very same code.
//
// Both skeletons have the same seven components with the same layout. Rotations are stored relative to the parent bone
// and fit as they are; hands and feet are targets in the space of the pelvis. Only lengths differ: Venom's legs are
// 1.5 times, his arms and torso about twice as long. Component order and offsets were read from both skeletons.

#ifdef __cplusplus
#define CARNAGE_RETARGET_FN inline
#else
#define CARNAGE_RETARGET_FN static
#endif

#define CR_SQRT __builtin_sqrtf
#define CR_F(base, offset) ((float *)((char *)(base) + (offset)))
#define CR_CF(base, offset) ((const float *)((const char *)(base) + (offset)))

// Offsets of the fixed per-skeleton data, equal in both files.
enum { CR_TORSO = 0x110, CR_LEGS = 0x190, CR_ARMS = 0x250 };
// Order of the components in the pose directory.
enum { CR_POSE_TORSO, CR_POSE_LEGS, CR_POSE_ARMS, CR_POSE_FINGERS, CR_POSE_ROOT, CR_POSE_TENTACLES, CR_POSE_BONES };

// v turned by the inverse of q: from the space of a bone into that of its parent.
CARNAGE_RETARGET_FN void cr_turn(const float *q, float *v)
{
    float x = -q[0], y = -q[1], z = -q[2], w = q[3];
    float a = 2.0f * (y * v[2] - z * v[1]), b = 2.0f * (z * v[0] - x * v[2]), c = 2.0f * (x * v[1] - y * v[0]);
    float r0 = v[0] + w * a + y * c - z * b, r1 = v[1] + w * b + z * a - x * c, r2 = v[2] + w * c + x * b - y * a;
    v[0] = r0;
    v[1] = r1;
    v[2] = r2;
}

CARNAGE_RETARGET_FN void cr_add(float *v, const float *o)
{
    v[0] += o[0];
    v[1] += o[1];
    v[2] += o[2];
}

// A point of the upper body, given relative to the third spine bone, relative to the pelvis.
CARNAGE_RETARGET_FN void cr_spine_to_pelvis(const void *skel, const float *torso, float *v)
{
    cr_add(v, CR_CF(skel, CR_TORSO + 0x34));
    cr_turn(torso + 8, v);
    cr_add(v, CR_CF(skel, CR_TORSO + 0x28));
    cr_turn(torso + 4, v);
    cr_add(v, CR_CF(skel, CR_TORSO + 0x1C));
    cr_turn(torso, v);
}

CARNAGE_RETARGET_FN void cr_shoulder(const void *skel, const float *torso, const float *arms, int side, float *v)
{
    const float *o = CR_CF(skel, CR_ARMS + 0x30 + side * 12);
    v[0] = o[0];
    v[1] = o[1];
    v[2] = o[2];
    cr_turn(arms + side * 4, v);
    cr_add(v, CR_CF(skel, CR_ARMS + side * 12));
    cr_spine_to_pelvis(skel, torso, v);
}

// from: pose data in the layout of Carnage's skeleton, to: complete pose data in that of Venom's (keeps what the source
// does not have). ground: height of the origin above the ground in Venom's own animations.
CARNAGE_RETARGET_FN void carnage_retarget(const void *from, const void *from_skel, void *to, const void *to_skel,
                                          float ground)
{
    const unsigned *fd = (const unsigned *)from + 1, *td = (const unsigned *)to + 1;
    const float *torso = CR_CF(from, fd[CR_POSE_TORSO]), *legs = CR_CF(from, fd[CR_POSE_LEGS]);
    const float *arms = CR_CF(from, fd[CR_POSE_ARMS]), *hand = CR_CF(from, fd[CR_POSE_FINGERS]);
    const float *root = CR_CF(from, fd[CR_POSE_ROOT]), *tube = CR_CF(from, fd[CR_POSE_TENTACLES]);
    const float *bones = CR_CF(from, fd[CR_POSE_BONES] + 16);
    float *o;
    int i, k, n;

    // lengths of upper and lower limb
    float leg = (CR_CF(to_skel, CR_LEGS + 0x70)[0] + CR_CF(to_skel, CR_LEGS + 0x74)[0]) /
                (CR_CF(from_skel, CR_LEGS + 0x70)[0] + CR_CF(from_skel, CR_LEGS + 0x74)[0]);
    float arm = (CR_CF(to_skel, CR_ARMS + 0xA0)[0] + CR_CF(to_skel, CR_ARMS + 0xA4)[0]) /
                (CR_CF(from_skel, CR_ARMS + 0xA0)[0] + CR_CF(from_skel, CR_ARMS + 0xA4)[0]);

    o = CR_F(to, td[CR_POSE_TORSO]);
    for (i = 0; i < 24; ++i) {
        o[i] = torso[i];
    }
    const float *torso_new = o;
    o[24] = torso[24] * leg;
    o[25] = (torso[25] + root[7]) * leg - ground;
    o[26] = torso[26] * leg;

    o = CR_F(to, td[CR_POSE_LEGS]);
    for (i = 0; i < 24; ++i) {
        o[i] = i >= 16 && i < 22 ? legs[i] * leg : legs[i];
    }

    o = CR_F(to, td[CR_POSE_ARMS]);
    for (i = 0; i < 24; ++i) {
        o[i] = arms[i];
    }
    for (k = 0; k < 2; ++k) {
        float a[3], b[3];
        cr_shoulder(from_skel, torso, arms, k, a);
        cr_shoulder(to_skel, torso, arms, k, b);
        for (i = 0; i < 3; ++i) {
            o[16 + k * 3 + i] = b[i] + (arms[16 + k * 3 + i] - a[i]) * arm;
        }
    }

    // Carnage has two fingers and a thumb, Venom's third and fourth finger follow the second.
    o = CR_F(to, td[CR_POSE_FINGERS]);
    for (i = 0; i < 48; ++i) {
        o[i] = hand[i];
    }
    static const unsigned char groups[6] = {8, 12, 16, 20, 26, 30};
    for (k = 0; k < 6; ++k) {
        o[groups[k] + 2] = o[groups[k] + 3] = o[groups[k] + 1];
    }

    o = CR_F(to, td[CR_POSE_ROOT]);
    for (i = 0; i < 12; ++i) {
        o[i] = i >= 4 && i < 7 ? root[i] * leg : root[i];
    }
    o[7] = ground;

    o = CR_F(to, td[CR_POSE_TENTACLES]);
    for (i = 0; i < 15; ++i) {
        o[i] = i % 3 == 0 ? tube[i] * leg : tube[i];
    }

    // Free bones: rotations first (Carnage 8, Venom 6), then positions. Venom's tentacles hang on one root bone that is
    // put to the origin here, Carnage's on one root each.
    const float *from_pos = bones + 8 * 4;
    float *quat = CR_F(to, td[CR_POSE_BONES] + 16), *pos = quat + 6 * 4;
    for (i = 0; i < 4; ++i) {
        quat[4 + i] = bones[i];
        quat[8 + i] = bones[4 + i];
        quat[12 + i] = i == 3 ? 1.0f : 0.0f;
    }
    for (i = 0; i < 6; ++i) {
        pos[i] = from_pos[i] * arm;
    }
    pos[6] = pos[7] = pos[8] = 0.0f;

    // The tentacles keep their shape and start at the same place of the back or, for the whips, of the hand.
    float back_from[3] = {0, 0, 0}, back_to[3] = {0, 0, 0};
    cr_spine_to_pelvis(from_skel, torso, back_from);
    cr_spine_to_pelvis(to_skel, torso, back_to);
    cr_turn(torso + 20, back_from);
    cr_turn(torso + 20, back_to);
    cr_add(back_from, torso + 24);
    cr_add(back_to, torso_new + 24);
    float hand_from[2][3], hand_to[2][3];
    for (k = 0; k < 2; ++k) {
        const float *target = CR_CF(to, td[CR_POSE_ARMS]) + 16 + k * 3;
        for (i = 0; i < 3; ++i) {
            hand_from[k][i] = arms[16 + k * 3 + i];
            hand_to[k][i] = target[i];
        }
        cr_turn(torso + 20, hand_from[k]);
        cr_turn(torso + 20, hand_to[k]);
        cr_add(hand_from[k], torso + 24);
        cr_add(hand_to[k], torso_new + 24);
    }
    // root of Carnage's bones: position 3 + n, rotation 4 + n (lower left, lower right, upper left, upper right)
    static const unsigned char first_from[4] = {7, 13, 25, 31}, first_to[4] = {9, 27, 21, 3};
    for (n = 0; n < 4; ++n) {
        float base[3] = {back_from[0], back_from[1], back_from[2]}, start[3] = {back_to[0], back_to[1], back_to[2]};
        for (k = 0; k < 6; ++k) {
            const float *p = from_pos + (first_from[n] + k) * 3;
            float v[3] = {p[0], p[1], p[2]};
            cr_turn(bones + (4 + n) * 4, v);
            cr_add(v, from_pos + (3 + n) * 3);
            if (k == 0) {
                int side;
                for (side = 0; side < 2; ++side) {
                    float dx = v[0] - hand_from[side][0], dy = v[1] - hand_from[side][1], dz = v[2] - hand_from[side][2];
                    // fully with the hand up to 0.2, fully with the back from 0.4 on
                    float near_hand = 2.0f - 5.0f * CR_SQRT(dx * dx + dy * dy + dz * dz);
                    near_hand = near_hand < 0.0f ? 0.0f : near_hand > 1.0f ? 1.0f : near_hand;
                    for (i = 0; i < 3; ++i) {
                        base[i] += (hand_from[side][i] - base[i]) * near_hand;
                        start[i] += (hand_to[side][i] - start[i]) * near_hand;
                    }
                }
            }
            o = pos + (first_to[n] + 5 - k) * 3;
            for (i = 0; i < 3; ++i) {
                o[i] = start[i] + (v[i] - base[i]) * leg;
            }
        }
    }
}
