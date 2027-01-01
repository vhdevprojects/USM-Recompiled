#pragma once

struct PanelQuad;
struct PanelFile;

struct fe_health_widget {
    PanelFile *panels[5];
    int field_14[7];
    int field_30;
    int number_of_types;
    int field_38;
    bool field_3C;
    PanelQuad *field_40;
    PanelQuad *field_44;
    PanelQuad *field_48;
    float field_4C;
    float field_50;
    bool field_54;
    bool field_55;
    bool field_56;

    fe_health_widget(int a1);

    void SetShown(bool a2);

    void UpdateMasking();

    char clear_bars();

    void Init(int a2, const char *a3, bool a4);

    void DeInit(int a2);
};

extern void fe_health_widget_patch();
