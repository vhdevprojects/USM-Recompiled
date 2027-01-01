#pragma once

#include <cstdint>
#include <vector>

// Battle damage of metal, for the kinds armor and mixed of battle_damage.h: cracks and broken plates painted over the costume
// (ps_figure_armor), failing lamps, sparks and splinters. battle_damage.cpp tells it how far the damage is, look_scene.cpp draws
// with it. Data: work\bd-armor, see WIRING.md there.
namespace battle_armor {

// Called for every picture that shows the player in armour. still: nothing may move (loading, another costume, cutscene, fixed
// level). passed: seconds since the last picture
void follow(bool still, float passed);
void rest();  // he wears something else
void step();  // in every step of the running game: no sparks in menus and while it is paused

const float *constants();    // c217 to c219
const float *piece_color();  // of the splinters

// A section of the figure offers the places for sparks it has as soon as it is drawn, see battle_damage::section_t
struct spark_t {
    int place = -1;  // number of the place in points.bin
    int phase = 0;   // 0..3
    float seed = 0;
};
constexpr int SPARKS = 2;  // at most at once
const spark_t *sparks();
void offer(uint32_t picture, const std::vector<int> &places);
// Splinters that fly off: 0 = none, otherwise seconds since the start. level: 12 or 13 of points.bin
float splinters(int &level);

}  // namespace battle_armor
