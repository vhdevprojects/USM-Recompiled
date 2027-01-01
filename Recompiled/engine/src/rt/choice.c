// choice.c: the two blocks shared with the mod (render_choice_api.h). The mod exports functions of binkw32.dll that return the fixed address of a block:
//   usm_render_choice  what the player chose, written by the mod, read by the native part (counter "changes" is raised last)
//   usm_city_frame     what this picture holds, written by the host before the passes of the mod: version, size, city (0/1), depth (guest IDirect3DTexture9 of our city's depth, 0 = none)
//   usm_look_state     active style 0, 1, 2, "moved", offset x, y of the smoothing, written by the mod after every picture for the next one
// All may be missing (older mod): choice_block() gives 0, city_frame() does nothing.
#define COBJMACROS
#include "rt.h"
#include <windows.h>
#include <d3d9.h>
#include "sys.h"
#include "guest_d3d9.h"
#include <stdio.h>
#include <string.h>
void say(const char*f,...);u32 sys_call(CPU*c,u32 f,int n,const u32*a,u32 ecx,int cd);
static u32 at[3];static int asked[3];
static u32 block(CPU*c,int k){static const char*N[3]={"usm_render_choice","usm_city_frame","usm_look_state"};if(asked[k])return at[k];u32 b=mod_named("binkw32.dll");if(!b)return 0;/* mods not loaded yet: ask again */asked[k]=1;
 u32 s=sys_malloc(32,4);strcpy((char*)GP(s),N[k]);u32 f=mod_export(b,s);at[k]=f?sys_call(c,f,0,0,0,1):0;if(at[k]&&(LD32(at[k])!=1||LD32(at[k]+4)<16)){say("[choice] %s: version %u, size %u, not used",N[k],LD32(at[k]),LD32(at[k]+4));at[k]=0;}
 say("[choice] %s %s",N[k],at[k]?"found":"not there");return at[k];}
const void*choice_block(CPU*c){u32 a=block(c,0);return a&&LD32(a+8)?GP(a):0;}
void city_frame(CPU*c,int city,void*depth){u32 a=block(c,1);if(!a)return;ST32(a+12,city&&depth?d3d_guest(depth,-1):0);ST32(a+8,city!=0);}
const void*look_block(CPU*c){u32 a=block(c,2);return a?GP(a):0;}

// tells the mod that the native renderer drew the player in this picture (field "hero", from build 225 on; older mods have a smaller block)
void city_hero(CPU*c,int drawn){if(!drawn&&!at[1])return;u32 a=block(c,1);if(a&&LD32(a+4)>=20)ST32(a+16,drawn!=0);}
