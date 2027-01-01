#pragma once

// Photo mode: stops the world, moves the camera freely and saves pictures, see [Photo] in usm_modern.ini.
extern void photo_patch();

extern bool photo_is_active();

// The player controls the hero: no menu, cutscene, question, loading or photo mode
extern bool photo_in_normal_play();

// The same, but also while the photo mode or the landmark run holds the world. For landmark_shots.cpp.
extern bool photo_world_is_normal();

// Saves the finished picture as photos\<name>.png in the background, an older file of that name is replaced.
// The result is told once, then it is none again. For landmark_shots.cpp.
struct IDirect3DDevice9;
enum class photo_save { none, busy, done, failed };
extern void photo_save_picture(IDirect3DDevice9 *dev, const wchar_t *name);
extern photo_save photo_save_result();

// Number of photos taken since the start, and the view of the last one, for the photo jobs (side_jobs.cpp)
struct photo_shot {
    float position[3];
    float right[3];
    float up[3];
    float forward[3];
    float tan_x;  // half of the picture at a distance of 1
    float tan_y;
};
extern unsigned photo_shots();
extern bool photo_last(photo_shot &out);

// For the picture style (look.cpp): true while the background should be blurred.
// out: distance of the sharp plane in metres, largest radius as part of the picture height, strength, 0
extern bool photo_focus(float (&out)[4]);
