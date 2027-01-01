// Direct3D 9 of the game on real 64 bit objects
#pragma once
#include "rt.h"
typedef struct{u64 copied,copied_in,locks;u32 objects;}D3DSTAT;extern D3DSTAT d3d_stat;
void i_Direct3DCreate9(CPU*);
void*d3d_host(u32 guest);            // guest object -> real COM object (no new reference)
u32 d3d_guest(void*host,int type);   // real COM object -> guest object
extern int d3d_ex;void i_Direct3DCreate9Ex(CPU*);void d3d_frame(void);// HDR: device of Direct3D 9Ex; a picture was shown without Present of Direct3D 9
void*d3d_device(void);               // the real IDirect3DDevice9, 0 before CreateDevice
int d3d_shot(const char*bmpfile);    // picture of the back buffer
extern void(*d3d_on_present)(u32 frame);extern int d3d_window,d3d_vsync;
