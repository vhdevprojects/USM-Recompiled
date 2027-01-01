#ifndef _WIN32
#define _GNU_SOURCE
#endif
#include "plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <process.h>
#include <direct.h>
// ---- Files that the launcher shares with the original game (own.inc of the launcher). A second name of the same file (hard link) gets a content
// of its own before anything is written; through a folder link below data or mods nothing is written, deleted or made. 1 = go on
extern char sys_gdir[600];
static int own_link(const char*p){size_t n=strlen(sys_gdir);if(!n||strncmp(p,sys_gdir,n))return 0;const char*r=p+n;while(*r=='/'||*r=='\\')r++;
 if(!((r[0]|32)=='d'&&(r[1]|32)=='a'&&(r[2]|32)=='t'&&(r[3]|32)=='a')&&!((r[0]|32)=='m'&&(r[1]|32)=='o'&&(r[2]|32)=='d'&&(r[3]|32)=='s'))return 0;
 char q[1200];for(const char*e=r;;e++)if(!*e||*e=='/'||*e=='\\'){size_t k=(size_t)(e-p);if(k>=sizeof q)return 1;memcpy(q,p,k);q[k]=0;
#ifdef _WIN32
  WIN32_FIND_DATAA w;HANDLE h=FindFirstFileA(q,&w);if(h!=INVALID_HANDLE_VALUE){FindClose(h);if((w.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&(w.dwReserved0==0xA0000003u||w.dwReserved0==0xA000000Cu))return 1;}
#else
  struct stat s;if(!lstat(q,&s)&&S_ISLNK(s.st_mode))return 1;
#endif
  if(!*e)return 0;}}
int pl_own(const char*p){if(own_link(p)){say("not written, belongs to the original: %s",p);return 0;}char q[1200];snprintf(q,sizeof q,"%s.own",p);int ok=0;
#ifdef _WIN32
 HANDLE h=CreateFileA(p,FILE_READ_ATTRIBUTES,7,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return 1;BY_HANDLE_FILE_INFORMATION i;int one=!GetFileInformationByHandle(h,&i)||i.nNumberOfLinks<2;CloseHandle(h);if(one)return 1;
 ok=CopyFileA(p,q,FALSE)&&MoveFileExA(q,p,MOVEFILE_REPLACE_EXISTING);if(!ok)DeleteFileA(q);
#else
 struct stat s;if(stat(p,&s)||!S_ISREG(s.st_mode)||s.st_nlink<2)return 1;FILE*a=fopen(p,"rb"),*b=a?fopen(q,"wb"):0;char t[16384];size_t n;ok=b!=0;while(ok&&(n=fread(t,1,sizeof t,a)))ok=fwrite(t,1,n,b)==n;
 if(a){ok=ok&&!ferror(a);fclose(a);}if(b)ok=!fclose(b)&&ok;ok=ok&&!rename(q,p);if(!ok)unlink(q);
#endif
 say(ok?"now a file of its own: %s":"not written, shared with the original: %s",p);return ok;}
int pl_map(u32 at,u32 n){return VirtualAlloc(G(at),n,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE)!=0||VirtualAlloc(G(at),n,MEM_COMMIT,PAGE_READWRITE)!=0;}
int pl_reserve(u32 at,u32 n){return VirtualAlloc(G(at),n,MEM_RESERVE,PAGE_READWRITE)!=0;}
int pl_commit(u32 at,u32 n){return VirtualAlloc(G(at),n,MEM_COMMIT,PAGE_READWRITE)!=0;}
u32 pl_uptime_ms(void){return GetTickCount();}
u64 pl_ns(void){static u64 f;LARGE_INTEGER a;if(!f){QueryPerformanceFrequency(&a);f=a.QuadPart;}QueryPerformanceCounter(&a);if(f==10000000)return(u64)a.QuadPart*100u;return(u64)a.QuadPart/f*1000000000u+(u64)a.QuadPart%f*1000000000u/f;}
u64 pl_unix100ns(void){FILETIME t;GetSystemTimeAsFileTime(&t);return((u64)t.dwHighDateTime<<32)|t.dwLowDateTime;}
void pl_sleep(u32 ms){Sleep(ms);}
void pl_sleep_until(u64 ns){static __declspec(thread) HANDLE t;static __declspec(thread) int no;if(!t&&!no){t=CreateWaitableTimerExW(0,0,2/* high resolution, Windows 10 1803 */,0x1F0003);no=!t;}u64 n=pl_ns();if(ns<=n)return;LARGE_INTEGER d;d.QuadPart=-(LONGLONG)((ns-n)/100);if(!d.QuadPart)return;if(t&&SetWaitableTimer(t,&d,0,0,0,FALSE))WaitForSingleObject(t,INFINITE);else Sleep((DWORD)((ns-n)/1000000u));}
void pl_yield(void){SwitchToThread();}u32 pl_tid(void){return GetCurrentThreadId();}int pl_ncpu(void){SYSTEM_INFO s;GetSystemInfo(&s);return s.dwNumberOfProcessors;}
struct PLM{SRWLOCK l;};struct PLC{CONDITION_VARIABLE v;};
PLM*pl_mutex(void){return(PLM*)calloc(1,sizeof(PLM));}void pl_lock(PLM*m){AcquireSRWLockExclusive(&m->l);}void pl_unlock(PLM*m){ReleaseSRWLockExclusive(&m->l);}
PLC*pl_cond(void){return(PLC*)calloc(1,sizeof(PLC));}void pl_wait(PLC*v,PLM*m,u32 ms){SleepConditionVariableSRW(&v->v,&m->l,ms,0);}void pl_wake(PLC*v){WakeAllConditionVariable(&v->v);}
typedef struct{void(*f)(void*);void*a;}TH;static unsigned __stdcall th(void*p){TH t=*(TH*)p;free(p);t.f(t.a);return 0;}
int pl_thread(void(*f)(void*),void*a){TH*t=(TH*)malloc(sizeof*t);t->f=f;t->a=a;HANDLE h=(HANDLE)_beginthreadex(0,0x200000,th,t,STACK_SIZE_PARAM_IS_A_RESERVATION,0);if(!h)return 0;CloseHandle(h);return 1;}
PLF pl_open(const char*p,int rd,int wr,int mode){if(wr&&!pl_own(p))return -1;HANDLE h=CreateFileA(p,(rd?GENERIC_READ:0)|(wr?GENERIC_WRITE:0),FILE_SHARE_READ|FILE_SHARE_WRITE,0,mode,FILE_ATTRIBUTE_NORMAL,0);return(PLF)h;}
int pl_read(PLF f,void*b,u32 n,i64 at){DWORD g=0;OVERLAPPED o={0};if(at>=0){o.Offset=(DWORD)at;o.OffsetHigh=(DWORD)(at>>32);}if(!ReadFile((HANDLE)f,b,n,&g,at>=0?&o:0))return GetLastError()==ERROR_HANDLE_EOF?0:-1;return(int)g;}
int pl_write(PLF f,const void*b,u32 n,i64 at){DWORD g=0;OVERLAPPED o={0};if(at>=0){o.Offset=(DWORD)at;o.OffsetHigh=(DWORD)(at>>32);}return WriteFile((HANDLE)f,b,n,&g,at>=0?&o:0)?(int)g:-1;}
i64 pl_seek(PLF f,i64 d,int how){LARGE_INTEGER a,r;a.QuadPart=d;return SetFilePointerEx((HANDLE)f,a,&r,how)?r.QuadPart:-1;}
i64 pl_size(PLF f){LARGE_INTEGER a;return GetFileSizeEx((HANDLE)f,&a)?a.QuadPart:-1;}int pl_trunc(PLF f,i64 n){return pl_seek(f,n,0)>=0&&SetEndOfFile((HANDLE)f);}void pl_close(PLF f){CloseHandle((HANDLE)f);}
static u64 ft(FILETIME t){return((u64)t.dwHighDateTime<<32)|t.dwLowDateTime;}
static void cv(PLD*d,const WIN32_FIND_DATAA*w){snprintf(d->name,260,"%s",w->cFileName);d->size=((u64)w->nFileSizeHigh<<32)|w->nFileSizeLow;d->mtime=ft(w->ftLastWriteTime);d->atime=ft(w->ftLastAccessTime);d->ctime=ft(w->ftCreationTime);d->dir=!!(w->dwFileAttributes&16);d->ro=w->dwFileAttributes&1;}
int pl_list(const char*dir,void(*f)(void*,const PLD*),void*u){char q[700];snprintf(q,700,"%s\\*",dir);WIN32_FIND_DATAA w;HANDLE h=FindFirstFileA(q,&w);if(h==INVALID_HANDLE_VALUE)return 0;do{PLD d;cv(&d,&w);f(u,&d);}while(FindNextFileA(h,&w));FindClose(h);return 1;}
int pl_stat(const char*p,PLD*d){WIN32_FILE_ATTRIBUTE_DATA a;if(!GetFileAttributesExA(p,GetFileExInfoStandard,&a))return 0;if(d){WIN32_FIND_DATAA w={0};w.dwFileAttributes=a.dwFileAttributes;w.nFileSizeHigh=a.nFileSizeHigh;w.nFileSizeLow=a.nFileSizeLow;w.ftLastWriteTime=a.ftLastWriteTime;w.ftLastAccessTime=a.ftLastAccessTime;w.ftCreationTime=a.ftCreationTime;cv(d,&w);}return 1;}
int pl_mkdir(const char*p){if(own_link(p))return 0;return _mkdir(p)==0;}int pl_rmdir(const char*p){if(own_link(p))return 0;return _rmdir(p)==0;}int pl_del(const char*p){if(own_link(p))return 0;return DeleteFileA(p);}
u64 pl_diskfree(const char*p,u64*t){ULARGE_INTEGER a,b,c;if(!GetDiskFreeSpaceExA(p,&a,&b,&c))return 0;*t=b.QuadPart;return a.QuadPart;}
void pl_local(i64 s,int o[8]){__time64_t t=s;struct tm m;_localtime64_s(&m,&t);o[0]=m.tm_year+1900;o[1]=m.tm_mon+1;o[2]=m.tm_wday;o[3]=m.tm_mday;o[4]=m.tm_hour;o[5]=m.tm_min;o[6]=m.tm_sec;o[7]=m.tm_isdst;}
void*lib_near(const char*n){return pl_lib(n);}void*pl_lib(const char*n){return LoadLibraryA(n);}void*pl_sym(void*h,const char*n){return(void*)GetProcAddress((HMODULE)h,n);}
#else
#include <pthread.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sched.h>
#include <dlfcn.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
// ---- Files that the launcher shares with the original game (own.inc of the launcher). A second name of the same file (hard link) gets a content
// of its own before anything is written; through a folder link below data or mods nothing is written, deleted or made. 1 = go on
extern char sys_gdir[600];
static int own_link(const char*p){size_t n=strlen(sys_gdir);if(!n||strncmp(p,sys_gdir,n))return 0;const char*r=p+n;while(*r=='/'||*r=='\\')r++;
 if(!((r[0]|32)=='d'&&(r[1]|32)=='a'&&(r[2]|32)=='t'&&(r[3]|32)=='a')&&!((r[0]|32)=='m'&&(r[1]|32)=='o'&&(r[2]|32)=='d'&&(r[3]|32)=='s'))return 0;
 char q[1200];for(const char*e=r;;e++)if(!*e||*e=='/'||*e=='\\'){size_t k=(size_t)(e-p);if(k>=sizeof q)return 1;memcpy(q,p,k);q[k]=0;
#ifdef _WIN32
  WIN32_FIND_DATAA w;HANDLE h=FindFirstFileA(q,&w);if(h!=INVALID_HANDLE_VALUE){FindClose(h);if((w.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&(w.dwReserved0==0xA0000003u||w.dwReserved0==0xA000000Cu))return 1;}
#else
  struct stat s;if(!lstat(q,&s)&&S_ISLNK(s.st_mode))return 1;
#endif
  if(!*e)return 0;}}
int pl_own(const char*p){if(own_link(p)){say("not written, belongs to the original: %s",p);return 0;}char q[1200];snprintf(q,sizeof q,"%s.own",p);int ok=0;
#ifdef _WIN32
 HANDLE h=CreateFileA(p,FILE_READ_ATTRIBUTES,7,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return 1;BY_HANDLE_FILE_INFORMATION i;int one=!GetFileInformationByHandle(h,&i)||i.nNumberOfLinks<2;CloseHandle(h);if(one)return 1;
 ok=CopyFileA(p,q,FALSE)&&MoveFileExA(q,p,MOVEFILE_REPLACE_EXISTING);if(!ok)DeleteFileA(q);
#else
 struct stat s;if(stat(p,&s)||!S_ISREG(s.st_mode)||s.st_nlink<2)return 1;FILE*a=fopen(p,"rb"),*b=a?fopen(q,"wb"):0;char t[16384];size_t n;ok=b!=0;while(ok&&(n=fread(t,1,sizeof t,a)))ok=fwrite(t,1,n,b)==n;
 if(a){ok=ok&&!ferror(a);fclose(a);}if(b)ok=!fclose(b)&&ok;ok=ok&&!rename(q,p);if(!ok)unlink(q);
#endif
 say(ok?"now a file of its own: %s":"not written, shared with the original: %s",p);return ok;}
#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif
static int mp(u32 at,u32 n,int p){void*w=(void*)G(at);void*r=mmap(w,n,p,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE|MAP_FIXED_NOREPLACE,-1,0);if(r==MAP_FAILED)return 0;if(r!=w){munmap(r,n);return 0;}return 1;}
int pl_map(u32 at,u32 n){return mp(at,n,PROT_READ|PROT_WRITE);}int pl_reserve(u32 at,u32 n){return mp(at,n,PROT_READ|PROT_WRITE);}int pl_commit(u32 at,u32 n){(void)at;(void)n;return 1;}
#ifdef CLOCK_BOOTTIME
#define UPT CLOCK_BOOTTIME /* with the time asleep, like Windows */
#else
#define UPT CLOCK_MONOTONIC
#endif
u32 pl_uptime_ms(void){struct timespec t;clock_gettime(UPT,&t);return(u32)((u64)t.tv_sec*1000u+t.tv_nsec/1000000);}
u64 pl_ns(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return(u64)t.tv_sec*1000000000u+t.tv_nsec;}
#define EP 116444736000000000ull
u64 pl_unix100ns(void){struct timespec t;clock_gettime(CLOCK_REALTIME,&t);return(u64)t.tv_sec*10000000u+t.tv_nsec/100+EP;}
void pl_sleep_until(u64 ns){struct timespec t={(time_t)(ns/1000000000u),(long)(ns%1000000000u)};while(clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&t,0)==EINTR);}
void pl_sleep(u32 ms){if(!ms){sched_yield();return;}struct timespec t={ms/1000,(long)(ms%1000)*1000000};while(nanosleep(&t,&t)&&errno==EINTR);}
void pl_yield(void){sched_yield();}u32 pl_tid(void){static _Thread_local u32 id;if(!id)id=(u32)syscall(SYS_gettid);return id;}int pl_ncpu(void){return(int)sysconf(_SC_NPROCESSORS_ONLN);}
struct PLM{pthread_mutex_t l;};struct PLC{pthread_cond_t v;};
PLM*pl_mutex(void){PLM*m=malloc(sizeof*m);pthread_mutex_init(&m->l,0);return m;}void pl_lock(PLM*m){pthread_mutex_lock(&m->l);}void pl_unlock(PLM*m){pthread_mutex_unlock(&m->l);}
PLC*pl_cond(void){PLC*m=malloc(sizeof*m);pthread_condattr_t a;pthread_condattr_init(&a);pthread_condattr_setclock(&a,CLOCK_MONOTONIC);pthread_cond_init(&m->v,&a);return m;}
void pl_wait(PLC*v,PLM*m,u32 ms){if(ms==0xffffffffu){pthread_cond_wait(&v->v,&m->l);return;}struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);u64 n=t.tv_nsec+(u64)(ms%1000)*1000000u;t.tv_sec+=ms/1000+n/1000000000u;t.tv_nsec=n%1000000000u;pthread_cond_timedwait(&v->v,&m->l,&t);}
void pl_wake(PLC*v){pthread_cond_broadcast(&v->v);}
typedef struct{void(*f)(void*);void*a;}TH;static void*th(void*p){TH t=*(TH*)p;free(p);t.f(t.a);return 0;}
int pl_thread(void(*f)(void*),void*a){TH*t=malloc(sizeof*t);t->f=f;t->a=a;pthread_t h;pthread_attr_t x;pthread_attr_init(&x);pthread_attr_setstacksize(&x,8<<20);if(pthread_create(&h,&x,th,t))return 0;pthread_detach(h);return 1;}
PLF pl_open(const char*p,int rd,int wr,int m){if(wr&&!pl_own(p))return -1;int fl=wr?(rd?O_RDWR:O_WRONLY):O_RDONLY;if(m==1)fl|=O_CREAT|O_EXCL;if(m==2)fl|=O_CREAT|O_TRUNC;if(m==4)fl|=O_CREAT;if(m==5)fl|=O_TRUNC;return open(p,fl|O_CLOEXEC,0644);}
int pl_read(PLF f,void*b,u32 n,i64 at){u32 g=0;while(g<n){ssize_t r=at>=0?pread((int)f,(char*)b+g,n-g,at+g):read((int)f,(char*)b+g,n-g);if(r<0){if(errno==EINTR)continue;return -1;}if(!r)break;g+=r;}return(int)g;}
int pl_write(PLF f,const void*b,u32 n,i64 at){u32 g=0;while(g<n){ssize_t r=at>=0?pwrite((int)f,(char*)b+g,n-g,at+g):write((int)f,(char*)b+g,n-g);if(r<0){if(errno==EINTR)continue;return -1;}g+=r;}return(int)g;}
i64 pl_seek(PLF f,i64 d,int how){return lseek((int)f,d,how==0?SEEK_SET:how==1?SEEK_CUR:SEEK_END);}
i64 pl_size(PLF f){struct stat s;return fstat((int)f,&s)?-1:s.st_size;}int pl_trunc(PLF f,i64 n){return !ftruncate((int)f,n);}void pl_close(PLF f){close((int)f);}
static u64 fti(struct timespec t){return(u64)t.tv_sec*10000000u+t.tv_nsec/100+EP;}
int pl_stat(const char*p,PLD*d){struct stat s;if(stat(p,&s))return 0;if(d){const char*q=strrchr(p,'/');snprintf(d->name,260,"%.259s",q?q+1:p);d->size=s.st_size;d->mtime=fti(s.st_mtim);d->atime=fti(s.st_atim);d->ctime=d->mtime;d->dir=S_ISDIR(s.st_mode);d->ro=0;}return 1;}
int pl_list(const char*dir,void(*f)(void*,const PLD*),void*u){DIR*h=opendir(dir);if(!h)return 0;struct dirent*e;while((e=readdir(h))){PLD d;char q[1200];snprintf(q,1200,"%s/%s",dir,e->d_name);memset(&d,0,sizeof d);if(pl_stat(q,&d))f(u,&d);}closedir(h);return 1;}
int pl_mkdir(const char*p){if(own_link(p))return 0;return !mkdir(p,0755);}int pl_rmdir(const char*p){if(own_link(p))return 0;return !rmdir(p);}int pl_del(const char*p){if(own_link(p))return 0;return !unlink(p);}
u64 pl_diskfree(const char*p,u64*t){struct statvfs s;if(statvfs(p,&s))return 0;*t=(u64)s.f_blocks*s.f_frsize;return(u64)s.f_bavail*s.f_frsize;}
void pl_local(i64 s,int o[8]){time_t t=s;struct tm m;localtime_r(&t,&m);o[0]=m.tm_year+1900;o[1]=m.tm_mon+1;o[2]=m.tm_wday;o[3]=m.tm_mday;o[4]=m.tm_hour;o[5]=m.tm_min;o[6]=m.tm_sec;o[7]=m.tm_isdst;}
void*pl_lib(const char*n){return dlopen(n,RTLD_NOW|RTLD_LOCAL);}void*pl_sym(void*h,const char*n){return dlsym(h,n);}
#endif

// the program cannot go on: message for the player (in test runs only in the log and on stderr), end with code 3
#ifdef _WIN32
void pl_fatal(const char*m){say("FATAL: %s",m);fprintf(stderr,"%s\n",m);fflush(0);if(!getenv("USM_TEST_COPY"))MessageBoxA(0,m,"Ultimate Spider-Man",MB_ICONERROR);ExitProcess(3);}
#else
void pl_fatal(const char*m){say("FATAL: %s",m);fprintf(stderr,"%s\n",m);fflush(0);_exit(3);}
#endif
