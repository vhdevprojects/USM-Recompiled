// HDR with DXVK: the picture goes from DXVK's Vulkan device to Direct3D 11, see hdr_vk.c
#pragma once
#ifdef _WIN32
#include <d3d9.h>
#include <d3d11.h>
// 1: *out is a picture of Direct3D 11 that gets what is in t. 0: t does not come from DXVK, the old way is right. Below 0: DXVK, but not possible (*r says why)
int hdr_vk_open(IDirect3DTexture9*t,ID3D11Device*d,ID3D11Texture2D**out,HRESULT*r);
int hdr_vk_copy(ID3D11DeviceContext*c,ID3D11Resource*to,ID3D11Resource*from);// 1: done here
void hdr_vk_gone(void*texture);// before the last reference of a picture goes
int hdr_vk_failed(void);// 1: the last hand-over failed. Showing the picture then has to fail too: the mod gives up HDR and shows the same picture the ordinary way
extern int hdr_vk_force;// tests: 1 opening fails, 2 the submit fails, 3 Vulkan never hands the mutex on. 0 in the game
#endif
