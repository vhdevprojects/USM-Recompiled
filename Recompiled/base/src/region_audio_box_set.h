#pragma once

struct region;

struct region_audio_box_set {
    int field_0[8];

    region_audio_box_set();

    void un_mash(char *a2, int *a3, region *a4);
};
