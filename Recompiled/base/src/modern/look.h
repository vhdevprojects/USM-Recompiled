#pragma once

struct IDirect3DDevice9;
struct IDirect3DTexture9;

// Wraps the device after CreateDevice: frame trace and selectable picture style.
extern void modern_look_attach(IDirect3DDevice9 *dev);

// Distance of every pixel in metres in the last channel (half floats). nullptr = none for the current picture.
extern IDirect3DTexture9 *modern_look_distance();

// The last draw of the world stood for this many parts.
extern void modern_look_more_parts(int parts);

// True while the world is being drawn and the style will still be put on this picture.
extern bool modern_look_follows();
