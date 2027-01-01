#include "sys.h"
#include "mod.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
i64 qpc(void);
#define mem8(a) LD8(a)
#define mem(a) LD32(a)
#define memf(a) LDF32(a)
// call of a function of the game: ecx, then arguments from left to right
u32 gcall(CPU*c,u32 f,u32 ecx,int n,...){va_list v;u32 a[12];va_start(v,n);for(int i=0;i<n;i++)a[i]=va_arg(v,u32);va_end(v);u32 r[8];memcpy(r,c->r,32);double*ft=c->ft;c->r[4]-=1024;for(int i=n;i--;){c->r[4]-=4;ST32(c->r[4],a[i]);}c->r[1]=ecx;c->r[2]=0;c->r[4]-=4;ST32(c->r[4],0);ICALL(f);u32 e=c->r[0];memcpy(c->r,r,32);c->ft=ft;return e;}
// ---- example 1, a call hook: start_wish.cpp of the mod (call at 005D70B8), loads a savegame without the menu
static int slot=-1,wanted;static float waited,calm;static double gt;u32 steps;float step_time;double step_cpu;
static u32 saves(void){u32 g=mem(0x9682E0);return g?mem(g+0xC0):0;}
static u32 menu(CPU*c){u32 s=mem(0x937B20);if(!s||!(gcall(c,0x60C230,s,0)&0xff))return 0;u32 m=mem(s+4);i32 i=(i32)mem(s+0xC);return m&&i>=0&&i<5?mem(m+i*4):0;}
static void advance(CPU*c,float t){waited+=t;u32 s=saves();if(s&&mem8(s+0x4C2)){wanted=0;say("[mod] the savegame is being loaded");return;}if(waited>90){wanted=0;say("[mod] no savegame could be loaded");return;}
 u32 m=menu(c);if(!m||!s)return;if(mem(m)==0x894648){gcall(c,mem(mem(m)+0x38),m,1,0);return;}
 u32 a=mem(m)==0x8946F8?mem(m+0xE4):0,b=a?mem(m+0xE8):0;int f=b&&!mem8(a+0x2D)&&!mem8(b+0x2D)&&!mem(0x98481C);calm=f?calm+t:0;if(calm<0.5f||((slot<0||!mem8(s+0x4BC+slot))&&(i32)gcall(c,0x573640,s,0)<0))return;calm=-5;ST16(m+0x104,0);gcall(c,0x6236C0,m,1,0);}
// from work/recomp-x64/rt/mod.c: which savegame is loaded at the start
void start_wish(const char*w){int l=w&&!strncmp(w,"load:",5)&&w[5]>='0'&&w[5]<='2'&&!w[6];if(!l&&(!w||strcmp(w,"continue")))return;slot=l?w[5]-'0':-1;wanted=1;}
// the savegame "continue" takes: the wished one, if it is there
static void recent(CPU*c){if(wanted&&slot>=0&&mem8(c->r[1]+0x4BC+slot)){say("[mod] savegame of slot %d",slot);RET((u32)slot,0)}ICALL(0x573640);}
void hook_57f583(CPU*c){recent(c);} void hook_57f5da(CPU*c){recent(c);}
void orig_step(CPU*c);void on_step(CPU*c,float t);u32 sys_malloc(u32,u32);
void hook_5d70b8(CPU*c){float t=memf(c->r[4]+4);steps++;step_time=t;double a=now();orig_step(c);step_cpu+=now()-a;if(wanted&&!getenv("NOLOAD"))advance(c,t);on_step(c,t);}
// ---- keys for tests: file "seconds code 0|1", seconds count from the moment the hero can be moved
extern u32 bench_moving;
static struct{double t;int k,d;}ks[200];static int nk=-1;static u8 kd[256];
void keys_step(double n,u8*k){if(nk<0){nk=0;const char*f=getenv("KEYS");FILE*h=f?fopen(f,"r"):0;while(h&&nk<200&&fscanf(h,"%lf %d %d",&ks[nk].t,&ks[nk].k,&ks[nk].d)==3)nk++;if(h)fclose(h);}for(int i=0;i<nk;i++)if(ks[i].t>=0&&n>=ks[i].t){kd[ks[i].k]=ks[i].d?0x80:0;ks[i].t=-1;say("[keys] %d %s",ks[i].k,ks[i].d?"down":"up");}if(bench_moving)kd[17]=0x80;memcpy(k,kd,256);}
// ---- function hook: the timer of the game (005821D0), as timer_next in render.cpp: one picture after every step.
// For the comparison of speed: fixed steps of 1/60 s without any waiting.
extern u32 loaded;u32 loaded;static int bn,bphase;static double b0,bs;double thread_cpu(void);static double c0;u32 bench_moving;void bye(void);
static void timer(CPU*c){static int pend;u32 self=c->r[1];if(!wanted&&!loaded&&!mem8(saves()+0x4C2)&&steps>400)loaded=steps;
 if(!getenv("BENCH")||!loaded||steps<loaded+300){ICALL(0x5821D0);return;}
 double r;if(pend){pend=0;ST8(self+0x38,1);r=-1.0;bn++;
  int len=bphase?1500:2000;if(bn==200){b0=now();c0=thread_cpu();bs=step_cpu;}if(bn==200+len){double t=now()-b0;say("BENCH %s: %d pictures, %.3f ms per picture (game step %.3f ms), CPU %.3f ms",bphase?"running":"standing",len,t/len*1e3,(step_cpu-bs)/len*1e3,(thread_cpu()-c0)/len*1e3);bn=0;bphase++;bench_moving=bphase==1;if(bphase==2)bye();}
 }else{pend=1;ST8(self+0x38,0);r=1.0/60;}
 {i64 q=qpc();ST64(self+8,q);}*c->ft++=(double)(float)r;c->r[4]+=4;}
void hook_5d7000(CPU*c){timer(c);}void hook_5d702c(CPU*c){timer(c);}
// ---- test help: MISSION=name starts a mission as the arena of the mod does (arena.cpp: force, mission_place, advance_starting);
// VENOM=1 changes the hero first, CHECK=n checkpoint of the story mission
extern void on_step(CPU*c,float t);static float mplace[3];static int mknown;
static u32 hero(void){u32 w=mem(0x95C770);return w&&(i32)mem(w+0x238)>0?mem(w+0x230):0;}
static float*sv(CPU*c,u32 o){return mem(0x965EF0)?(float*)GP(gcall(c,0x58F470,0,1,o)):0;}
void hook_5dd99a(CPU*c){u32 p=mem(c->r[4]+4);if(getenv("MISSION")&&p&&!mknown){memcpy(mplace,GP(p),12);mknown=1;say("[mission] place %.1f %.1f %.1f",mplace[0],mplace[1],mplace[2]);}ICALL(0x538570);}
void on_step(CPU*c,float t){static int st,tries;static float w,all;static u32 s;const char*n=getenv("MISSION");u32 m=mem(0x968518);if(!n||!loaded||!m||st==9)return;all+=t;w+=t;if(!s){s=sys_malloc(64,16);strcpy((char*)GP(s),n);}
 if(all<3)return;u32 cur=mem(m+0x40);if(getenv("CHECK")){float*k=sv(c,0x190);if(k)*k=(float)atoi(getenv("CHECK"));}
 if(cur){if(st!=9){st=9;say("[mission] script runs after %.1f s: %s",all,mem(cur+8)?(char*)GP(mem(cur+8)):"");}return;}
 if(getenv("VENOM")&&st==0&&(i32)mem(m+0xF0)==-1){memset(GP(m+0xD0),0,32);strcpy((char*)GP(m+0xD0),"venom");ST32(m+0xF0,0);st=1;w=-10;say("[mission] hero is changed to Venom");return;}
 if(w<0)return;if(mknown==1){mknown=2;w=-4;u32 p=sys_malloc(16,16);float q[3]={mplace[0],mplace[1]+1.5f,mplace[2]};memcpy(GP(p),q,12);gcall(c,0x64D280,0,2,p,1);say("[mission] hero moved there");return;}
 if(!mem8(m+0x80)&&!mem(m+0x3C)&&tries<8){tries++;w=-5;say("[mission] %s is requested",n);gcall(c,0x5C5A00,m,4,0,s,0,0);}}
