#pragma once

#include <cstdint>

struct IDirect3DTexture9;
struct IDirect3DVertexBuffer9;

// Peter's face without the mask: calm in the city, strained in a fight, blinking, exhausted at low health, and with grime,
// scratches and bruises when he has been hit. The shapes are those of the original game for its scenes, mixed anew.
// suits.cpp owns the meshes and textures and tells what is drawn. Settings: usm_modern.ini, section [Face].
// Files: mods\suits\_base\face.shapes and face.marks, made by work\gesicht\tools\make.js.
namespace face_expression {

// A head was loaded or is thrown away. Only a piece face.shapes knows can move, any other stays as it is.
// vertices: 64 bytes each, the start of the file or a copy of the buffer
void add_piece(IDirect3DVertexBuffer9 *buffer, const uint8_t *vertices, uint32_t count);
void remove_piece(const IDirect3DVertexBuffer9 *buffer);
bool knows(const uint8_t *vertices, uint32_t count);
void new_texture(const IDirect3DTexture9 *texture);  // was just created, so it is clean

// Once for every picture that shows the player, before the two below
void follow(uint32_t hero, bool in_cutscene);
// The piece is drawn now: brings its buffer up to date
void shape(IDirect3DVertexBuffer9 *buffer);
// For a renderer that draws the face itself: the shares of the shapes, S_CALM .. S_DOWN
void copy_moods(float *to, int count);
int marks_step();  // and the step of the marks, 0 = clean
// The same for the marks on a face.dds with the layout of _base\face.dds
void mark(IDirect3DTexture9 *texture);

// Photo mode: AUTO = the one of the frozen moment
enum expression_t { AUTO = -1, CALM, FOCUSED, FIGHTING, STRIKING, HURT, SMILING, LAUGHING, EXHAUSTED, EYES_CLOSED, EXPRESSION_COUNT };
// Colour of the hem at the neck, 0xRRGGBB as it looks with HEM_TINT in its material. false = not possible with this face.dds
constexpr float HEM_TINT = 0.706f;
bool paint_hem(IDirect3DTexture9 *texture, uint32_t color);

bool can_change();  // a face that can move is seen
int photo_expression();
void set_photo_expression(int expression);

}  // namespace face_expression
