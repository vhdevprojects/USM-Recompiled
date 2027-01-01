#pragma once

#include "float.hpp"

#include <cstdint>

struct sound_alias_database;

namespace sound_manager {
extern void set_sound_alias_database(sound_alias_database *a1);

extern sound_alias_database *get_sound_alias_database();

extern void load_common_sound_bank(bool a1);

extern bool is_mission_sound_bank_ready();

extern void create_inst();

extern void delete_inst();

extern void load_hero_sound_bank(const char *a1, bool a2);

extern void unload_hero_sound_bank();

extern void set_source_type_volume(unsigned int source_type, Float a2, Float a3);

extern float get_source_type_volume(unsigned int source_type);

extern int fade_sounds_by_type(uint32_t a1, Float a2, Float a3, bool a4);

extern void unpause_all_sounds();

extern void frame_advance(Float a1);
}  // namespace sound_manager

extern void sub_54DC10(const char *a1, bool a2);

extern char *sub_50F010();

extern int sub_79A160();

extern void sound_manager_patch();
