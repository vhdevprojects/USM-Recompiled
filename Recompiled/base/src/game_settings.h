#pragma once

#include "memoryunitmanager.h"

#include "float.hpp"
#include "game_data_essentials.h"
#include "game_data_meat.h"
#include "variable.h"

struct mString;
struct resource_key;

struct game_settings {
    static inline constexpr auto NUM_SOFT_SAVE_BUFFERS = 2;

    std::intptr_t m_vtbl;
    MemoryUnitManager::Container field_4;
    game_data_essentials field_28C[3]{};
    game_data_meat field_340;
    char *field_494[NUM_SOFT_SAVE_BUFFERS]{};
    char *field_49C[3]{};
    char field_4A8[12];
    int field_4B4;
    int field_4B8;
    bool m_game_data_valid[3]{};
    bool field_4BF;
    bool field_4C0;
    bool field_4C1;
    bool field_4C2;
    int m_slot_num;
    int field_4C8;

    game_settings();

    ~game_settings();

    /* virtual */ void Callback(MemoryUnitManager::eOperation a2);

    void init_script_buffer();

    int get_game_size();

    int soft_save(uint32_t soft_save_type);

    void update_miles_crawled_venom(Float a2);

    void update_miles_crawled_spidey(Float a2);

    void start_new_game();

    void frame_advance(Float a2);

    void export_game_options();

    void export_game_settings();

    void soft_load(uint32_t soft_save_type);

    void save(int slot_num);

    void collect_game_settings();

    void sub_579990();

    void collect_game_options();

    char *get_buffer(int a2);

    void reset_container(bool a2);

    int load();

    void load_game(int slot_num);

    void load_most_recent_game();

    void set_script_buffer_size();

    void update_miles_web_zipping(Float a2);

    void update_miles_run_venom(Float a2);

    void update_miles_run_spidey(Float a2);

    void update_web_fluid_used(Float a2);

    bool set_str(const resource_key &a2, const mString &a3);

    bool get_str(const resource_key &a2, mString &a3) const;

    bool set_num(const resource_key &att, Float a3);

    bool get_num(const resource_key &att, float &a3, bool a4) const;
};

extern void game_settings_patch();
