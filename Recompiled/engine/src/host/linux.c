// Linux only: Direct3D 9 comes from DXVK native, loaded from the folder of the program (lib/) or from the system
#ifndef _WIN32
#define _GNU_SOURCE
#include "plat.h"
#include <windows.h>
#include <d3d9.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
void*lib_near(const char*n){char q[1200];ssize_t k=readlink("/proc/self/exe",q,1000);void*h=0;if(k>0){q[k]=0;char*s=strrchr(q,'/');snprintf(s+1,150,"lib/%s",n);h=pl_lib(q);}return h?h:pl_lib(n);}
IDirect3D9*WINAPI Direct3DCreate9(UINT v){static IDirect3D9*(*f)(UINT);if(!f){void sys_video(void);sys_video();setenv("DXVK_WSI_DRIVER","SDL3",0);setenv("DXVK_LOG_PATH","none",0);void*h=lib_near("libdxvk_d3d9.so.0");if(!h){say("DXVK is not there");return 0;}f=(IDirect3D9*(*)(UINT))pl_sym(h,"Direct3DCreate9");}return f?f(v):0;}
#endif
