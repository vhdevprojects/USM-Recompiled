// What the VRR setting of the mod asks for: is a variable refresh rate enabled for the display of the game? Only reads.
// The mod loads NVIDIA's nvapi.dll itself; here it gets three functions of ours that ask the 64 bit library. Without it, and on Linux: no answer.
#include "plat.h"
#include <string.h>
N(RegGetValueA)RET(2,7)
#ifdef _WIN32
#include <windows.h>
void*sys_hwnd(u32);
static int ask(void){typedef void*(*Q)(u32);static int once;static int(*id)(const char*,u32*);static int(*vrr)(u32,u32*);if(!once){once=1;char p[300];u32 n=GetSystemDirectoryA(p,260);if(!n||n>=260)return-1;strcat(p,"\\nvapi64.dll");HMODULE m=LoadLibraryA(p);Q q=m?(Q)(void*)GetProcAddress(m,"nvapi_QueryInterface"):0;int(*init)(void)=q?(int(*)(void))q(0x0150E828):0;if(init&&!init()){id=(int(*)(const char*,u32*))q(0xAE457190);vrr=(int(*)(u32,u32*))q(0xDF8FDA57);}}
 MONITORINFOEXA i;i.cbSize=sizeof i;HWND w=(HWND)sys_hwnd(LD32(0x971F98));u32 d=0,v[6]={24|1u<<16};if(!id||!vrr||!GetMonitorInfoA(MonitorFromWindow(w,w?MONITOR_DEFAULTTONEAREST:MONITOR_DEFAULTTOPRIMARY),(MONITORINFO*)&i)||id(i.szDevice,&d)||vrr(d,v))return-1;return v[1]&1;}
N(nv_init)RET(ask()<0?0xffffffffu:0,0) N(nv_id){ST32(A(1),1);RET(0,0)} N(nv_vrr){int r=ask();if(r<0)RET(0xffffffffu,0)ST32(A(1)+4,r);RET(0,0)}
N(nvapi_QueryInterface){u32 k=A(0);RET(k==0x0150E828?sys_code(i_nv_init,"nv_init"):k==0xAE457190?sys_code(i_nv_id,"nv_id"):k==0xDF8FDA57?sys_code(i_nv_vrr,"nv_vrr"):0,0)}
#else
N(nvapi_QueryInterface)RET(0,0)
#endif
