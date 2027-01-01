// The translated game as a program of its own, 64 bit, one source for Linux and Windows. Guest memory = the lowest 4 GB of the
// process. Nothing of Windows is needed: files, threads, window, sound, input come from sys, Direct3D 9 from DXVK (Linux) or the system.
#ifndef _WIN32
#define _GNU_SOURCE
#endif
#include "plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include "guest_d3d9.h"
#include "mod.h"
#include "guest_bink.h"
#ifdef _WIN32
#include <windows.h>
#define strcasecmp _stricmp
#else
#include <strings.h>
#include <signal.h>
#include <sys/stat.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <ucontext.h>
#include <execinfo.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <sys/resource.h>
#endif
char g_gamedir[400],g_wdir[400];int host_hdr,player;int d3d_dxvk(void);void native_load(void);void mod_check(const char*);
void rt_init(void);void bye(void);double t0;static FILE*lg;static PLM*lm;
double now(void){return pl_ns()*1e-9;}i64 qpc(void){return(i64)(pl_ns()/100);}
double thread_cpu(void){
#ifdef _WIN32
 FILETIME a,b,k,u;GetThreadTimes(GetCurrentThread(),&a,&b,&k,&u);return((((u64)k.dwHighDateTime<<32)|k.dwLowDateTime)+(((u64)u.dwHighDateTime<<32)|u.dwLowDateTime))*1e-7;
#else
 struct timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec+t.tv_nsec*1e-9;
#endif
}
void say(const char*f,...){char b[2000];va_list v;va_start(v,f);vsnprintf(b,sizeof b,f,v);va_end(v);if(!lg)return;pl_lock(lm);fprintf(lg,"%8.3f %s\n",now()-t0,b);fflush(lg);pl_unlock(lm);}
static CPU*mainC;static volatile int over;
static const char*home_;/* set at a start by a player */static void stop(int e){if(e&&home_){char p[900],a[40];snprintf(p,900,"%s/usm-launcher",home_);snprintf(a,40,"--ended=%d",e);if(!fork()){setsid();for(int i=3;i<1024;i++)close(i);execl(p,p,a,(char*)0);_exit(1);}}extern volatile int sys_ending;if(sys_ending&&e>=77&&e<=79){say("error %d after the end was asked for: ended without a message",e);e=0;}say("end of the program, code %d",e);
#ifdef _WIN32
 TerminateProcess(GetCurrentProcess(),e);
#else
 _exit(e);
#endif
}
void sys_exit(int e){stop(e);}
// ---- host functions behind numbers
#define NCODE 8192
static FN tab[NCODE];static const char*tname[NCODE];static u32 ncode,calls[NCODE];static int counting;static TLS const char*inside;
u32 sys_code(FN f,const char*n){for(u32 i=0;i<ncode;i++)if(tab[i]==f&&tname[i]&&n&&!strcmp(tname[i],n))return SYS_CODE0+i;if(ncode>=NCODE){say("too many host functions");stop(70);}tab[ncode]=f;tname[ncode]=n;
#if defined(MODDED)&&!defined(TRACE)
 xi_set(SYS_CODE0+ncode,f,0);
#endif
 return SYS_CODE0+ncode++;}
const char*sys_name(u32 a){u32 k=a-SYS_CODE0;return k<ncode?tname[k]:inside;}void sys_icall(CPU*c,u32 a){rt_icall(c,a);}
static struct{u32 iat;const char*dll,*name;}IMP[]={
#include "imports.inc"
};
#define NIMP (sizeof IMP/sizeof*IMP)
static void dump(CPU*c,int stack){if(!c)return;say("  regs eax %08x ecx %08x edx %08x ebx %08x esp %08x ebp %08x esi %08x edi %08x",c->r[0],c->r[1],c->r[2],c->r[3],c->r[4],c->r[5],c->r[6],c->r[7]);
#ifdef TRACE
 {char b[1400]="  last functions";for(int i=40;i>0;i--)sprintf(b+strlen(b)," %x",c->trace[(c->tpos-i)&63]);say("%s",b);}
#endif
 if(!stack)return;char b[1400]="";int n=0;u32 s=c->r[4]&~3u,e=(s|0xfff)+1;for(;s<e&&n<40;s+=4){u32 v=LD32(s);if(v>=0x401006&&v<0x86e000&&(LD8(v-5)==0xe8||LD8(v-2)==0xff||LD8(v-3)==0xff||LD8(v-6)==0xff)){sprintf(b+strlen(b)," %x",v);n++;}}say("  return addresses%s",b);}
NOINL void rt_trap(CPU*c,u32 a,const char*w){say("TRAP %x %s",a,w);dump(c,1);stop(77);}
void rt_chk(CPU*c,u32 esp,u32 ret){static int n;if(ret==0x8223e2||ret==0x8222ca||ret==0x8227c4)return;if(n++<20){say("STACK after call, return address %x: esp %x, before %x",ret,c->r[4],esp);dump(c,1);}}
#ifdef MODDED
int mod_call(CPU*,u32);int mod_tramp(CPU*,u32);int mod_map(const char*);void mod_start(CPU*);static int modded;
#define f_81be00 own_81be00
#define f_821470 own_821470
#endif
NOINL void rt_icall(CPU*c,u32 a){
#ifdef MODDED
 if(modded&&mod_call(c,a))return;
#endif
 u32 k=a-SYS_CODE0;if(k<ncode){if(counting)calls[k]++;const char*o=inside;inside=tname[k];tab[k](c);inside=o;return;}
#ifdef MODDED
 if(modded&&mod_tramp(c,a))return;
#endif
 say("call of %x: no function there",a);rt_trap(c,a,"icall");}
static void missing(CPU*c){rt_trap(c,0,inside?inside:"import without a function");}
// ---- faults
#ifdef _WIN32
static LONG CALLBACK veh(EXCEPTION_POINTERS*e){DWORD k=e->ExceptionRecord->ExceptionCode;if(k!=0xC0000005&&k!=0xC0000094&&k!=0xC000001D&&k!=0xC00000FD)return EXCEPTION_CONTINUE_SEARCH;u64 ip=e->ContextRecord->Rip;HMODULE m=0;GetModuleHandleExA(6,(char*)ip,&m);if(m!=GetModuleHandleA(0))return EXCEPTION_CONTINUE_SEARCH;static LONG once;if(InterlockedIncrement(&once)>1)return EXCEPTION_CONTINUE_SEARCH;
 say("EXCEPTION %x at host +%llx, address %llx, in call of %s",(u32)k,(unsigned long long)(ip-(u64)m),(unsigned long long)e->ExceptionRecord->ExceptionInformation[1],inside?inside:"-");dump(sys_cpu(),1);stop(78);return 0;}
static void faults(void){AddVectoredExceptionHandler(1,veh);}
#else
static void onsig(int s,siginfo_t*i,void*u){static int once;if(once++)_exit(78);ucontext_t*x=(ucontext_t*)u;void*ip=(void*)x->uc_mcontext.gregs[REG_RIP];Dl_info d;memset(&d,0,sizeof d);dladdr(ip,&d);say("SIGNAL %d at %s+%lx (%s), address %p, in call of %s, thread %u",s,d.dli_fname?d.dli_fname:"?",(unsigned long)((char*)ip-(char*)d.dli_fbase),d.dli_sname?d.dli_sname:"-",i->si_addr,inside?inside:"-",pl_tid());
 void*a[40];int n=backtrace(a,40);for(int k=0;k<n;k++){memset(&d,0,sizeof d);dladdr(a[k],&d);say("   %s+%lx %s",d.dli_fname?d.dli_fname:"?",(unsigned long)((char*)a[k]-(char*)d.dli_fbase),d.dli_sname?d.dli_sname:"");}dump(sys_cpu(),1);if(mainC&&mainC!=sys_cpu()){say(" main thread");dump(mainC,1);}stop(78);}
static void faults(void){void*q[2];backtrace(q,2);struct sigaction a;memset(&a,0,sizeof a);a.sa_sigaction=onsig;a.sa_flags=SA_SIGINFO|SA_ONSTACK;int s[]={SIGSEGV,SIGBUS,SIGILL,SIGFPE,SIGABRT};for(int i=0;i<5;i++)sigaction(s[i],&a,0);}
static void altstack(void){static char st[1<<16];stack_t k={.ss_sp=st,.ss_size=sizeof st};sigaltstack(&k,0);}
#endif
// ---- setjmp of the game
#define NJ 64
static struct{u32 b;CPU*c;jmp_buf j;u32 r[8];double*ft;int v;}J[NJ];static int nj;
static int jfind(CPU*c,u32 b){for(int i=0;i<nj;i++)if(J[i].b==b&&J[i].c==c)return i;return-1;}
jmp_buf*rt_setjmp(CPU*c,u32 b){int i=jfind(c,b);if(i<0){static int nx;if(nj<NJ)i=nj++;else i=nx++%NJ;}J[i].b=b;J[i].c=c;memcpy(J[i].r,c->r,32);J[i].ft=c->ft;return&J[i].j;}
u32 rt_setjmp_back(CPU*c,u32 b){int i=jfind(c,b);memcpy(c->r,J[i].r,32);c->ft=J[i].ft;return J[i].v;}
static void x_longjmp(CPU*c){int i=jfind(c,A(0));if(i<0)rt_trap(c,0,"longjmp");J[i].v=A(1)?A(1):1;inside=0;longjmp(J[i].j,1);}
static void x_exit(CPU*c){extern volatile int sys_ending;sys_ending=1;say("exit(%d)",A(0));dump(c,1);stop((int)A(0));}
// ---- own replacements of the host
void i_CoCreateInstance_dx(CPU*);void i_SysStringLen(CPU*);void i_VariantClear(CPU*);
static const SYSIMP own[]={{"OLEAUT32.dll","#7",i_SysStringLen,0},{"OLEAUT32.dll","#9",i_VariantClear,0},{0,"CoCreateInstance",i_CoCreateInstance_dx,0},{0,"Direct3DCreate9",i_Direct3DCreate9,0},{0,"longjmp",x_longjmp,0},{0,"exit",x_exit,0},{0,"_exit",x_exit,0},{0,"ExitProcess",x_exit,0},{0,0,0,0}};
void f_81be00(CPU*c){snprintf(S_(A(2)),A(3),"%s\\userdata\\%s",sys_vdir,S_(A(0)));say("own folder: %s",S_(A(2)));RET(1,0)}
#ifndef MODDED
NOINL void rt_middle(CPU*c,u32 a){static int n;if(n++<50)say("MIDDLE of a function entered from outside: %x, called from %x",a,LD32(c->r[4]));}
#endif
void f_821470(CPU*c){RET(1,2)}
void pad_step(CPU*);void story_step(CPU*,float);u32 steptarget;void orig_step(CPU*c){float t=LDF32(c->r[4]+4);ICALL(steptarget)story_step(c,t);pad_step(c);}
// ---- pictures and watching
static u32 every=60,frames;static double sumf;static const char*wdir;
#ifdef MODDED
u32 g_frame(void){return frames;}static u32 mainT;u32 g_sp(void){return mainC&&pl_tid()==mainT?mainC->r[4]:0;}
#endif
static void present(u32 n){frames=n;double t=now();if(every&&(n==1||n%every==0)){char f[700];say("picture %u, %.1f per second, D3D objects %u, copied %.1f MB, read %.1f MB, locks %llu",n,n>1?every/(t-sumf):0,d3d_stat.objects,d3d_stat.copied/1e6,d3d_stat.copied_in/1e6,(unsigned long long)d3d_stat.locks);sumf=t;snprintf(f,700,"%s/pic%05u.bmp",wdir,n);d3d_shot(f);}if(over)bye();}
void counts(void){for(u32 i=0;i<ncode;i++)if(calls[i])say("USED %s %u",tname[i],calls[i]);}
void bye(void){char f[700];if(counting)counts();snprintf(f,700,"%s/pic99999.bmp",wdir);d3d_shot(f);
#ifndef _WIN32
 struct rusage r;getrusage(RUSAGE_SELF,&r);say("memory at most %ld MB",r.ru_maxrss/1024);
#endif
 say("end of the measurement");stop(0);}
static void testkeys(u8 k[256]){static u8 t[256];keys_step(now()-t0,t);for(int i=0;i<256;i++)k[i]|=t[i];}
static void*game(void*p){(void)p;
#ifndef _WIN32
 altstack();
#endif
 u32 n=0x400000,s=sys_malloc(n,4096);CPU*c=mainC=sys_cpu();c->r[4]=(s+n-4096)&~15u;
#ifdef MODDED
 mainT=pl_tid();
 if(modded)mod_start(c);
#endif
 say("entry point 8223d6, stack %x",s);ICALL(0x8223d6)say("game returned %x",c->r[0]);stop(0);return 0;}
#ifdef _WIN32
static DWORD WINAPI game1(void*p){game(p);return 0;}
#endif
static void own_path(char*o,const char*n,int cap){
#ifdef _WIN32
 GetModuleFileNameA(0,o,cap-100);char*e=strrchr(o,'\\');
#else
 ssize_t k=readlink("/proc/self/exe",o,cap-100);o[k>0?k:0]=0;char*e=strrchr(o,'/');
#endif
 strcpy(e?e+1:o,n);}
int main(int ac,char**av){
#ifndef _WIN32
 setenv("SDL_NO_SIGNAL_HANDLERS","1",1);// SIGTERM (logout, stop in a launcher) ends the program; a click on the close button stays the question of the game
#endif
// usm GAMEDIR WRITEDIR [SECONDS]
 static char own_[900];static char*list_[2];if(ac<2){/* started by hand: the folder of the program is the game */own_path(own_,"",900);{char*e=strrchr(own_,47);if(e&&e!=own_)*e=0;}if(chdir(own_))puts(own_);list_[0]=av[0];list_[1]=own_;av=list_;ac=2;}int player=ac<3;lm=pl_mutex();char q[900];wdir=player?av[1]:av[2];if(player){every=0;snprintf(q,900,"%s/userdata",wdir);mkdir(q,0755);}snprintf(q,900,player?"%s/userdata/run.log":"%s/run.log",wdir);lg=fopen(q,"w");if(player)home_=wdir;t0=now();const char*e;
 if((e=getenv("EVERY")))every=atoi(e);film_off=getenv("NOFILM")!=0;if(player){d3d_vsync=1;snprintf(q,900,"%s/usm_modern.ini",wdir);FILE*i=fopen(q,"r");char l[400];int v;while(i&&fgets(l,400,i))if(sscanf(l," VSync = %d",&v)==1)d3d_vsync=v!=0;if(i)fclose(i);}if((e=getenv("VSYNC")))d3d_vsync=atoi(e);{void start_wish(const char*);e=getenv("USM_START");start_wish(e||player?e:"continue");}counting=getenv("COUNT")!=0;
 if(!pl_map(0x400000,0x591000)){say("0x400000 is not free");return 2;}
 snprintf(q,900,"%s/userdata/original.bin",av[1]);FILE*h=fopen(q,"rb");if(!h){snprintf(q,900,"%s/USM.exe",av[1]);h=fopen(q,"rb");}if(!h){say("no %s",q);return 3;}size_t g=fread(G(0x400000),1,0x557000,h);g+=fread(G(0x988000),1,0x9000,h);fclose(h);(void)g;
 sys_init(av[1],wdir);rt_init();snprintf(g_gamedir,400,"%s",av[1]);snprintf(g_wdir,400,"%s",wdir);
#ifdef MODDED
 if(!getenv("NOMOD")){own_path(q,"img",900);strcat(q,
#ifdef _WIN32
 "\\"
#else
 "/"
#endif
 );modded=mod_map(q);say("%d mods from %s",modded,q);d3d_dxvk();native_load();}
#endif
 steptarget=0x5D70BD+LD32(0x5D70B9);if(getenv("KEYS")||getenv("BENCH"))sys_keys=testkeys;
 for(u32 i=0;i<NIMP;i++){const SYSIMP*L[3]={own,bink_imports,sys_imports};u32 v=0;for(int k=0;k<3&&!v;k++)for(const SYSIMP*s=L[k];s->name&&!v;s++)if(!strcmp(s->name,IMP[i].name)&&(!s->dll||!strcasecmp(s->dll,IMP[i].dll)))v=s->f?sys_code(s->f,s->name):s->data;if(!v){say("import %s %s is missing",IMP[i].dll,IMP[i].name);v=sys_code(missing,IMP[i].name);}ST32(IMP[i].iat,v);}
 d3d_on_present=present;faults();say("exe mapped, %u imports set, %u translated functions",(u32)NIMP,fn_count);double end=ac>3?atof(av[3]):0;
#ifdef _WIN32
 SetPriorityClass(GetCurrentProcess(),BELOW_NORMAL_PRIORITY_CLASS);timeBeginPeriod(1);DWORD o;(void)o;
#ifndef MODDED
 VirtualProtect((void*)0x401000,0x51a000,PAGE_READONLY,&o);
#endif
 CreateThread(0,64<<20,game1,0,STACK_SIZE_PARAM_IS_A_RESERVATION,0);
#else
#ifndef MODDED
 mprotect(G(0x401000),0x51a000,PROT_READ);// the mod changes places in there
#endif
 pthread_t th;pthread_attr_t x;pthread_attr_init(&x);pthread_attr_setstacksize(&x,64<<20);if(pthread_create(&th,&x,game,0)){say("no thread");return 4;}
#endif
 u32 lf=0;double lt=now();for(;;){pl_sleep(500);double t=now()-t0;if(end>0&&t>end){if(!over)say("time is over");if(over++>10)stop(0);}if(frames!=lf){lf=frames;lt=now();}else if(now()-lt>5){lt=now();say("no picture for 5 s (picture %u)",frames);dump(mainC,1);}}}
