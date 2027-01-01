#pragma once

#include <cstdint>

namespace suits {
struct suit_t;
}

// Colour and shape of all webs of Spider-Man: line, zip, shots, splats, wrapped enemies. usm_modern.ini, section [Webs].
extern void web_style_patch();

namespace web_style {

bool is_installed();
void step(int by);         // next choice, kept in usm_modern.ini, seen in the next picture
const char *chosen_name();  // of the choice, in the language of the game
bool is_automatic();        // the costume decides

// The shape beside the colour: threads, the living mass of a symbiote, silk, or the pictures of the game
enum class shape_t { original, classic, symbiote, organic };
void step_shape(int by);
const char *chosen_shape_name();
bool is_shape_automatic();

// Webs of Spider-Man with this costume (null = original look) and the present choice, for the page COSTUMES
struct sample_t {
    const char *name;
    uint32_t body;   // 0xAARRGGBB
    uint32_t light;
    uint32_t ink;
    shape_t shape;
    const char *shape_name;
};
sample_t sample(const suits::suit_t *suit);
// Colour the game multiplies a splat with, null = no web of Spider-Man or not his. The game has one for each time of day, violet in the rain and orange in
// the evening, but none for the line: both would look different
const float *tint_of(const void *material);
bool is_enemy_web();  // the picture the game chose last is the web around caught enemies, see draw_figure
sample_t now();  // of the webs in this picture, for webs that are drawn elsewhere (finisher.cpp)

}  // namespace web_style
