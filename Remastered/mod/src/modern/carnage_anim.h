#pragma once

// Plays Carnage's own animations on Venom's skeleton. carnage_pack.h puts them into the pack and marks them; here the
// game decodes a marked animation with Carnage's skeleton and carnage_retarget.h carries the pose over.
extern void carnage_anim_patch();

// Installed, the pack may contain marked animations.
extern bool carnage_anim_available();

// Carnage's own skeleton and a pose of it, nullptr without his animations. For carnage_travel.cpp
extern void *carnage_anim_skeleton();
extern void *carnage_anim_pose();
