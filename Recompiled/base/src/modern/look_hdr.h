#pragma once

#include <d3d9.h>

// Real HDR output ([Hdr] in usm_modern.ini).
//
// Direct3D 9 cannot put out HDR. The device is therefore created as Direct3D 9Ex, the finished picture goes into a
// texture shared with a small Direct3D 11 device of the same process, and that one shows it as scRGB. Everything up to
// paper white stays exactly as it was, HUD and menus included. Only lamps, lit windows, neon signs and the sun get
// brighter than that (light amount from ps_light in look_shader.h).
// Only used while Windows has HDR switched on for the display of the game and the game runs without exclusive
// full screen. In every other case the game keeps its ordinary device.
namespace look_hdr {

// Creates the device if HDR can be used, otherwise nullptr: then the ordinary way
IDirect3DDevice9 *create_device(HWND window, DWORD flags, D3DPRESENT_PARAMETERS &params);

// After the table of the device got its last entry. original: the entries of Direct3D
void attach(IDirect3DDevice9 *dev, const IDirect3DDevice9Vtbl &original);

// For the settings: can HDR be shown at all? Asked anew at most every five seconds
enum class chance { yes, windows_off, not_here };
chance possible();

// Is the output of this device HDR?
bool wide();

// Shall the picture passes leave the light amount behind?
bool active();

// Render target for ps_light (rgb the picture of the world, alpha the light amount), nullptr if not available
IDirect3DSurface9 *light_target(IDirect3DDevice9 *dev, UINT width, UINT height);

// Shows the back buffer. False: not in use, Present of Direct3D 9 has to do it
bool present(IDirect3DDevice9 *dev, HRESULT &result);

void release_targets();

}  // namespace look_hdr

// Pool of loaded resources: D3DPOOL_MANAGED, on a Direct3D 9Ex device 6 (does the same, but is not documented)
inline bool is_managed_pool(D3DPOOL pool) { return pool == D3DPOOL_MANAGED || static_cast<int>(pool) == 6; }
