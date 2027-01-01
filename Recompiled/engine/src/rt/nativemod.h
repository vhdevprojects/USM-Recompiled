// the renderer of a mod that is on; 0 = no mod brings one
#pragma once
typedef struct{char folder[700],dll[700];int dxvk,off;const char*why;/* cannot be started: one line for the player */}nativemod;
const nativemod*native_mod(void);
