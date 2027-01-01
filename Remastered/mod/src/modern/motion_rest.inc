// Made by work/ultra/motion/idle/tools/bake_rest.js. Turn of each bone relative to its parent as axis times angle, 1/10000 rad; place of the hip in 1/10000 m.
// The numbers of the arrays without values stand in characters/moves/rest.bin of the mod, in the order of PARTS, and are read at the start.
key_pose KEYS[18];
constexpr uint8_t BODY[33]{0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 27, 28, 29, 30, 31, 32, 33, 34, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65};
constexpr float WALK_SECONDS = 1.0667f;
step_pose WALK[32];
constexpr float RUN_SECONDS = 0.8000f;
step_pose RUN[24];
step_pose SPRINT[24];
constexpr motion_data::part PARTS[]{
    {KEYS, sizeof(KEYS)},
    {WALK, sizeof(WALK)},
    {RUN, sizeof(RUN)},
    {SPRINT, sizeof(SPRINT)},
};
