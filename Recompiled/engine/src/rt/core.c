#include "rt.h"
#include <stdio.h>
#include <stdlib.h>
u16 fn_index[0x46e000];FN FT[65536];GN GT[65536];
#ifdef MODDED
NOINL u64 rt_icallz(CPU*c,u32 sp,u32 cx,u32 a){const u32 x=a+0x200000u;u32 i;if(x<XN&&(i=xi[x])!=0){const GN g=JG[i];if(g)return g(c,sp,cx);c->r[4]=sp;c->r[1]=cx;JF[i](c);return RETV(c->r[0],c->r[4]);}c->r[4]=sp;c->r[1]=cx;rt_icall(c,a);return RETV(c->r[0],c->r[4]);}
#else
NOINL u64 rt_icallz(CPU*c,u32 sp,u32 cx,u32 a){c->r[4]=sp;c->r[1]=cx;rt_icall(c,a);return RETV(c->r[0],c->r[4]);}
#endif
#ifdef MEM_VAR
u8*g_mem;
#endif
#ifdef MODDED
u32 xi[XN];FN JF[131072];GN JG[131072];static u32 xn=1;
// a place that is already known keeps its number (a mod that is mapped again)
void xi_set(u32 a,FN f,GN g){const u32 x=a+0x200000u;if(x>=XN||xn>=131072)return;u32 i=xi[x];if(!i)i=xi[x]=xn++;JF[i]=f;JG[i]=g;}
#endif
void rt_init(void){
 for(u32 i=0;i<fn_count;i++){FT[i+1]=fn_entries[i].f;GT[i+1]=fn_entries[i].g;fn_index[fn_entries[i].a-TX0]=(u16)(i+1);}}
double rt_ld80(const void*p){u64 m;u16 e;memcpy(&m,p,8);memcpy(&e,(const char*)p+8,2);double s=(e&0x8000)?-1:1;e&=0x7fff;if(!m&&!e)return s*0.0;if(e==0x7fff)return(m<<1)?NAN:s*INFINITY;return s*ldexp((double)m,(int)e-16383-63);}
void rt_st80(void*p,double v){u64 m=0;u16 e=0;u64 q;memcpy(&q,&v,8);if(v==0){}else if(v!=v){e=0x7fff;m=0xc000000000000000ull|(q<<11);}else if(isinf(v)){e=0x7fff;m=0x8000000000000000ull;}else{int x;double f=frexp(fabs(v),&x);m=(u64)ldexp(f,64);e=(u16)(x+16382);}if(q>>63)e|=0x8000;memcpy(p,&m,8);memcpy((char*)p+8,&e,2);}
double rt_rnd(double v,u16 cw){switch(cw&0xc00){case 0:return nearbyint(v);case 0x400:return floor(v);case 0x800:return ceil(v);default:return trunc(v);}}
#ifndef _MSC_VER
u64 rt_rdtsc(void){return __builtin_ia32_rdtsc();}
#else
u64 rt_rdtsc(void){return __rdtsc();}
#endif
// a processor without MMX, 3DNow and SSE2: the game's own plain C and x87 ways are taken
void rt_cpuid(u32*a,u32*b,u32*c_,u32*d){u32 f=*a;*a=*b=*c_=*d=0;if(f==0){*a=1;*b=0x756e6547;*d=0x49656e69;*c_=0x6c65746e;}else if(f==1){*a=0x633;*d=0x00008011|0x02000000*0;}else if(f>=0x80000000u)*a=0x80000000u;}

// kind 0 sine, 1 cosine, 2 tangent, as fsin/fcos/fptan of the x87 unit: x modulo 3.243F6A8885A308D3 (hex, 66 bits). Exact integer
// remainder in units of 2^-64. From 2^63 on the instructions leave their operand unchanged.
NOINL double rt_bigsin(double x,int kind){double ax=fabs(x);if(!(ax<9223372036854775808.0))return x;int e;double f=frexp(ax,&e);u64 m=(u64)ldexp(f,53);int sh=e-53+64;/* ax*2^64 = m<<sh, sh>0 for ax>=1000 */
 u64 h=0,l=m;const u64 ph=6,pl=0x487ED5110B4611A6ull;/* 2 pi */
 for(int i=0;i<sh;i++){h=h<<1|l>>63;l<<=1;if(h>ph||h==ph&&l>=pl){u64 b=l<pl;l-=pl;h-=ph+b;}}
 /* twice the remainder against pi: quarter and rest */
 h=h<<1|l>>63;l<<=1;int q=0;const u64 qh=3,ql=0x243F6A8885A308D3ull;while(h>qh||h==qh&&l>=ql){u64 b=l<ql;l-=ql;h-=qh+b;q++;}
 double r=((double)h*18446744073709551616.0+(double)l)/36893488147419103232.0,s=sin(r),k=cos(r),S=q==0?s:q==1?k:q==2?-s:-k,K=q==0?k:q==1?-s:q==2?-k:s;if(x<0)S=-S;return kind==0?S:kind==1?K:S/K;}
NOINL void rt_fill(void*p,int v,size_t n){memset(p,v,n);}
NOINL void rt_copy(void*p,const void*q,size_t n){memmove(p,q,n);}
