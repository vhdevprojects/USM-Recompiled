#pragma once

#include <map>
#include <string>
#include <vector>

// Web shooters on the wrists of Spider-Man, a choice of their own beside the costumes (page COSTUMES). Files:
// mods\webshooters\<model>\shooter.ini, .mesh, .dds, icon.dds. Settings: usm_modern.ini, section [WebShooters]. What is
// owned and worn: usm_webshooters.ini next to USM.exe, one section per savegame slot. The tokens stay in usm_suits.ini.
// suits.cpp draws them and calls everything here from the game's own thread.
namespace suits {
struct suit_t;
}

namespace webshooters {

struct model_t {
    std::string id;      // folder
    std::string folder;  // full path with a backslash at the end
    std::string name;
    std::string origin;
    int price = 0;
    int order = 0;
    std::map<std::string, std::string> left_out;  // costume -> reason, see why_not
};

void load(const std::string &suits_folder);  // finds the models and reads the progress; called once
bool is_on();                                // [WebShooters] Enabled=1 and there are models

const std::vector<model_t> &all();
bool is_unlocked(const model_t &model);
bool unlock(const model_t &model);  // pays; false = too few tokens or owned already
void equip(const model_t *model);   // null = none
const model_t *equipped();

// Short reason why this model is not offered for a costume (null = original look), null = it is
const char *why_not(const model_t &model, const suits::suit_t *suit);
// What is seen with this costume: the equipped model unless it is left out there
const model_t *worn_with(const suits::suit_t *suit);
std::string mesh_of(const model_t &model, const suits::suit_t *suit);  // the version made for its sleeves and gloves
std::string texture_of(const model_t &model, const suits::suit_t *suit);
// Costumes with web shooters of their own: their parts without them, "" = as they are
std::string parts_without_own(const suits::suit_t *suit);

// Pictures for the page: the right forearm of a costume, and the model on it. Both lie on each other
std::string arm_picture(const suits::suit_t *suit);
std::string shooter_picture(const model_t &model, const suits::suit_t *suit);

// The savegame slots, the same moments as in suits.cpp
void slot_loaded(int slot);
void slot_saved(int slot);
void look_at_slot(int slot);  // -1 = no longer
void forget_unsaved();

}  // namespace webshooters
