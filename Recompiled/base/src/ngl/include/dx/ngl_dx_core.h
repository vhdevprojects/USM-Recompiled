#pragma once

#include "variable.h"

extern void nglVif1RenderScene();

struct nglScene;

extern void nglVif1SetupScene(nglScene *a1);

extern Var<int> nglFrameVBlankCount;
