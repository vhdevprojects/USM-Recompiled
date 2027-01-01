#pragma once

#include <cstdint>

// Cars and pedestrians beyond the circle of the real figures: moved here, drawn with the models of the real ones, and
// exchanged with real figures at the edge of the circle. Part of crowd.cpp, settings in usm_modern.ini, [Crowd].
namespace far_traffic {

struct circle_t {
    int peds;           // real figures wanted
    int cars;
    float ped_radius;   // circle of the real figures
    float car_radius;
    float ped_appear;   // distance at which a drawn figure becomes a real one
    float car_appear;
};

extern void install(bool cars, bool peds);

// Cars keep their distance to every other car (KeepDistance), test help (TestOverlap). crowd: this module is on.
// Result: observe or step has to be called.
extern bool install_space(bool crowd);

// Instead of step while there is no far traffic
extern void observe(float seconds, bool full);

// The free city has more figures than the original and the drawn ones take part in it
extern bool cars_on();
extern bool peds_on();

// After the game moved the real figures. covered: nobody sees the picture, jumped: the camera is somewhere else.
extern void step(float seconds, const circle_t &circle, bool full, bool covered, bool jumped);

// Place for this free car: a drawn one of the same model near the camera. Result: lane entry of the game or null.
extern void *take_car(void *car, float *at, int *segment);

// Turns up to this many drawn pedestrians into real ones
extern int place_peds(int room);

extern void graph_released(void *graph);

extern void write_log();

}  // namespace far_traffic
