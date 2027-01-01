#pragma once

#include <cstdint>

#include <windows.h>

#include <d3d9types.h>

struct nglTexture;

extern void nglDxSetTexture(uint32_t a1, nglTexture *Tex, uint8_t a3, int a4);

extern void nglSetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value);

extern void nglSetTextureStageState(DWORD a1, D3DTEXTURESTAGESTATETYPE a2, DWORD a3);

//
extern void nglDxSetTexel8(nglTexture *Tex, int a2, int a3, int a4);

extern bool nglDxLockTexture(nglTexture *a1, int flags);

extern HRESULT nglDxUnlockTexture(nglTexture *Tex);
