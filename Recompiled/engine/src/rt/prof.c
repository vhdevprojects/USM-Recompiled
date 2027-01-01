// PROF=FILE : samples the main thread every ms from second PROFAT (30) on for 9 s, with the real call chain (unwind tables), one line a sample:
// MODULE+OFFSET of the place, then the chain. p = this program. x64/prof2.js reads it
#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tlhelp32.h>
// PROF2=1: the busiest thread besides the main one
static HANDLE busiest(DWORD not){HANDLE q=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0),r=0;THREADENTRY32 t={sizeof t};unsigned long long best=0;if(Thread32First(q,&t))do{if(t.th32OwnerProcessID!=GetCurrentProcessId()||t.th32ThreadID==not||t.th32ThreadID==GetCurrentThreadId())continue;HANDLE h=OpenThread(THREAD_ALL_ACCESS,0,t.th32ThreadID);FILETIME a,b,k,u;if(h&&GetThreadTimes(h,&a,&b,&k,&u)){unsigned long long z=((unsigned long long)u.dwHighDateTime<<32)+u.dwLowDateTime+((unsigned long long)k.dwHighDateTime<<32)+k.dwLowDateTime;if(z>best){best=z;r=h;}}}while(Thread32Next(q,&t));return r;}
#define MAXN 9000
#define DEEP 40
static HANDLE th;static unsigned long long (*S)[DEEP];static DWORD WINAPI run(void*u){const char*f=getenv("PROF");int at=getenv("PROFAT")?atoi(getenv("PROFAT")):30;S=calloc(MAXN,sizeof*S);Sleep(at*1000);if(getenv("PROF2")){HANDLE b=busiest(GetThreadId(th));if(b)th=b;}timeBeginPeriod(1);int n=0;DWORD t=GetTickCount();
 while(n<MAXN&&GetTickCount()-t<9000){CONTEXT c;c.ContextFlags=CONTEXT_CONTROL|CONTEXT_INTEGER;if(SuspendThread(th)==(DWORD)-1)break;if(GetThreadContext(th,&c)){for(int k=0;k<DEEP&&c.Rip;k++){S[n][k]=c.Rip;DWORD64 b;PRUNTIME_FUNCTION r=RtlLookupFunctionEntry(c.Rip,&b,0);if(r){void*h=0;DWORD64 e=0;RtlVirtualUnwind(0,b,c.Rip,r,&c,&h,&e,0);}else{MEMORY_BASIC_INFORMATION m;if(!VirtualQuery((void*)c.Rsp,&m,sizeof m)||m.State!=MEM_COMMIT)break;c.Rip=*(DWORD64*)c.Rsp;c.Rsp+=8;}}n++;}ResumeThread(th);Sleep(1);}
 HMODULE me=GetModuleHandleA(0);FILE*o=fopen(f,"w");for(int i=0;i<n;i++){for(int k=0;k<DEEP&&S[i][k];k++){HMODULE h=0;char q[300]="?";if(GetModuleHandleExA(6,(char*)S[i][k],&h)){if(h==me)strcpy(q,"p");else GetModuleFileNameA(h,q,300);}char*e=strrchr(q,92);fprintf(o,"%s+%llx ",e?e+1:q,S[i][k]-(unsigned long long)h);}fprintf(o,"\n");}fclose(o);return 0;}
void prof_start(void*main){if(!getenv("PROF"))return;th=main;CloseHandle(CreateThread(0,0,run,0,0,0));}
#else
void prof_start(void*m){}
#endif
