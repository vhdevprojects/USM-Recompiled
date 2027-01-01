// the program starts itself anew (restart_game of the mod): same program, same arguments, the environment is handed on
#ifdef _WIN32
#include <windows.h>
unsigned sys_restart(void){wchar_t e[1000];GetModuleFileNameW(0,e,1000);size_t n=wcslen(GetCommandLineW())+1;wchar_t*l=malloc(2*n);memcpy(l,GetCommandLineW(),2*n);STARTUPINFOW s={sizeof s};PROCESS_INFORMATION p;BOOL r=CreateProcessW(e,l,0,0,FALSE,0,0,0,&s,&p);free(l);if(!r)return 0;CloseHandle(p.hThread);CloseHandle(p.hProcess);return p.dwProcessId;}
unsigned sys_pid(void){return GetCurrentProcessId();}
void sys_wait_pid(unsigned id,int ms){HANDLE h=OpenProcess(SYNCHRONIZE,FALSE,id);if(h){WaitForSingleObject(h,ms);CloseHandle(h);}}
#else
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/types.h>
unsigned sys_restart(void){static char b[20000];static char*a[60];FILE*f=fopen("/proc/self/cmdline","rb");if(!f)return 0;size_t n=fread(b,1,sizeof b-1,f);fclose(f);int k=0;for(size_t i=0;i<n&&k<59;){a[k++]=b+i;while(i<n&&b[i])i++;i++;}a[k]=0;pid_t p=fork();if(p<0)return 0;if(!p){for(int i=3;i<1024;i++)close(i);execv("/proc/self/exe",a);_exit(1);}return p;}
unsigned sys_pid(void){return getpid();}
void sys_wait_pid(unsigned id,int ms){while(ms>0&&!kill(id,0)){usleep(50000);ms-=50;}}
#endif
