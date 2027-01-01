#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct IDirect3DTexture9;
struct IDirect3DVertexBuffer9;

// Battle damage: the costume of the player tears as his health goes down and is whole again when he is healed.
// This module knows how torn the costume is at the moment, moves the openings and owns their pictures. suits.cpp prepares
// the meshes (second texture coordinates, Peter's head below the mask), look_scene.cpp draws them with ps_figure_torn in
// look_shader.h. Settings: usm_modern.ini, section [BattleDamage].
namespace battle_damage {

// How a costume breaks. Each kind has a folder of pictures, mods\suits\_base\damage_<name>, and a branch in ps_figure_torn.
// NONE = stays whole. Only CLOTH is there yet.
enum kind_t { NONE, CLOTH, MIXED, ARMOR, SYMBIOTE, KIND_COUNT };
kind_t kind_of(const char *name);  // "cloth" ... as in Damage= of suit.ini

// Openings of the levels 1 to 3: 0 = closed, 1 = open as drawn
struct openings_t {
    float body[3]{};
    float head[3]{};
    float closing = 0;  // 0..1, they are getting smaller

    bool any() const;
};

struct place_t {
    float level;  // 1..3 cloth, 11..13 metal, 21..23 sparks. + 100 = only for the clothes over the body
    float position[3];  // in the bind pose
    float normal[3];
};

// In the order of the samplers, from s3 on. Those from ARMOR_A on only for mixed and armor
enum picture_t { HOLE_1, HOLE_2, HOLE_3, BELOW, GROW, TOP_2, TOP_3, ARMOR_A, ARMOR_B, ARMOR_WHEN, AREA, PICTURE_COUNT };
constexpr int CLOTH_PICTURES = ARMOR_A;

// What the player wears. A file is looked for in folder\damage, then in _base\damage_<set>, for mixed and armor also in
// _base\damage_cloth
struct wearer_t {
    uint32_t hero = 0;
    kind_t kind = NONE;
    std::string set;     // DamageSet=, otherwise default_set()
    std::string folder;  // of the suit, "" = none
    uint32_t key = 0;    // another one = no movement
    bool scene = false;
    bool face = true;    // false = the head stops before the face would show
    uint32_t color = 0;  // first colour of Tentacles=, 0 = none
    uint32_t line = 0;   // DamageLine=, 0 = none
};

// damage.ini, section [Damage]. The one of the suit goes over that of the set
struct rules_t {
    float open = 0.5f;  // seconds for one level
    float open_head = 0.6f;
    float close = 1.3f;
    int face_from = 3;  // level at which the face below shows
    float head_from = 0.49f;  // head: bind pose, y above it and |x| below head_side
    float head_side = 99;
    float lip = 0.0075f;
    float swing = 0;
    uint32_t mass = 0;  // 0xFF000000 | RRGGBB, 0 = not given
    uint32_t mass_head = 0;
    uint32_t gloss = 0;
    uint32_t splinters = 0;  // colour of the pieces that come off metal
    bool helmet = false;
    bool strands = false;
    bool sparks = false;
    bool flicker = false;
    int scraps = 3;  // 0 = none
};

bool enabled();
std::string find_file(const wearer_t &w, const char *name);  // full path, "" = nowhere
const char *default_set(kind_t kind, bool venom, bool carnage);
// Called for every picture that shows the player. true = something is open and can be drawn
bool follow(const wearer_t &w);
const wearer_t &wearer();
const rules_t &rules();   // of what he wears, usable when ready()
bool ready(kind_t kind);  // its pictures are loaded
bool face_open();         // the head below has to be drawn
float seconds();          // runs on evenly, for everything that is never at rest. Stands still while the game does
float since_hit();        // seconds since the last loss of health, large = long ago
bool is_closing();
bool has_jumped();        // the last picture began anew: another figure or costume, a scene, everything loaded
const openings_t &openings();
// How torn the costume looks now, 0..3 with everything in between while it opens or closes. head: the part of the head,
// which starts later and is closed last. 0 while the feature is off. For the expression of the face
float level(bool head = false);
float limit(int level);  // share of the health below which level 1, 2 or 3 opens
bool has_clothes();                // pictures for the clothes over the body are there
uint32_t version();                // another number = other pictures and places
bool has_armor_parts();            // the armor_ pictures for the clothes
std::string set_folder(const std::string &set);  // with a backslash at the end

// Scraps that come off while an opening tears: 0 = none, otherwise seconds since the start; level = the one that opened
float scraps(int &level);
const place_t *places(int &count);
void log_metal(int level, int sparks);  // for Log=1

// Parts of the player's figure that are drawn torn in this picture, found again by their vertex buffer
struct section_t {
    const IDirect3DVertexBuffer9 *vertices = nullptr;
    IDirect3DVertexBuffer9 *spots = nullptr;   // second texture coordinates, two floats
    uint32_t spot_offset = 0;
    uint32_t spot_stride = 8;
    bool clothes = false;  // worn over the body: pictures of their own, only painted, never cut open
    IDirect3DVertexBuffer9 *scraps = nullptr;  // see suits.cpp, may be null
    uint32_t scrap_count = 0;                  // triangles
    IDirect3DTexture9 *worn = nullptr;         // of the clothes, for the colour of scraps
    // Metal, see battle_armor.h: first the splinters, then two triangles for each of the places for sparks
    IDirect3DVertexBuffer9 *metal = nullptr;
    uint32_t splinter_count = 0;               // triangles
    const std::vector<int> *spark_places = nullptr;
    const float *spark_vertices = nullptr;     // position, normal, uv, bones, weights of each
    uint32_t picture = 0;                      // number of this picture
    float tint = 1;     // of the material
    bool lens = false;
    bool tooth = false;    // teeth, gums and mouth of Venom and Carnage
    bool strands = false;  // strands.mesh: only drawn with a shader of its own, casts no shadow, has no outline
    kind_t kind = CLOTH;
    bool blue = false;  // of the original look
    bool own_cloth = false;  // colour of the cloth from the texture instead of the two of the original look
};
void begin_sections(uint32_t picture);
void add_section(const section_t &section);
const section_t *section_of(const IDirect3DVertexBuffer9 *vertices);
IDirect3DTexture9 *picture(picture_t which, bool clothes = false);

// Photo mode: -1 = as in the game, 0..3 = level for the picture only
int photo_level();
void set_photo_level(int level);
bool can_change();  // the figure of the player has pictures for it

}  // namespace battle_damage
