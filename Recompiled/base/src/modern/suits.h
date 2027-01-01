#pragma once

#include "suit_flame.h"

#include <cstdint>
#include <string>
#include <vector>

// Suits for the player's figure (Spider-Man, Venom, Carnage) and the tokens that unlock them. Files: mods\suits, format
// see work\suits\FORMAT.md. Settings: usm_modern.ini, section [Suits]. Progress: usm_suits.ini next to USM.exe, one
// section per savegame slot; the savegame itself stays as it is.
extern void suits_patch();

struct IDirect3DBaseTexture9;
struct IDirect3DTexture9;
struct IDirect3DVertexBuffer9;

namespace suits {

enum figure_t { SPIDER, VENOM, CARNAGE, FIGURE_COUNT };

struct suit_t {
    figure_t figure{};
    std::string id;      // folder
    std::string folder;  // full path with a backslash at the end: icon.dds, preview.dds, hud.dds
    std::string name;
    std::string origin;
    int price = 0;
    int order = 0;
    float tint[3]{-1, -1, -1};  // below 0 = as the original
    char shade = 0;             // 'i' = ink, 's' = soft, 'm' = from the alpha of body.dds, 0 = as the original
    bool outline = true;
    uint32_t tentacles[2] = {};  // taken in turns, 0 = as the original
    bool tongue{true};          // "Tongue=0": a closed mask, the long tongue of the game stays hidden
    std::string webs;            // white, black, violet ..., see web_style.cpp; empty = decided there
    std::string web_shape;       // WebShape=: original, classic, symbiote, organic; empty = decided there
    bool broken = false;     // files unusable, found while loading
    std::string need;        // feats besides the tokens, see rewards.h
    int costume = -1;        // 0..5: costume of the game with a model of its own, there is no body.dds then. 6: see is_spider_symbol
    bool adds = false;       // such a costume with a parts.mesh: the same model with something added to it (backpack)
    bool mask = false;       // can be worn without the mask
    bool arms = false;       // Arms=1: has extra arms on the back that can be taken off
    int damage = 0;          // Damage=cloth: how it breaks, battle_damage::kind_t. 0 = stays whole
    std::string damage_set;   // DamageSet=: folder of the pictures, "" = that of the kind
    uint32_t damage_line = 0;  // DamageLine=RRGGBB: bright line while armour is repaired
    bool damage_face = true;  // DamageFace=0: no head below the mask
    suit_flame::style_t flame;  // Flame=: burning head, what is fixed to the head in parts.mesh is left out then
    uint32_t collar = 0;     // colour of the hem at the neck without the mask, RRGGBB. 0 = dark

    std::string key() const;  // "venom/slagheart"
};

// Sorted by figure and Order. Empty = feature off or no suits installed.
const std::vector<suit_t> &all();
const suit_t *find(figure_t figure, const std::string &id);

// Venom exists twice in the game: without a symbol in the story ("venom"), with the spider on his chest afterwards
// ("venom_spider"), each with a mesh of its own. null is the first one, this entry the second one. It is not in a folder,
// costs nothing, is free after the story and worn from then on, unless the player chooses another one.
bool is_spider_symbol(const suit_t *suit);
const char *title(const suit_t *suit);  // name to show, also for null = original

// Pack of the Venom that belongs to the chosen costume, null = either: our costumes fit on both
const char *venom_model();

int tokens();
bool is_unlocked(const suit_t &suit);
bool pay(int price);  // tokens for something else (webshooters.cpp); false = too few
bool unlock(const suit_t &suit);  // pays; false = too few tokens, feats missing or unlocked already
// null = original look. Only unlocked suits; visible in the next picture.
bool equip(figure_t figure, const suit_t *suit);
const suit_t *equipped(figure_t figure);

// --- Wardrobe, for the page COSTUMES, the arena and the photo mode. In all of these null = original look.

// Figure of the player at the moment. A costume of the game that is a figure of its own counts as Spider-Man.
figure_t playing();
bool is_visible();  // false = the player wears such a costume, suits do not change it

// What each figure wears, for the portrait of the health bar and everything else that follows the suit. Cheap, may be
// asked in every picture. "changes" grows whenever the answer is another one than before.
struct wearing_t {
    std::string id;      // folder name, "" = original look or clothes the story prescribes
    std::string folder;  // full path with a backslash at the end: hud.dds, icon.dds; "" with id ""
    uint32_t changes = 0;
};
const wearing_t &wearing(figure_t figure);

// Costumes of the game are models of their own: they are put on by the script function the game itself uses for them.
// The same goes for the two kinds of Venom.
bool needs_other_model(figure_t figure, const suit_t *suit);  // compared with what the player has now
bool can_change_model();                                      // no mission, no other change under way
bool change_model(const suit_t *suit);                        // only in normal play; null or a suit = plain Spider-Man, or for Venom see venom_model()
bool original_unlocks();                                      // [Suits] OriginalUnlocks=1

std::vector<const suit_t *> unlocked(figure_t figure);                        // starts with the original look, no other models
const suit_t *neighbour(figure_t figure, const suit_t *from, int step);       // of the unlocked ones, in a circle

// For a while, nothing is saved. The higher layer wins; without one the arena's or the equipped suit is worn.
enum layer_t { PHOTO, LAYER_COUNT };
void put_on(layer_t layer, figure_t figure, const suit_t *suit);
void take_off(layer_t layer);
const suit_t *worn(figure_t figure);  // what is seen now

// Without the mask: Peter's head on every costume that has a mask, kept for each costume.
bool has_mask(figure_t figure, const suit_t *suit);
bool is_unmasked(figure_t figure, const suit_t *suit);
void set_unmasked(figure_t figure, const suit_t *suit, bool unmasked);
// For the photo mode. The choice there counts for all costumes until take_off(PHOTO).
bool wears_mask_costume();   // what the player has on now has a mask
const suit_t *seen_suit();   // as worn, but also right for the costumes of the game
void photo_mask(bool on);

// Without the extra arms of the Iron Spider and the like, the same way as the mask
bool has_arms(figure_t figure, const suit_t *suit);
bool is_armless(figure_t figure, const suit_t *suit);
void set_armless(figure_t figure, const suit_t *suit, bool armless);
bool wears_arms_costume();
void photo_arms(bool on);

// Suit for the sessions of the arena, remembered for each figure. Until one is chosen: the equipped one.
const suit_t *arena_suit(figure_t figure);
bool choose_arena_suit(figure_t figure, const suit_t *suit);
// For the page of the arena in the main menu, where no savegame is loaded yet: all of the above belongs to this slot
// until another savegame is loaded. -1 = no longer
void look_at_slot(int slot);

// Tokens earned since the last notice, collected until nothing more was added for a moment. false = nothing to tell
bool take_reward(int &amount, bool &first);

// Pictures are read in the background, null = not there yet or missing. Only while the picture is being drawn.
IDirect3DTexture9 *icon_of(figure_t figure, const suit_t *suit);  // null = original look. With or without mask and arms, as it is worn
IDirect3DTexture9 *shape_of(const suit_t &suit);  // shape.dds, only its alpha counts: small picture of a hidden costume
// Whole figure in a pose of the game (preview.dds), cut out, with or without the arms
// Any picture, kept until release_icons(). area: x, y, width, height of a cut picture in the whole one, 0..1
IDirect3DTexture9 *picture_at(const std::string &path, bool &missing, float (*area)[4] = nullptr);
IDirect3DTexture9 *preview_of(figure_t figure, const suit_t *suit, bool &missing);
// Pieces of web in the hands of this figure, drawn live in the chosen colour and shape. From preview_web.txt beside
// preview.dds, one piece a line: ax ay bx by width front fade. Places and width in sides of the picture, y downwards.
struct web_piece_t {
    float ax, ay, bx, by;
    float width;
    int front;   // 1 = over the figure, 0 = behind it
    float fade;  // share of the length that fades out towards b
};
const std::vector<web_piece_t> &preview_web_of(figure_t figure, const suit_t *suit);  // empty = no web in this picture
// The part of this picture that changes without the mask, also asked while it is on, so that it is there in time. area = x, y, width, height in the preview, 0..1
IDirect3DTexture9 *preview_face_of(figure_t figure, const suit_t *suit, float (&area)[4]);
void release_icons();

// For look_scene.cpp: black sphere map if this is the texture of a suit with Shade=mask, otherwise null
IDirect3DBaseTexture9 *ink_map_for(const IDirect3DBaseTexture9 *body);

// For crimes.cpp and arena.cpp. They may be called while the feature is off.
void crime_won(int bonus_goals, bool villain, bool spree);
int arena_won(int fights);        // bosses beaten in this session; result: tokens
int arena_waves(int waves);       // waves survived
// For stats.cpp and awards.cpp
int looked_at_slot();              // look_at_slot(), -1 = none
bool is_test_balance();            // [Suits] TestTokens: nothing is written
int owned(figure_t figure);        // costumes that were paid for
bool is_bought(const suit_t &suit);
int story_step();                  // chapters of the story that are over, -1 = not known
int award_tokens(int tokens);      // what award_won would pay
bool award_won(int tokens, const char *why);  // without a notice of its own; false = feature off, nothing paid
int job_done(int amount);          // small job in the city (side_jobs.cpp); result: tokens
// For rewards.cpp: numbers of the savegame slot, kept in usm_suits.ini
int feat(const char *key);  // 0 = not there
void set_feat(const char *key, int value);
int cheat_tokens(int amount);  // without the rate; 0 = no savegame is being played
void skip_payment(const char *source, float value);  // this counter was raised by us, no tokens for it
void tell(const std::string &title, const std::string &text);  // notice at the right edge, one after another
bool take_message(std::string &title, std::string &text);      // for wardrobe.cpp
// Peter below the torn mask (face.mesh of the battle damage), for face_expression: vertices of 64 bytes in a managed
// buffer, position and normal come first. Lock and write them at any time while the picture is not being drawn; the order is
// that of the file. version changes when the file was loaded again. Result: number of pieces, 0 = not loaded
struct head_piece_t {
    IDirect3DVertexBuffer9 *vertices;
    uint32_t count;
};
int torn_head(head_piece_t (&pieces)[8], uint32_t &version);
void on_level_unload();            // game.cpp: the world is gone, so is the loaded savegame

}  // namespace suits
