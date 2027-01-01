#pragma once

// Pose data of Venom's skeleton as numbers that can be kept, mixed and turned: the way Carnage moves (carnage_travel.cpp)
// puts poses of his own animations over the one of the game. Plain C without dependencies like carnage_retarget.h,
// work\helper\v092\carnage\an\emu runs the same code.

#include "carnage_drain.h"

typedef struct {
    float torso[27], legs[24], arms[24], fingers[48], tube[15], quat[24], pos[99];
} ct_pose;

CARNAGE_RETARGET_FN void ct_copy(ct_pose *p, void *data, int write)
{
    const unsigned *dir = (const unsigned *)data + 1;
    float *part[7] = {CR_F(data, dir[CR_POSE_TORSO]), CR_F(data, dir[CR_POSE_LEGS]), CR_F(data, dir[CR_POSE_ARMS]),
                      CR_F(data, dir[CR_POSE_FINGERS]), CR_F(data, dir[CR_POSE_TENTACLES]), CR_F(data, dir[CR_POSE_BONES] + 16),
                      CR_F(data, dir[CR_POSE_BONES] + 16 + 24 * 4)};
    float *own[7] = {p->torso, p->legs, p->arms, p->fingers, p->tube, p->quat, p->pos};
    static const unsigned char COUNT[7] = {27, 24, 24, 48, 15, 24, 99};
    int i;
    for (i = 0; i < 7; ++i) {
        cd_copy(write ? part[i] : own[i], write ? own[i] : part[i], COUNT[i]);
    }
}

CARNAGE_RETARGET_FN void ct_mix(ct_pose *to, const ct_pose *from, float weight)
{
    cd_mix(to->torso, from->torso, 27, 6, weight);
    cd_mix(to->legs, from->legs, 24, 4, weight);
    cd_mix(to->arms, from->arms, 24, 4, weight);
    cd_mix(to->fingers, from->fingers, 48, 2, weight);
    cd_mix(to->tube, from->tube, 15, 0, weight);
    cd_mix(to->quat, from->quat, 24, 6, weight);
    cd_mix(to->pos, from->pos, 99, 0, weight);
}

// The whole body turned around the hip by the rotation q in the space of the figure. x-axis, positive = head back and up
CARNAGE_RETARGET_FN void ct_turn(ct_pose *p, const float *q)
{
    const float *a = p->torso + 20;
    float r[4], root[3] = {p->pos[6], p->pos[7], p->pos[8]};
    int i, k;
    // cr_turn(result, v) = cr_turn(q, cr_turn(a, v))
    r[0] = q[3] * a[0] + q[0] * a[3] + a[1] * q[2] - a[2] * q[1];
    r[1] = q[3] * a[1] + q[1] * a[3] + a[2] * q[0] - a[0] * q[2];
    r[2] = q[3] * a[2] + q[2] * a[3] + a[0] * q[1] - a[1] * q[0];
    r[3] = q[3] * a[3] - q[0] * a[0] - q[1] * a[1] - q[2] * a[2];
    for (i = 0; i < 4; ++i) {
        p->torso[20 + i] = r[i];
    }
    for (i = 3; i < 33; ++i) {
        float *v = p->pos + i * 3;
        for (k = 0; k < 3; ++k) {
            v[k] += root[k] - p->torso[24 + k];
        }
        cr_turn(q, v);
        for (k = 0; k < 3; ++k) {
            v[k] += p->torso[24 + k] - root[k];
        }
    }
}
