// d3dload.c: which Direct3D 9 the game gets. New world: DXVK from <folder of the program>\dxvk\d3d9.dll. Original graphics, not wished, or DXVK cannot start: the ordinary way
// (d3d9.dll beside the program if there is one, else the one of Windows), as with -ld3d9 before. Decided once, before the first Direct3DCreate9.
// New world: only when a mod that is on brings a renderer (nativemod.c) and the player has not switched it off. Without such a mod USM_RENDERER is not set. USM_D3D9=path: for tests
// USM_NEW_WORLD=0 and USM_NEW_WORLD_WHY=<line>: set by the launcher when its check of the PC failed -> original graphics, reported as failed
// For the mod: environment USM_RENDERER = ready / original / failed and USM_RENDERER_WHY = one line of text; renderer_failed() for a failure after the start
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nativemod.h"
void say(const char*f,...);extern char g_gamedir[];
#ifdef _WIN32
typedef IDirect3D9*(WINAPI*create_t)(UINT);static HMODULE lib;static int is_dxvk;void renderer_state(const char*s,const char*why){/* _putenv_s and not SetEnvironmentVariableA: the mod is answered with getenv, which does not see the latter */_putenv_s("USM_RENDERER",s);_putenv_s("USM_RENDERER_WHY",why&&*why?why:"");say("[d3d] renderer: %s %s",s,why?why:"");}
void renderer_failed(const char*why){renderer_state("failed",why);}static const char*bad;
static IDirect3D9*from(const char*path,int full){HMODULE l=full?LoadLibraryExA(path,0,LOAD_WITH_ALTERED_SEARCH_PATH):LoadLibraryA(path);create_t f=l?(create_t)(void*)GetProcAddress(l,"Direct3DCreate9"):0;IDirect3D9*d=f?f(D3D_SDK_VERSION):0;
 if(d&&!IDirect3D9_GetAdapterCount(d)){IDirect3D9_Release(d);d=0;}if(!d){bad=!l?"DXVK could not be loaded":!f?"DXVK is damaged":"no picture card with Vulkan 1.3 found";say("[d3d] %s: %s",path,!l?"not loaded":!f?"no Direct3DCreate9":"no picture card");if(l&&full)FreeLibrary(l);return 0;}lib=l;return d;}
static IDirect3D9*first;static void pick(void){static int once;if(once++)return;const char*e=getenv("USM_D3D9");char q[600];const nativemod*m=native_mod();const int w=e&&*e?1:m&&!m->off;const char*no=getenv("USM_NEW_WORLD");/* the launcher found something missing: Vulkan 1.3, features, memory */if(w&&m&&m->why){renderer_failed(m->why);first=from("d3d9.dll",0);return;}if(w&&no&&!strcmp(no,"0")){const char*y=getenv("USM_NEW_WORLD_WHY");renderer_failed(y&&*y?y:"the PC does not meet the requirements");first=from("d3d9.dll",0);return;}
 if(w&&!(e&&*e)&&!m->dxvk){renderer_state("ready",0);first=from("d3d9.dll",0);return;}if(w){if(e&&*e)snprintf(q,sizeof q,"%s",e);else{GetModuleFileNameA(0,q,560);char*b=strrchr(q,'\\');strcpy(b?b+1:q,"dxvk\\d3d9.dll");}first=from(q,1);is_dxvk=first!=0;if(first)renderer_state("ready",0);else renderer_failed(bad);}else if(m)renderer_state("original",0);
 if(!first)first=from("d3d9.dll",0);}
int d3d_dxvk(void){pick();return is_dxvk;}
void*d3d_proc(const char*n){pick();return lib?(void*)GetProcAddress(lib,n):0;}
IDirect3D9*d3d_create(void){pick();if(first){IDirect3D9*d=first;first=0;return d;}create_t f=(create_t)d3d_proc("Direct3DCreate9");return f?f(D3D_SDK_VERSION):0;}
#else
void renderer_state(const char*s,const char*why){setenv("USM_RENDERER",s,1);setenv("USM_RENDERER_WHY",why?why:"",1);say("[d3d] renderer: %s %s",s,why?why:"");}void renderer_failed(const char*why){renderer_state("failed",why);}static int city_wished(void){const nativemod*m=native_mod();const char*no=getenv("USM_NEW_WORLD");if(!m)return 1;if(m->off){renderer_state("original",0);return 1;}if(m->why){renderer_failed(m->why);return 0;}if(no&&!strcmp(no,"0")){const char*y=getenv("USM_NEW_WORLD_WHY");renderer_failed(y&&*y?y:"this PC does not meet the requirements");return 0;}renderer_state("ready",0);return 1;}
int d3d_dxvk(void){static int k=-1;if(k<0)k=city_wished();return k;}/* Direct3D is always DXVK here; 0 = no new renderer */void*d3d_proc(const char*n){(void)n;return 0;}IDirect3D9*d3d_create(void){return Direct3DCreate9(D3D_SDK_VERSION);}
#endif
