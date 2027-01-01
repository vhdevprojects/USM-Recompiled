#pragma once

#include "ngl_mesh.h"

extern void FastListAddMesh(nglMesh *Mesh, const math::MatClass<4, 3> &LocalToWorld, nglMeshParams *FastListAddMesh,
                            nglParamSet<nglShaderParamSet_Pool> *ShaderParams);
