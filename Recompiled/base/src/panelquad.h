#pragma once

#include "panelanimobject.h"

#include "float.hpp"
#include "mstring.h"
#include "mvector.h"
#include "panel_layer.h"
#include "vector2d.h"
#include "color32.h"

#include <cstdint>

struct from_mash_in_place_constructor;
struct nglTexture;
struct PanelQuadSection;
struct PanelMeshSection;

struct PanelQuad : PanelAnimObject {
    vector2d field_14;
    mVector<PanelQuadSection> pqs;
    PanelMeshSection *pmesh;
    float field_34;
    float field_38;
    mString field_3C;

    PanelQuad();

    PanelQuad(from_mash_in_place_constructor *a2);

    PanelQuad(const char *a2);

    ~PanelQuad();

    void *operator new(size_t size);

    void operator delete(void *, size_t size);

    vector2d GetMax();

    vector2d GetMin();

    void sub_616710(Float a2, Float a3);

    void sub_616690(float *a2, float *a3);

    void SetTexture(nglTexture *a2);

    //virtual
    void _destruct_mashed_class();

    /* virtual */ void _unmash(mash_info_struct *a1, void *a3);

    /* virtual */ int _get_mash_sizeof();

    void _SetZvalueAbs(Float a2);

    //virtual
    void SetZvalueAbs(Float a2);

    /* virtual */ void Draw();

    /* virtual */ void TurnOn(bool a2);

    //virtual
    void Scale(Float a1, bool a2);

    //virtual
    void Rotate(Float a2, Float a3, Float a4, bool a5);

    /* virtual */ void SetColor(color32 a2);

    //virtual
    void SetAlpha(Float a2);

    //virtual
    void SetPos(float *a2, float *a3);

    /* virtual */ void SetPos(Float a2, Float a3, Float a4, Float a5);

    void Init(vector2d *a2, color32 *a3, panel_layer a4, Float a5, const char *a6);

    //virtual
    float GetCenterX();

    /* virtual */
    float GetCenterY();

    //virtual
    void GetPos(float *a2, float *a3);

    //virtual
    void CopyFrom(const PanelQuad *a2);

    void _GetCenterPos(float &a2, float &a3) const;

    //virtual
    void GetCenterPos(float &a2, float &a3) const;

    color32 _GetColor() const;

    //virtual
    color32 GetColor() const;
};

extern void PanelQuad_patch();
