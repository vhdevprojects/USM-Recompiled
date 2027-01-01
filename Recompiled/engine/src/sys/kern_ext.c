// Functions that our own mod does not need, but the start of a DLL of others built with Visual C++ (static or dynamic runtime)
#include "plat.h"
#include <string.h>
void i_TlsAlloc(CPU*);void i_TlsGetValue(CPU*);void i_TlsSetValue(CPU*);void i_InitializeCriticalSection(CPU*);void i_GetModuleHandleA(CPU*);void i_SetLastError(CPU*);
static void err(CPU*c,u32 e){u32 s=c->r[4];c->r[4]-=8;ST32(c->r[4]+4,e);i_SetLastError(c);c->r[4]=s;}
static void one(CPU*c,int n){u32 r=LD32(c->r[4]),k=c->r[4]+4*(u32)n;ST32(k,r);c->r[4]=k;}// takes the first n arguments off the stack, the return address moves up
N(FlsAlloc){one(c,1);i_TlsAlloc(c);} N(FlsGetValue){i_TlsGetValue(c);} N(FlsSetValue){i_TlsSetValue(c);} N(FlsFree)RET(1,1)
N(InitializeSListHead){u32 a=A(0);ST32(a,0);ST32(a+4,0);RET(0,1)} N(InterlockedFlushSList){u32 a=A(0),v=LD32(a);ST32(a,0);ST32(a+4,0);RET(v,1)}
N(EncodePointer)RET(A(0),1) N(DecodePointer)RET(A(0),1) N(IsDebuggerPresent)RET(0,0) N(UnhandledExceptionFilter)RET(0,1) N(DisableThreadLibraryCalls)RET(1,1)
N(GetStartupInfoW){u32 a=A(0);memset(GP(a),0,68);ST32(a,68);RET(0,1)} N(GetStdHandle)RET(0,1) N(SetStdHandle)RET(1,2) N(GetFileType)RET(0,1) N(GetConsoleMode){err(c,6);RET(0,2)} N(GetConsoleOutputCP)RET(1252,0) N(WriteConsoleW){err(c,6);RET(0,5)}
static void nar(u32 w,char*o,int n){int i=0;for(;w&&i<n-1&&LD16(w+2*i);i++)o[i]=(char)LD16(w+2*i);o[i]=0;}
N(GetModuleHandleW){char q[400];nar(A(0),q,400);u32 a=0,s=c->r[4];if(A(0)){a=sys_malloc(400,16);strcpy(S_(a),q);}c->r[4]-=8;ST32(c->r[4]+4,a);i_GetModuleHandleA(c);u32 r=c->r[0];c->r[4]=s;if(a)sys_free(a);RET(r,1)}
N(GetModuleHandleExW){u32 f=A(0),r=f&4?mod_at(A(1)):0;if(!A(1))r=0x400000;ST32(A(2),r);if(!r)err(c,126);RET(r!=0,3)}
N(LoadLibraryExW){char q[400];nar(A(0),q,400);say("LoadLibraryExW %s: not there",q);err(c,126);RET(0,3)}
N(FindFirstFileExW){err(c,2);RET(0xffffffffu,6)} N(FindNextFileW){err(c,18);RET(0,2)}
N(IsValidCodePage)RET(A(0)==1252||A(0)==65001,1) N(GetACP)RET(1252,0) N(GetOEMCP)RET(1252,0) N(GetCPInfo){u32 o=A(1);if(A(0)>1&&A(0)!=1252&&A(0)!=65001){err(c,87);RET(0,2)}memset(GP(o),0,20);ST32(o,A(0)==65001?4:1);ST8(o+4,'?');RET(1,2)}
N(GetEnvironmentStringsW){u32 a=sys_calloc(16,16);RET(a,0)} N(FreeEnvironmentStringsW){sys_free(A(0));RET(1,1)}
static u32 up(u32 u){return(u>='a'&&u<='z')||(u>=0xE0&&u<=0xFE&&u!=0xF7)?u-32:u;}static u32 lo(u32 u){return(u>='A'&&u<='Z')||(u>=0xC0&&u<=0xDE&&u!=0xD7)?u+32:u;}
N(LCMapStringW){u32 f=A(1),s=A(2),d=A(4),n=A(3),k=A(5);if((i32)n<0){n=0;while(LD16(s+2*n))n++;n++;}if(!k)RET(n,6)if(k<n||f&0x400){err(c,122);RET(0,6)}for(u32 i=0;i<n;i++){u32 u=LD16(s+2*i);ST16(d+2*i,f&0x200?up(u):f&0x100?lo(u):u);}RET(n,6)}
N(GetStringTypeW){u32 s=A(1),n=A(2),o=A(3);if((i32)n<0){n=0;while(LD16(s+2*n))n++;n++;}for(u32 i=0;i<n;i++){u32 u=LD16(s+2*i),t=0;if(A(0)==1){if(lo(u)!=u)t|=0x101;else if(up(u)!=u||u==0xDF||u==0xFF)t|=0x102;if(u>='0'&&u<='9')t|=4;if(u==32||(u>=9&&u<=13)||u==0xA0)t|=8;if(u==32||u==9||u==0xA0)t|=0x40;if(u<32||(u>=127&&u<160))t|=0x20;if((u>32&&u<127||u>160&&u<256)&&!(t&0x107))t|=0x10;if((lo(u)>='a'&&lo(u)<='f')||(u>='0'&&u<='9'))t|=0x80;}ST16(o+2*i,t);}RET(1,4)}
N(HeapSize)RET(sys_size(A(2)),3) N(HeapReAlloc){u32 o=A(2),n=A(3),k=sys_size(o);if(A(1)&16){if(n<=k)RET(o,4)RET(0,4)}u32 a=sys_malloc(n,16);if(!a)RET(0,4)memcpy(GP(a),GP(o),k<n?k:n);if(A(1)&8&&n>k)memset(GP(a+k),0,n-k);sys_free(o);RET(a,4)}
N(InitializeCriticalSectionEx){u32 s=c->r[4],a=A(0);c->r[4]-=8;ST32(c->r[4]+4,a);i_InitializeCriticalSection(c);c->r[4]=s;RET(1,3)}
N(RtlUnwind){say("RtlUnwind: exceptions of a mod are not supported here");sys_exit(81);RET(0,4)}
// dynamic runtime
N(std_type_info_destroy_list)RET(0,0) N(except_handler4_common)RET(1,0) N(seh_filter_dll)RET(0,0) N(configure_narrow_argv)RET(0,0) N(initialize_narrow_environment)RET(0,0)
