// The 8 Bink functions the game uses, on the film library usmfilm (FFmpeg). Same file for Windows and Linux.
// The game reads four words of the film object: width, height, number of pictures, number of the picture (from 1).
#include "rt.h"
#include <stdio.h>
#include <stdlib.h>
#include "sys.h"
#include "guest_bink.h"
#ifdef _WIN32
#include <windows.h>
#define DLSYM(h,n) ((void*)GetProcAddress((HMODULE)h,n))
static void*lib(void){char q[600];GetModuleFileNameA(0,q,500);char*s=strrchr(q,'\\');strcpy(s?s+1:q,"usmfilm.dll");return(void*)LoadLibraryA(q);}
#else
#include <dlfcn.h>
#define DLSYM dlsym
static void*lib(void){extern void*lib_near(const char*);return lib_near("libusmfilm.so");}
#endif
double now(void);int film_off;
static void*(*f_open)(const char*,int*);static int(*f_next)(void*,u8*,int);static int(*f_sound)(void*,void*,int);static void(*f_close)(void*);
// The library wants UTF-8, the game names its files in the code page of Windows: without this no film opens in a folder with an umlaut
static void*open_film(const char*p,int*q){
#ifdef _WIN32
 wchar_t w[1200];char u[3600];if(MultiByteToWideChar(CP_ACP,0,p,-1,w,1200)&&WideCharToMultiByte(CP_UTF8,0,w,-1,u,sizeof u,0,0))return f_open(u,q);
#endif
 return f_open(p,q);}
typedef struct{void*f,*better;/* film of a mod: only its pictures are taken, see note_better_film in device.cpp */int rate,h,shown,step;double fps,t0;u8*pic;int dec;}B;// real part, its address lies in the guest object at +16
#define OBJ B*b=*(B**)GP(A(0)+16);const u32 g=A(0);(void)g
static u8 pcm[1<<18];
static void feed(B*b){int n;while((n=f_sound(b->f,pcm,sizeof pcm))>0)if(b->h>=0)sys_audio_put(b->h,pcm,n);}
static void i_open(CPU*c){if(LD32(c->r[4])==0x629a5f)memset(GP(c->r[4]+0x8c),0,0x80); /* fault of the original: the picture record of the film player at 6299e0 is never cleared, its kind (+c) is what lay on the stack */ const char*p=(const char*)GP(A(0));static int t;if(!t){t=1;void*l=lib();if(l){*(void**)&f_open=DLSYM(l,"film_open");*(void**)&f_next=DLSYM(l,"film_next");*(void**)&f_sound=DLSYM(l,"film_sound");*(void**)&f_close=DLSYM(l,"film_close");}else say("film library usmfilm not found");}
 if(film_off||!f_close){say("film %s left out",p);RET(0,2)}int q[6]={0};char rp[1200];void*f=open_film(sys_find(p,rp,1200,0)?rp:p,q);if(!f){say("film %s cannot be opened",p);RET(0,2)}
 B*b=(B*)calloc(1,sizeof*b);b->f=f;
 {const u32 e=A(0)+(u32)strlen(p)+1;if(e-A(0)+8<=256&&!memcmp(GP(e),"USMF",4)){const char*m=(const char*)GP(LD32(e+4));int z[6]={0};void*v=open_film(sys_find(m,rp,1200,0)?rp:m,z);
  const int fits=v&&z[0]>0&&z[1]>0&&z[0]<=4096&&z[1]<=4096&&abs(z[2]-q[2])<=2;if(fits)b->pic=(u8*)malloc((size_t)z[0]*z[1]*4);
  if(b->pic&&f_next(v,b->pic,z[0]*4)){b->better=v;q[0]=z[0];q[1]=z[1];say("film: pictures from %s",m);}else{say("film: %s cannot be used (%d x %d, %d pictures), the original is shown",m,z[0],z[1],z[2]);free(b->pic);b->pic=0;if(v)f_close(v);}}}
b->fps=q[3]/1000.0;if(b->fps<1)b->fps=30;b->rate=q[4];b->h=b->rate?sys_audio_open(b->rate,2):-1;u32 g=sys_malloc(64,16);memset(GP(g),0,64);ST32(g,q[0]);ST32(g+4,q[1]);ST32(g+8,q[2]);ST32(g+12,1);*(B**)GP(g+16)=b;b->t0=0;say("film %s: %d x %d, %d pictures, %.3f per second, sound %d",p,q[0],q[1],q[2],b->fps,b->rate);RET(g,2)}
static void i_next(CPU*c){OBJ;ST32(g+12,LD32(g+12)+1);b->step++;RET(0,1)}
static void i_do(CPU*c){OBJ;b->dec=1;if(!b->t0)b->t0=now();RET(0,1)}
static void i_copy(CPU*c){OBJ;int r=0;if(b->dec){u8*d=(u8*)GP(A(1)+A(5)*4+A(4)*A(2));r=f_next(b->f,b->better?0:d,A(2));b->dec=0;
 if(b->better&&r){if(b->pic){/* the first picture is there since i_open */const int w=(int)LD32(g)*4,n=(int)LD32(g+4);for(int y=0;y<n;y++)memcpy(d+(size_t)y*A(2),b->pic+(size_t)y*w,w);free(b->pic);b->pic=0;}else f_next(b->better,d,A(2));}/* a picture that is missing: the one before stays */
 feed(b);if(!r)ST32(g+12,LD32(g+8));}RET(0,7)}
// 1 = still too early for the next picture
static void i_wait(CPU*c){OBJ;int w=b->t0&&now()<b->t0+b->step/b->fps;if(b->t0&&now()>b->t0+b->step/b->fps+.5)b->t0=now()-b->step/b->fps;RET(w,1)}
static void i_close(CPU*c){OBJ;f_close(b->f);if(b->better)f_close(b->better);free(b->pic);if(b->h>=0)sys_audio_close(b->h);say("film ends at picture %u",LD32(g+12));free(b);sys_free(g);RET(0,1)}
static void i_ods(CPU*c)RET(1,1)static void i_sss(CPU*c)RET(1,2)
const SYSIMP bink_imports[]={{0,"_BinkOpen@8",i_open},{0,"_BinkNextFrame@4",i_next},{0,"_BinkCopyToBuffer@28",i_copy},{0,"_BinkDoFrame@4",i_do},{0,"_BinkWait@4",i_wait},{0,"_BinkClose@4",i_close},{0,"_BinkOpenDirectSound@4",i_ods},{0,"_BinkSetSoundSystem@8",i_sss},{0}};
