#pragma once

struct pause_menu_save_load_hookup {
    int field_0[9];

    bool field_24;

    void SaveFile(int a2);

    void LoadFile(int a2);

    void set_current_state(int a2);
};
