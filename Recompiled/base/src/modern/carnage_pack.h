#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Turns the raw data of VENOM.PCPACK (as read from disk, before the game unpacks it) into a Carnage pack.
// Everything keeps Venom's names, so AI, animations, script, sounds and savegame stay valid.
// No Windows or game dependencies: can be tested outside of the game.
namespace carnage_pack {

struct options {
    bool own_animations;  // put attack animations of Carnage in the place of Venom's (carnage_anim.h plays them)
    bool drain_look;      // mark the feeding animations, carnage_anim.h changes them to the energy drain
    float drain_heal;     // health per drained victim, 1 = like Venom
    bool own_sounds;      // his attacks keep the names of his sounds, carnage_sounds.h knows them. Otherwise those of Venom
};

// folder: directory of the pack files with a trailing separator, read only.
// Returns nullptr on success, otherwise the reason; the pack is unchanged in that case.
const char *convert(uint8_t *pack, size_t size, const std::string &folder, const options &opt);

// Venom's script heals in the last pack as options::drain_heal says.
bool has_drain_heal();

// The last pack contains the attack animations of Carnage.
bool has_own_animations();

// Carnage's skeleton as it is in the file, empty until own animations were used. Never changes afterwards.
const std::vector<uint8_t> &skeleton();

// His animations for moving, see carnage_travel.h. Read together with the skeleton, empty when one is missing.
const std::vector<uint8_t> &clip(int index);

// Own animations carry this mark in an unused field of their header.
constexpr size_t ANIMATION_MARK_OFFSET = 0x58;
constexpr uint32_t ANIMATION_MARK = 0x31474E43;  // "CNG1"
// The three animations of the energy drain: this value + CD_START, CD_LOOP or CD_RELEASE of carnage_drain.h
constexpr uint32_t DRAIN_MARK = 0x30524443;  // "CDR0"

// Turns the picture of a DXT1/3/5 texture (complete DDS file) red.
void make_red(uint8_t *dds, size_t size);

// For replacement textures: how the texture whose original data starts at `data` was changed.
struct texture_change {
    bool red;             // recoloured by make_red
    uint32_t other_hash;  // replaced by the texture of this name, 0 = no
};
texture_change find_change(const void *data);

// To be called when the pack is loaded; its memory is used for other packs later.
void forget_changes();

}  // namespace carnage_pack
