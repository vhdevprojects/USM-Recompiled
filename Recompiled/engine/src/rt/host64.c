// The translated game as a 64 bit Windows program. Guest memory = the lowest 4 GB of the process (MEM_BASE 0), so a
// 32 bit address of the game is a real address. Everything outside goes through functions: sys (CRT, kernel, files, threads,
// sound, input), win_user.c (window), guest_d3d9.c (Direct3D).
#include "rt.h"
extern u32 g_modbase,g_modsize;
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <windows.h>
#include <psapi.h>
#include "sys.h"
#include "host.h"
#include "guest_d3d9.h"
#include "mod.h"
#include "guest_bink.h"
void rt_init(void);u32 sys_calloc(u32 n,u32 al);
char g_gamedir[400],g_wdir[400];static FILE*lg;static CRITICAL_SECTION lcs;double t0;
double now(void){static double f;LARGE_INTEGER a;if(!f){QueryPerformanceFrequency(&a);f=1.0/a.QuadPart;}QueryPerformanceCounter(&a);return a.QuadPart*f;}
i64 qpc(void){LARGE_INTEGER a;QueryPerformanceCounter(&a);return a.QuadPart;}
double thread_cpu(void){FILETIME a,b,k,u;GetThreadTimes(GetCurrentThread(),&a,&b,&k,&u);return((((u64)k.dwHighDateTime<<32)|k.dwLowDateTime)+(((u64)u.dwHighDateTime<<32)|u.dwLowDateTime))*1e-7;}
void say(const char*f,...){char b[2000];va_list v;va_start(v,f);vsnprintf(b,1999,f,v);va_end(v);b[1999]=0;if(!lg)return;EnterCriticalSection(&lcs);fprintf(lg,"%8.3f %s\n",now()-t0,b);fflush(lg);LeaveCriticalSection(&lcs);}
int player;// 1: started by a player, without the arguments of the tests
int host_hdr;static CPU*mainC;static HANDLE mainH;void hid_off(void);static void stop(int e){extern volatile int sys_ending;hid_off();if(sys_ending&&e>=77&&e<=79){say("error %d after the end was asked for: ended without a message",e);e=0;}if(e&&player){char m[900];snprintf(m,900,"The game has ended because of an error (code %d).\n\nDetails are in\n%s\\userdata\\run.log",e,g_gamedir);MessageBoxA(0,m,"Ultimate Spider-Man",MB_ICONERROR|MB_SETFOREGROUND|MB_TOPMOST);}say("end of the program, code %d",e);TerminateProcess(GetCurrentProcess(),e);}
void sys_exit(int e){stop(e);}
// ---- host functions behind numbers
#define NCODE 8192
static FN tab[NCODE];static const char*tname[NCODE];static u32 ncode;static u32 calls[NCODE];static int counting;
u32 sys_code(FN f,const char*n){for(u32 i=0;i<ncode;i++)if(tab[i]==f&&tname[i]&&n&&!strcmp(tname[i],n))return SYS_CODE0+i;if(ncode>=NCODE){say("too many host functions");stop(70);}tab[ncode]=f;tname[ncode]=n;
#if defined(MODDED)&&!defined(TRACE)
 xi_set(SYS_CODE0+ncode,f,0);
#endif
 return SYS_CODE0+ncode++;}
#define IMP_N 400
static struct{u32 iat;const char*dll,*name;}IMP[]={
#include "imports.inc"
};
#define NIMP (sizeof IMP/sizeof*IMP)
static int ok4(u32 a){MEMORY_BASIC_INFORMATION m;return a>=0x10000&&VirtualQuery((void*)(uintptr_t)a,&m,sizeof m)&&m.State==MEM_COMMIT&&!(m.Protect&0x101);}
u32 g_sp(void){return mainC&&GetCurrentThreadId()==GetThreadId(mainH)?mainC->r[4]:0;}
void dump(CPU*c){for(int k_=0;k_<8;k_++){u32 a_=c->r[k_]&~3;if(k_!=4&&a_>=0x10000&&ok4(a_)&&ok4(a_+60)){char q_[200]="";for(int i_=0;i_<16;i_++)sprintf(q_+strlen(q_)," %x",LD32(a_+4*i_));say("  at %x:%s",a_,q_);}}say("  regs eax %08x ecx %08x edx %08x ebx %08x esp %08x ebp %08x esi %08x edi %08x",c->r[0],c->r[1],c->r[2],c->r[3],c->r[4],c->r[5],c->r[6],c->r[7]);char b[1400]="  last functions";
#ifdef TRACE
 for(int i=40;i>0;i--)sprintf(b+strlen(b)," %x",c->trace[(c->tpos-i)&63]);say("%s",b);
#endif
 b[0]=0;int n=0;u32 s=c->r[4]&~3;if(ok4(s))for(int i=0;i<900&&n<40&&(i&1023||ok4(s+i*4));i++){if(!((s+i*4)&4095)&&!ok4(s+i*4))break;u32 v=LD32(s+i*4);if(((v>=0x401006&&v<0x86e000)||(g_modsize&&v-g_modbase-4096<g_modsize-4096))&&ok4(v-6)&&ok4(v-1)&&(LD8(v-5)==0xe8||LD8(v-2)==0xff||LD8(v-3)==0xff||LD8(v-6)==0xff)){sprintf(b+strlen(b)," %x",v);n++;}}say("  return addresses%s",b);}
NOINL void rt_trap(CPU*c,u32 a,const char*w){say("TRAP %x %s",a,w);dump(c);stop(77);}
void rt_chk(CPU*c,u32 esp,u32 ret){static int n;if(ret==0x8223e2||ret==0x8222ca||ret==0x8227c4||c->trace[(c->tpos-1)&63]==0x822754||c->trace[(c->tpos-1)&63]==0x822230)return;if(n++<20){say("STACK after call, return address %x: esp %x, before %x",ret,c->r[4],esp);dump(c);}}
static __declspec(thread) const char*inside;const char*sys_name(u32 a){u32 k=a-SYS_CODE0;return k<ncode?tname[k]:inside;}
void sys_icall(CPU*c,u32 a){rt_icall(c,a);}
extern u32 g_modbase,g_modsize;int mod_call(CPU*,u32);int mod_tramp(CPU*,u32);int mod_map(const char*);void mod_start(CPU*);void mod_check(const char*);static int modded;
NOINL void rt_icall(CPU*c,u32 a){
#ifdef MODDED
 {const u32 x=a+0x200000u;u32 i;if(x<XN&&(i=xi[x])!=0){JF[i](c);return;}}
#endif
 if(mod_call(c,a))return;u32 k=a-SYS_CODE0;if(k<ncode){
#ifdef TRACE
  calls[k]++;const char*o=inside;inside=tname[k];tab[k](c);inside=o;
#else
  tab[k](c);
#endif
  return;}
 if(mod_tramp(c,a))return;say("call of %x: no function there",a);rt_trap(c,a,"icall");}
static struct{const char*n;}miss[600];static int nmiss;static void missing(CPU*c){rt_trap(c,0,inside?inside:"import without a function");}
void counts(void){for(u32 i=0;i<ncode;i++)if(calls[i])say("USED %s %u",tname[i],calls[i]);}
// ---- faults
static LONG CALLBACK veh(EXCEPTION_POINTERS*e){DWORD k=e->ExceptionRecord->ExceptionCode;if(k!=0x80000002&&k!=0xC0000005&&k!=0xC0000094&&k!=0xC000001D&&k!=0xC00000FD&&k!=0xC0000374&&k!=0xC0000409)return EXCEPTION_CONTINUE_SEARCH;
 u64 ip=e->ContextRecord->Rip;HMODULE m=0;char n[300]="?";GetModuleHandleExA(6,(char*)ip,&m);if(m)GetModuleFileNameA(m,n,300);char*b=strrchr(n,'\\');b=b?b+1:n;int own=m==GetModuleHandleA(0);static LONG once;static int sys;
 if(!own&&sys++<6)say("exception %x in %s+%llx, address %llx, in call of %s",k,b,ip-(u64)m,(u64)e->ExceptionRecord->ExceptionInformation[1],inside?inside:"-");if(!own)return EXCEPTION_CONTINUE_SEARCH;
 if(InterlockedIncrement(&once)>1)return EXCEPTION_CONTINUE_SEARCH;CONTEXT*x=e->ContextRecord;say("EXCEPTION %x at %s+%llx, address %llx, in call of %s, thread %s",k,b,ip-(u64)m,(u64)e->ExceptionRecord->ExceptionInformation[1],inside?inside:"-",GetCurrentThreadId()==GetThreadId(mainH)?"main":"other");
 {u64 R_[]={x->Rax,x->Rcx,x->Rdx,x->Rbx,x->Rsi,x->Rdi,x->R8,x->R9,x->R10,x->R11,x->R12,x->R13,x->R14};for(int k_=0;k_<13;k_++){u32 a_=((u32)R_[k_]&~3)-32;if(R_[k_]>>32||!ok4(a_)||!ok4(a_+128))continue;char q_[400]="";for(int i_=0;i_<32;i_++)sprintf(q_+strlen(q_)," %x",LD32(a_+4*i_));say("  before %llx:%s",R_[k_],q_);{void sys_freelog(u32);sys_freelog((u32)R_[k_]);}}}if(getenv("FREELOG")){for(int w=0;w<2;w++){u32 L_=LD32(0x95c7b4+4*w);u32 n_=LD32(L_+0x1770);say("list %x count %u",L_,n_);for(u32 i=0;i<n_&&i<750;i++){u32 e_=LD32(L_+8*i);say("   %u: %x %x  table %x",i,e_,LD32(L_+8*i+4),ok4(e_)?LD32(e_):0);}}}say("  host rax %llx rcx %llx rdx %llx rbx %llx rsi %llx rdi %llx r8 %llx r9 %llx r10 %llx r11 %llx r14 %llx",x->Rax,x->Rcx,x->Rdx,x->Rbx,x->Rsi,x->Rdi,x->R8,x->R9,x->R10,x->R11,x->R14);{char q[400]="  host return addresses";u64*s=(u64*)x->Rsp;int t=0;for(int i=0;i<400&&t<14;i++)if(s[i]-(u64)m<0x4000000){sprintf(q+strlen(q)," %llx",s[i]-(u64)m);t++;}say("%s",q);}
 CPU*c=sys_cpu();dump(c);if(c!=mainC&&mainC){say(" main thread:");dump(mainC);}stop(78);return 0;}
static LONG WINAPI uef(EXCEPTION_POINTERS*e){say("unhandled exception %x at %p, in call of %s",e->ExceptionRecord->ExceptionCode,e->ExceptionRecord->ExceptionAddress,inside?inside:"-");dump(sys_cpu());stop(79);return 0;}
// ---- setjmp of the game
#define NJ 64
static struct{u32 b;CPU*c;jmp_buf j;u32 r[8];double*ft;int v;}J[NJ];static int nj;
static int jfind(CPU*c,u32 b){for(int i=0;i<nj;i++)if(J[i].b==b&&J[i].c==c)return i;return-1;}
jmp_buf*rt_setjmp(CPU*c,u32 b){int i=jfind(c,b);if(i<0){static int nx;if(nj<NJ)i=nj++;else i=nx++%NJ;}J[i].b=b;J[i].c=c;memcpy(J[i].r,c->r,32);J[i].ft=c->ft;return&J[i].j;}
u32 rt_setjmp_back(CPU*c,u32 b){int i=jfind(c,b);memcpy(c->r,J[i].r,32);c->ft=J[i].ft;return J[i].v;}
static void x_longjmp(CPU*c){int i=jfind(c,A(0));if(i<0)rt_trap(c,0,"longjmp");J[i].v=A(1)?A(1):1;inside=0;longjmp(J[i].j,1);}
// ---- own replacements of the host
static void x_exit(CPU*c){say("exit(%d)",A(0));dump(c);stop(A(0));}
#ifndef HAVE_IO

int sys_audio_open(int rate,int ch){return-1;}void sys_audio_put(int h,const void*p,int n){}int sys_audio_queued(int h){return 0;}void sys_audio_close(int h){}
#endif
void i_CoCreateInstance_dx(CPU*);void i_SysStringLen(CPU*);void i_VariantClear(CPU*);void i_DirectSoundCreate8(CPU*);static const SYSIMP own[]={{"DSOUND.dll","#11",i_DirectSoundCreate8},{"OLEAUT32.dll","#7",i_SysStringLen},{"OLEAUT32.dll","#9",i_VariantClear},{0,"CoCreateInstance",i_CoCreateInstance_dx},{0,"Direct3DCreate9",i_Direct3DCreate9},{0,"longjmp",x_longjmp},{0,"exit",x_exit},{0,"_exit",x_exit},{0,"ExitProcess",x_exit},{0}};
void own_81be00(CPU*c){char*f=(char*)GP(A(0));_snprintf((char*)GP(A(2)),A(3),"%s\\userdata\\%s",g_gamedir,f);say("own folder: %s",GP(A(2)));RET(1,0)}
void own_821470(CPU*c){say("game controller of DirectInput left out");RET(1,2)}
u32 steptarget;void orig_step(CPU*c){ICALL(steptarget)}
// ---- pictures and watching
static u32 every=60,frames;static double sumf;
void keys_step(double,u8*);extern void(*sys_keys)(u8*);static void testkeys(u8*d){static double a;if(!loaded)return;if(!a)a=now();u8 k[256];keys_step(now()-a,k);for(int i=0;i<256;i++)d[i]|=k[i];}
void bye(void);static volatile int over;static void present(u32 n){frames=n;if(over)bye();double t=now();if(player){if(n==1)say("first picture");return;}extern u32 lost_at;static int lp=-1;if(lp<0)lp=getenv("LOSTPICS")!=0;static double pf=-1,pt;static int ps=1;if(pf<0){pf=1e9;const char*e=getenv("PICS");if(e)sscanf(e,"%lf:%lf:%d",&pf,&pt,&ps);if(ps<1)ps=1;}/* PICS=FROM:TO:STEP, seconds, for tests */{const double s=t-t0;if(s>=pf&&s<pt&&n%ps==0){char f[500];sprintf(f,"%s\\cap%05d.bmp",g_wdir,n);d3d_shot(f);}}if(n==1||n%every==0||(lp&&lost_at&&n-lost_at<2)){char f[500];say("picture %u, %.1f per second, D3D objects %u, copied %.1f MB, read %.1f MB, locks %llu",n,n>1?every/(t-sumf):0,d3d_stat.objects,d3d_stat.copied/1e6,d3d_stat.copied_in/1e6,d3d_stat.locks);sumf=t;sprintf(f,"%s\\pic%05d.bmp",g_wdir,n);d3d_shot(f);}}
static void memmaps(void){u32 n=LD32(0x95C7F4),m=LD32(0x95C2F0);say("resource buffer: %u of %u KB used, memory map %d of %u in use",LD32(0x95C180)/1024,LD32(0x95C1C8)/1024,(i32)LD32(0x921CB0),n);static const char*const P[]={"start","hero","language","mission","common","strip","district","standalone"};for(u32 i=0;m&&i<n;i++)for(int k=0;k<8;k++){u32 e=m+i*0x90+0x10+16*k;say("memory map %u, %s: %d places of %u KB",i,P[k],LD32(e+12),LD32(e+8)/1024);}}
u32 g_frame(void){return frames;}
void bye(void){if(getenv("MEM"))memmaps();{extern int d3d_count;void d3d_locks(void);if(d3d_count)d3d_locks();}char f[500];if(counting)counts();sprintf(f,"%s\\pic99999.bmp",g_wdir);d3d_shot(f);PROCESS_MEMORY_COUNTERS_EX p;GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&p,sizeof p);say("end of the measurement, memory %llu MB private",(u64)p.PrivateUsage>>20);stop(0);}
static u32 gstack(u32 n){u32 s=sys_malloc(n,4096);return s;}
static DWORD WINAPI game(void*p){u32 n=0x400000,s=gstack(n);CPU*c=mainC=sys_cpu();c->r[4]=(s+n-4096)&~15;if(modded)mod_start(c);say("entry point 8223d6, stack %x",s);ICALL(0x8223d6)say("game returned %x",c->r[0]);stop(0);return 0;}
int main(int ac,char**av){// usm64 GAMEDIR WRITEDIR SECONDS
 player=ac<4;if(!player&&!getenv("NORMALPRIO"))SetPriorityClass(GetCurrentProcess(),BELOW_NORMAL_PRIORITY_CLASS);timeBeginPeriod(1);InitializeCriticalSection(&lcs);char q[600];if(player){if(ac>1)GetFullPathNameA(av[1],sizeof g_gamedir,g_gamedir,0);else{GetModuleFileNameA(0,g_gamedir,sizeof g_gamedir);char*e=strrchr(g_gamedir,92);if(e)*e=0;}size_t gl=strlen(g_gamedir);if(gl&&g_gamedir[gl-1]==92)g_gamedir[gl-1]=0;strcpy(g_wdir,g_gamedir);sprintf(q,"%s\\userdata",g_gamedir);CreateDirectoryA(q,0);strcat(q,"\\run.log");if(!getenv("USM_TEST_COPY"))CreateMutexA(0,0,"USM");/* test runs must not lock out the game of the user */}else{strcpy(g_gamedir,av[1]);strcpy(g_wdir,av[2]);sprintf(q,"%s\\run.log",g_wdir);}lg=fopen(q,"w");t0=now();
 if(getenv("EVERY"))every=atoi(getenv("EVERY"));{extern int d3d_count;d3d_count=getenv("LOCKS")!=0;}film_off=getenv("NOFILM")!=0;if(getenv("KEYS"))sys_keys=testkeys;if(player){sprintf(q,"%s\\usm_modern.ini",g_gamedir);d3d_vsync=1;FILE*i=fopen(q,"r");char l[400];int v;while(i&&fgets(l,400,i))if(sscanf(l," VSync = %d",&v)==1)d3d_vsync=v!=0;if(i)fclose(i);}/* host64.ini beside the game: HDR and real full screen of the 64 bit version. Both stay off, whatever usm_modern.ini says, until they are switched on here */{int bl=1,fs_=0,v;char l[400];sprintf(q,"%s\\usm_modern.ini",g_gamedir);FILE*i=fopen(q,"r");while(i&&fgets(l,400,i))if(sscanf(l," Borderless = %d",&v)==1){bl=v;break;}if(i)fclose(i);sprintf(q,"%s\\host64.ini",g_gamedir);i=fopen(q,"r");while(i&&fgets(l,400,i))if(sscanf(l," HDR = %d",&v)==1)host_hdr=v!=0;else if(sscanf(l," FullScreen = %d",&v)==1)fs_=v!=0;if(i)fclose(i);if(getenv("HDRTEST"))host_hdr=1;if(getenv("FULLTEST")||(fs_&&!bl))d3d_window=0;say("host64.ini: HDR %s, real full screen %s",host_hdr?"allowed":"off",d3d_window?"off":"on");}if(getenv("VSYNC"))d3d_vsync=atoi(getenv("VSYNC"));counting=getenv("COUNT")!=0;SetCurrentDirectoryA(g_gamedir);
 if(!VirtualAlloc((void*)0x400000,0x591000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE)){say("0x400000 is not free, error %u",GetLastError());stop(2);}
 sprintf(q,"%s\\userdata\\original.bin",g_gamedir);FILE*h=fopen(q,"rb");if(!h){sprintf(q,"%s\\USM.exe",g_gamedir);h=fopen(q,"rb");}if(!h){say("no %s",q);stop(3);}fread((void*)0x400000,1,0x557000,h);fread((void*)0x988000,1,0x9000,h);fclose(h);
 sys_init(g_gamedir,g_wdir);rt_init();if(!getenv("NOMOD")){if(getenv("MODIMAGE"))snprintf(q,500,"%s",getenv("MODIMAGE"));else{/* images: NAME.img\ beside NAME.exe, else img\ */GetModuleFileNameA(0,q,490);char*e_=strrchr(q,'.');strcpy(e_?e_:q,".img\\");if(GetFileAttributesA(q)==INVALID_FILE_ATTRIBUTES){e_=strrchr(q,'\\');e_[0]=0;e_=strrchr(q,'\\');strcpy(e_?e_+1:q,"img\\");}}modded=mod_map(q);}{int d3d_dxvk(void);d3d_dxvk();void native_load(void);native_load();}if(!modded){void start_wish(const char*);start_wish(getenv("USM_START"));}/* with the mod its own start_wish.cpp does it */steptarget=0x5D70BD+LD32(0x5D70B9);
 for(u32 i=0;i<NIMP;i++){const SYSIMP*L[3]={own,bink_imports,sys_imports};u32 v=0;for(int k=0;k<3&&!v;k++)for(const SYSIMP*s=L[k];s->name&&!v;s++)if(!strcmp(s->name,IMP[i].name)&&(!s->dll||!_stricmp(s->dll,IMP[i].dll)))v=s->f?sys_code(s->f,s->name):s->data;if(!v){say("import %s %s is missing",IMP[i].dll,IMP[i].name);v=sys_code(missing,IMP[i].name);}ST32(IMP[i].iat,v);}
 DWORD o;if(!modded)VirtualProtect((void*)0x401000,0x51a000,PAGE_READONLY,&o);d3d_on_present=present;AddVectoredExceptionHandler(1,veh);SetUnhandledExceptionFilter(uef);say("exe mapped, %u imports set, %u translated functions",(u32)NIMP,fn_count);
 mainH=CreateThread(0,64<<20,game,0,STACK_SIZE_PARAM_IS_A_RESERVATION,0);double end=player?1e30:t0+atof(av[3]);u32 lf=0;double lt=now();
 static int wn_;{void prof_start(void*);prof_start(mainH);}while(WaitForSingleObject(mainH,500)==WAIT_TIMEOUT){if(modded&&(++wn_,player?wn_==10||wn_==60||wn_==240:!(wn_%10)))mod_check("running");double t=now();if(t>end&&!over){say("time is over");over=1;}if(t>end+5){say("the main thread does not end by itself");if(mainC)dump(mainC);stop(0);}if(frames!=lf){lf=frames;lt=t;}else if(t-lt>5){lt=t;SuspendThread(mainH);CONTEXT x;x.ContextFlags=CONTEXT_FULL;GetThreadContext(mainH,&x);ResumeThread(mainH);say("no picture for 5 s (picture %u), host ip %llx",frames,x.Rip);if(mainC)dump(mainC);}}
 return 0;}
