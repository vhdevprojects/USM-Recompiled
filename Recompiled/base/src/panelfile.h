#pragma once

#include "float.hpp"

#include "fetext.h"
#include "mvector.h"
#include "panelanimfile.h"
#include "panelquad.h"

struct nglMeshFile;

struct PanelFile {
    mVector<PanelQuad> pquads;
    mVector<FEText> ptext;
    mVector<PanelAnimFile> field_28;

    void Draw();

    void PostUnmashFixup(panel_layer a3);

    PanelAnimFile *GetAnimationPointer(int a1);

    FEText *GetTextPointer(const char *a2);

    PanelQuad *GetPQ(const char *a2);

    void Update(Float a2);

    void unmash(mash_info_struct *a1, void *);

    static PanelFile *UnmashPanelFile(const char *a1, panel_layer a2);

    static nglMeshFile *&g_curmeshfile;
};

extern void PanelFile_patch();
