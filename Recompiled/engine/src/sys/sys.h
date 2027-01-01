// System layer: every import of the game as a function on guest memory. Plain C, same source for Win32, Win64 and Linux.
// Guest address = 32 bit number. GP: guest -> host pointer, GA: host -> guest.
#pragma once
void pl_fatal(const char*message);// says it to the player and ends the program

#include "rt.h"
#include <stddef.h>
#ifdef _MSC_VER
#define TLS __declspec(thread)
#else
#define TLS _Thread_local
#endif
#define SYS_CODE0 0xFFE00000u
static __inline void*GP(u32 a){return a?(void*)G(a):0;}
void sys_bad_ga(const void*p);
static __inline u32 GA(const void*p){if(!p)return 0;uintptr_t v=(uintptr_t)p-(uintptr_t)MEM_BASE;if((u64)v>>32)sys_bad_ga(p);return(u32)v;}
typedef struct{const char*dll,*name;FN f;u32 data;}SYSIMP;typedef struct{const char*dll,*img;u32 base;const FENT*e;const u32*count;SYSIMP*imp;const u32*id;}MODT;extern const MODT mods[];// mkmods.js
u32 mod_at(u32 a);u32 mod_named(const char*path);const char*mod_path(u32 base);u32 mod_load(CPU*c,const char*path);u32 mod_export(u32 base,u32 name);
   // f==0: data import, data = guest address after sys_init
extern SYSIMP sys_imports[];extern const u32 sys_nimports;
#ifndef A
#define A(i) LD32(c->r[4]+4+4*(i))
#define RET(v,n) {c->r[0]=(u32)(v);c->r[4]+=4+4*(n);return;}
#define N(x) void i_##x(CPU*c)
#endif
#define S_(a) ((char*)GP(a))
// ---- for hosts and for the Direct3D part
void sys_init(const char*gamedir,const char*writedir);          // before the guest runs; memory at 0x400000 is made by the host
void sys_bind(void);                                            // writes the import table of the mapped exe
u32 sys_code(FN f,const char*name);                             // host function -> guest code address
void sys_icall(CPU*c,u32 a);                                    // call of a code address >= SYS_CODE0
const char*sys_name(u32 code);
u32 sys_heap_used(u32*pk);
u32 sys_malloc(u32 n,u32 align);void sys_free(u32 a);u32 sys_size(u32 a);u32 sys_calloc(u32 n,u32 align);int sys_heap_check(void);
CPU*sys_cpu(void);CPU*sys_cpu_new(u32 stack);                   // CPU of this thread
u32 sys_call(CPU*c,u32 f,int n,const u32*args,u32 ecx,int cdecl_);// host -> guest
u32 sys_com(const char*name,const FN*fn,const char*const*names,int n);// guest method table
void say(const char*f,...);extern volatile int sys_ending;/* the player or the game has asked for the end */void sys_exit(int code);
extern char sys_gdir[600],sys_wdir[600];extern const char*sys_vdir;// real folders; folder the game sees
int sys_find(const char*guest,char*real,int cap,int write);     // guest path -> host path, 1 if it exists
// window and input (user.c)
void*sys_hwnd(u32 h);u32 sys_hwnd_g(void*w);
typedef struct{int on;u16 buttons;u8 lt,rt;i16 lx,ly,rx,ry;}SYSPAD;int sys_pad(int i,SYSPAD*p);// buttons as in XInput
void sys_rumble(int i,u16 lo,u16 hi);
extern void(*sys_keys)(u8 dik[256]);                            // tests: changes the keyboard state before the game sees it
// sound for films: 16 bit PCM
int sys_audio_open(int rate,int ch);void sys_audio_put(int h,const void*s16,int bytes);int sys_audio_queued(int h);void sys_audio_close(int h);
// Direct3D
void i_Direct3DCreate9(CPU*c);
