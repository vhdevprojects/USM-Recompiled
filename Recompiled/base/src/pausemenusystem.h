#pragma once

#include "femenusystem.h"

#include "femanager.h"
#include "variable.h"

struct PanelFile;
struct menu_nav_bar;
struct pause_menu_save_load_display;

struct PauseMenuSystem : FEMenuSystem {
    PanelFile *field_2C;
    menu_nav_bar *field_30;
    pause_menu_save_load_display *field_34;
    int field_38;

    PauseMenuSystem(font_index a2);

    bool IsDialogActivated();

    void LoadAll();

    void Deactivate();

    void SetTransition(int a1);

    //virtual
    void Draw();

    //virtual
    void Update(Float a2);

    //virtual
    void OnButtonPress(int a2, int a3);

    //virtual
    void UpdateButtonPresses();
};

extern void PauseMenuSystem_patch();
