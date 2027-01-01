#pragma once

#include "us_shaderbase.h"

#include "fixedstring.h"

#include <cstdint>

struct nglTexture;
struct nglMaterialBase;

struct FrontEnd_Shader : USShaderBase {
    FrontEnd_Shader();

    //virtual
    void _Register();

    //virtual
    tlFixedString _GetName() const;

    //virtual
    void _AddNode(nglMeshNode *a1, nglMeshSection *a2, nglMaterialBase *a3);

    //virtual
    void _BindMaterial(nglMaterialBase *a1);

    //virtual
    void _ReleaseMaterial(nglMaterialBase *a1);

    //virtual
    void _RebaseMaterial(nglMaterialBase *, uint32_t);
};

extern FrontEnd_Shader &gFrontEnd_Shader;

struct FrontEnd_ShaderNode : nglShaderNode {
    nglMaterialBase *field_14;

    FrontEnd_ShaderNode(nglMeshNode *a2, nglMeshSection *a3, nglMaterialBase *a4);

    //virtual
    void Render();
};

extern void FrontEnd_Shader_patch();
