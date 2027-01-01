// Run time for the translated code. MEM_BASE: where the 32 bit address 0 lies in the process (constant).
#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <setjmp.h>
#include <xmmintrin.h>
#include <emmintrin.h>
#ifdef _MSC_VER
#include <intrin.h>
#pragma warning(disable:4146 4102 4101 4189 4702 4244 4305 4293 4723 4756)
#pragma intrinsic(fabs,sqrt)
#ifdef _WIN64
#define UNL __unaligned
#else
#define UNL
#endif
#define NOINL __declspec(noinline)
#define PURE
#else
#define UNL
#define NOINL __attribute__((noinline))
#endif
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef uint64_t u64;typedef int8_t i8;typedef int16_t i16;typedef int32_t i32;typedef int64_t i64;typedef __m128 V;
typedef struct CPU{u32 r[8];double*ft;u32 fsbase;u16 fcw;u16 pad;V x[8];double fstk[80];void*user;u32 trace[64];u32 tpos;u32 left,fl,ra,to,owner,skip;}CPU;
// places a mod can change at run time (gen.js live=...): left = the hook has already finished the function, fl = flags, ra = address the
// last translated function returned to (only set by functions that begin in the middle of another one)
void rt_site(CPU*,u32 at,int depth);int rt_head(CPU*,u32 at);typedef struct{u32 a,n;char k;u32 f;}LIVEP;extern const LIVEP live_places[];extern const u32 live_count;
typedef void(*FN)(CPU*);
#if defined(_WIN32)&&!defined(_WIN64)
#define GCALL __fastcall
#else
#define GCALL
#endif
// inside: esp and ecx go in as arguments, esp and eax come back in one value; f_X(CPU*) is the same function for hosts and mods
typedef u64(GCALL*GN)(CPU*,u32,u32);
#define RETV(a,sp) (((u64)(u32)(a)<<32)|(u32)(sp))
#define WRAP(g) const u64 z=g(c,c->r[4],c->r[1]);c->r[4]=(u32)z;c->r[0]=(u32)(z>>32);
// /DKEEPCHECK: which functions said to change ebx, ebp, esi, edi really come back with other values?
#ifdef KEEPCHECK
void rt_keep(CPU*c,u32 a,u32 b,u32 d,u32 s,u32 e);
#define KCHK0 const u32 q3_=c->r[3],q5_=c->r[5],q6_=c->r[6],q7_=c->r[7];
#define KCHK1(a) if(q3_!=c->r[3]||q5_!=c->r[5]||q6_!=c->r[6]||q7_!=c->r[7])rt_keep(c,a,q3_,q5_,q6_,q7_);
#else
#define KCHK0
#define KCHK1(a)
#endif
typedef struct{u32 a;FN f;GN g;}FENT;extern GN GT[];extern const FENT fn_entries[];extern const u32 fn_count;
#ifndef MEM_BASE
#define MEM_BASE 0
#endif
#if defined(_WIN64)||defined(__x86_64__)
#define AD(x,d) ((u64)(u32)(x)+(u64)(i64)(d))
#else
#define AD(x,d) ((u32)(x)+(u32)(d))
#endif
#ifdef MEM_VAR
extern u8*g_mem;
#define G(a) (g_mem+(u32)(a))
#else
// an address of 64 bits comes from AD and is not cut
#define G(a) ((u8*)((uintptr_t)MEM_BASE+(sizeof(a)==8?(uintptr_t)(a):(uintptr_t)(u32)(a))))
#endif
#ifdef _MSC_VER
#define LD8(a) (*(u8*)G(a))
#define LD16(a) (*(u16 UNL*)G(a))
#define LD32(a) (*(u32 UNL*)G(a))
#define LD64(a) (*(u64 UNL*)G(a))
#define LDF32(a) (*(float UNL*)G(a))
#define LDF64(a) (*(double UNL*)G(a))
#define ST8(a,v) (*(u8*)G(a)=(u8)(v))
#define ST16(a,v) (*(u16 UNL*)G(a)=(u16)(v))
#define ST32(a,v) (*(u32 UNL*)G(a)=(u32)(v))
#define ST64(a,v) (*(u64 UNL*)G(a)=(u64)(v))
#define STF32(a,v) (*(float UNL*)G(a)=(v))
#define STF64(a,v) (*(double UNL*)G(a)=(v))
#else
typedef u16 __attribute__((aligned(1),may_alias)) u16a;typedef u32 __attribute__((aligned(1),may_alias)) u32a;typedef u64 __attribute__((aligned(1),may_alias)) u64a;typedef float __attribute__((aligned(1),may_alias)) f32a;typedef double __attribute__((aligned(1),may_alias)) f64a;
#define LD8(a) (*(u8*)G(a))
#define LD16(a) (*(u16a*)G(a))
#define LD32(a) (*(u32a*)G(a))
#define LD64(a) (*(u64a*)G(a))
#define LDF32(a) (*(f32a*)G(a))
#define LDF64(a) (*(f64a*)G(a))
#define ST8(a,v) (*(u8*)G(a)=(u8)(v))
#define ST16(a,v) (*(u16a*)G(a)=(u16)(v))
#define ST32(a,v) (*(u32a*)G(a)=(u32)(v))
#define ST64(a,v) (*(u64a*)G(a)=(u64)(v))
#define STF32(a,v) (*(f32a*)G(a)=(v))
#define STF64(a,v) (*(f64a*)G(a)=(v))
#endif
// the precision of the x87 unit concerns + - * / and the square root only, not sine, tangent, logarithm
#define PRT(x) (x)
#ifdef PC24
#if PC24==2
// 24 bits, but the exponent range of double, as the x87 unit keeps its large one (tiny lengths squared do not become 0, big products not infinite)
static __inline double rt_pr(double x){const double t=x*536870913.0,r=t-(t-x);return r==r?r:x;}
#define PR(x) rt_pr(x)
#else
#define PR(x) ((double)(float)(x))
#endif
#else
#define PR(x) (x)
#endif
// XF: the type of results in single precision. Real float arithmetic is the same as double arithmetic rounded to 24 bits (+ - * / square root),
// except for results outside the range of float
#if defined(PC24)&&PC24!=2
typedef float XF;
#define FR(x) ((float)(x))
#define FABY(x) fabsf(x)
#define FSQY(x) _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(x)))
#else
typedef double XF;
#define FR(x) PR(x)
#define FABY(x) fabs(x)
#define FSQY(x) PR(FSQRT(x))
#endif
#define FCMP(a,b) ((u32)((a)>(b)?0u:(a)<(b)?0x100u:(a)==(b)?0x4000u:0x4500u))
#define PAR(x) ((u32)((0x9669u>>(((u8)(x)^((u8)(x)>>4))&15))&1))
static __inline u32 FXAM(double v){u64 q;memcpy(&q,&v,8);u32 s=(q>>63)?0x200u:0,e=(u32)(q>>52)&2047;if(v!=v)return s|0x100;if(e==2047)return s|0x500;if(v==0)return s|0x4000;return s|0x400;}
double rt_ld80(const void*);void rt_st80(void*,double);double rt_rnd(double,u16);
#define LDF80(a) rt_ld80(G(a))
#define STF80(a,v) rt_st80(G(a),v)
static __inline i32 FIST32(double v,u16 cw){int r=cw&0xc00;if(r==0xc00)return _mm_cvttsd_si32(_mm_set_sd(v));if(r==0)return _mm_cvtsd_si32(_mm_set_sd(v));return _mm_cvttsd_si32(_mm_set_sd(rt_rnd(v,cw)));}
static __inline i16 FIST16(double v,u16 cw){i32 q=FIST32(v,cw);return (q<-32768||q>32767)?(i16)-32768:(i16)q;}
static __inline i64 FIST64(double v,u16 cw){double q=(cw&0xc00)==0xc00?v:rt_rnd(v,cw);return(q>=-9223372036854775808.0&&q<9223372036854775808.0)?(i64)q:(i64)0x8000000000000000ull;}
#define FRND(v,cw) rt_rnd(v,cw)
#define FSCALE(a,b) ldexp(a,(int)(b))
static __inline double FSQRT(double x){return _mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(),_mm_set_sd(x)));}
// the x87 unit takes big angles modulo a pi of 66 bits, the C library modulo the real one; below 1000 there is no visible difference
NOINL double rt_bigsin(double,int);
static __inline double FSIN(double x){return fabs(x)<1000.?sin(x):rt_bigsin(x,0);}
static __inline double FCOS(double x){return fabs(x)<1000.?cos(x):rt_bigsin(x,1);}
static __inline double FTAN(double x){return fabs(x)<1000.?tan(x):rt_bigsin(x,2);}
void rt_cpuid(u32*,u32*,u32*,u32*);u64 rt_rdtsc(void);NOINL void rt_trap(CPU*,u32,const char*);NOINL void rt_icall(CPU*,u32);NOINL void rt_middle(CPU*,u32);
#ifdef TRACE
#ifdef TRLOG
extern int tr_on;NOINL void rt_tr(CPU*,u32);
#define ENTER(a) {c->trace[c->tpos++&63]=(a);if(tr_on)rt_tr(c,a);}
#else
#define ENTER(a) c->trace[c->tpos++&63]=(a);
#endif
#else
#define ENTER(a)
#endif
#ifdef CHECK
void rt_chk(CPU*,u32 esp,u32 ret);
#define CHK(cs,ret) if(R4<cs||R4>cs+0x400)rt_chk(c,cs,ret);
#else
#define CHK(cs,ret) (void)cs;
#endif
#define RETCHK
#define TRAP(a,w) rt_trap(c,a,w)
#define TX0 0x401000u
#define TX1 0x86f000u
extern u16 fn_index[];extern FN FT[];
#ifdef MODDED
// for calls that leave the game's code: mods (slots 1 and 2) and the functions of the system (0xFFE00000 up), place = address + 0x200000. The game keeps
// its own small index: with everything in this one the program was 6 % slower (measured)
#define XN 0x3200000u
extern u32 xi[];extern FN JF[];extern GN JG[];void xi_set(u32 a,FN f,GN g);
#endif
#define ICALL(t) {const u32 tt=(t);if(tt-TX0<TX1-TX0&&fn_index[tt-TX0])FT[fn_index[tt-TX0]](c);else rt_icall(c,tt);}
#if defined MODDED&&defined DLLCODE
// code of a mod: most of its indirect calls leave the game (its own functions, the system), so the common table comes first
#define ICALLZ(t) {const u32 tt=(t),xx=tt+0x200000u;u32 ix;GN g_;if(xx<XN&&(ix=xi[xx])!=0){g_=JG[ix];if(g_)z=g_(c,R4,R1);else{c->r[4]=R4;c->r[1]=R1;JF[ix](c);z=RETV(c->r[0],c->r[4]);}}else if(tt-TX0<TX1-TX0&&(ix=fn_index[tt-TX0])!=0)z=GT[ix](c,R4,R1);else z=rt_icallz(c,R4,R1,tt);}
#else
#define ICALLZ(t) {const u32 tt=(t);u32 ix;if(tt-TX0<TX1-TX0&&(ix=fn_index[tt-TX0])!=0)z=GT[ix](c,R4,R1);else z=rt_icallz(c,R4,R1,tt);}
#endif
NOINL u64 rt_icallz(CPU*,u32,u32,u32);
jmp_buf*rt_setjmp(CPU*,u32 buf);u32 rt_setjmp_back(CPU*,u32 buf);
#define SETJMP_CALL {const u32 jb=LD32(c->r[4]+4);const u32 sp=c->r[4];if(!setjmp(*rt_setjmp(c,jb))){c->r[0]=0;}else{c=c;c->r[0]=rt_setjmp_back(c,jb);}c->r[4]=c->r[4]+4;(void)sp;}
#define DIV32(A,D,q) {const u32 dv=q;const u64 nn=((u64)D<<32)|A;if(!dv||D>=dv)rt_trap(c,0,"div");else{A=(u32)(nn/dv);D=(u32)(nn%dv);}}
#define IDIV32(A,D,q) {const i32 dv=(i32)(q);const i64 nn=(i64)(((u64)D<<32)|A);if(!dv)rt_trap(c,0,"idiv");else if((i32)D==((i32)A>>31)&&!(A==0x80000000u&&dv==-1)){const i32 na=(i32)A;A=(u32)(na/dv);D=(u32)(na%dv);}else{const i64 qq=nn/dv;A=(u32)qq;D=(u32)(nn-qq*dv);}}
#define DIV16(A,D,q) {const u32 dv=q;const u32 nn=((D&0xffff)<<16)|(A&0xffff);if(!dv)rt_trap(c,0,"div");else{A=(A&0xffff0000u)|(u16)(nn/dv);D=(D&0xffff0000u)|(u16)(nn%dv);}}
#define IDIV16(A,D,q) {const i32 dv=(i16)(q);const i32 nn=(i32)(((D&0xffff)<<16)|(A&0xffff));if(!dv)rt_trap(c,0,"div");else{A=(A&0xffff0000u)|(u16)(nn/dv);D=(D&0xffff0000u)|(u16)(nn%dv);}}
#define DIV8(A,q) {const u32 dv=q;const u32 nn=A&0xffff;if(!dv)rt_trap(c,0,"div");else A=(A&0xffff0000u)|(u8)(nn/dv)|((nn%dv&0xff)<<8);}
#define IDIV8(A,q) {const i32 dv=(i8)(q);const i32 nn=(i16)A;if(!dv)rt_trap(c,0,"div");else A=(A&0xffff0000u)|(u8)(nn/dv)|((u32)(u8)(nn%dv)<<8);}
#ifdef _MSC_VER
#define BSWAP(x) _byteswap_ulong(x)
static __inline u32 BSF(u32 x){unsigned long r;_BitScanForward(&r,x);return r;}
static __inline u32 BSR(u32 x){unsigned long r;_BitScanReverse(&r,x);return r;}
#define XCHG32(a,v) ((u32)_InterlockedExchange((long*)G(a),(long)(v)))
#define XCHG16(a,v) ((u16)_InterlockedExchange16((short*)G(a),(short)(v)))
#define XCHG8(a,v) ((u8)_InterlockedExchange8((char*)G(a),(char)(v)))
#define CMPXCHG32(a,o,n) ((u32)_InterlockedCompareExchange((long*)G(a),(long)(n),(long)(o)))
#define XADD32(a,v) ((u32)_InterlockedExchangeAdd((long*)G(a),(long)(v)))
#else
#define BSWAP(x) __builtin_bswap32(x)
#define BSF(x) ((u32)__builtin_ctz(x))
#define BSR(x) ((u32)(31-__builtin_clz(x)))
#define XCHG32(a,v) __atomic_exchange_n((u32*)G(a),(u32)(v),5)
#define XCHG16(a,v) __atomic_exchange_n((u16*)G(a),(u16)(v),5)
#define XCHG8(a,v) __atomic_exchange_n((u8*)G(a),(u8)(v),5)
static __inline u32 CX32(u32*p,u32 o,u32 n){__atomic_compare_exchange_n(p,&o,n,0,5,5);return o;}
#define CMPXCHG32(a,o,n) CX32((u32*)G(a),o,n)
#define XADD32(a,v) __atomic_fetch_add((u32*)G(a),(u32)(v),5)
#endif
#define DFV 0
#define MOVS(b,d) {ST##b(R7,LD##b(R6));R6+=(d)?0u-b/8:b/8;R7+=(d)?0u-b/8:b/8;}
#define STOS(b,d) {ST##b(R7,R0);R7+=(d)?0u-b/8:b/8;}
#define REP_MOVS(b,d) {if(!(d)){const u32 nb=R1*(b/8);if(nb<=64||(R7-R6)<nb){while(R1){ST##b(R7,LD##b(R6));R6+=b/8;R7+=b/8;R1--;}}else{rt_copy(G(R7),G(R6),nb);R6+=nb;R7+=nb;R1=0;}}else while(R1){ST##b(R7,LD##b(R6));R6-=b/8;R7-=b/8;R1--;}}
// rotate through carry: value and carry as one number of b+1 bits, the new carry is bit b
static __inline u64 rt_rcl(u32 v,u32 n,u32 cf,u32 b){const u64 m=((u64)1<<(b+1))-1;u64 w=((u64)(cf!=0)<<b)|v;n%=b+1;return n?((w<<n)|(w>>(b+1-n)))&m:w;}
static __inline u64 rt_rcr(u32 v,u32 n,u32 cf,u32 b){n%=b+1;return rt_rcl(v,b+1-n,cf,b);}
// not inline: for a constant address the compiler writes aligned stores (movaps) although nothing is known about it (seen with MSVC, 1609d04)
NOINL void rt_fill(void*,int,size_t);NOINL void rt_copy(void*,const void*,size_t);
#define REP_STOS(b,d) {if(!(d)&&b==8&&R1>16||(!(d)&&R1>16&&R0==0)){rt_fill(G(R7),(u8)R0,(size_t)R1*(b/8));R7+=R1*(b/8);R1=0;}else while(R1){ST##b(R7,R0);R7+=(d)?0u-b/8:b/8;R1--;}}
#define FLG_(b,x,y) {const u##b fx=x,fy=y,fr=(u##b)(fx-fy);cf=fx<fy;zf=fx==fy;sf=fr>>(b-1);of=((fx^fy)&(fx^fr))>>(b-1)&1;pf=PAR(fr);}
#define REP_SCAS(b,d,z) {if(R1){u32 sv;do{sv=LD##b(R7);R7+=(d)?0u-b/8:b/8;R1--;}while(R1&&((((u##b)R0)==(u##b)sv)==z));SCF(b,(u##b)R0,(u##b)sv)}}
#define REP_CMPS(b,d,z) {if(R1){u32 sv,sw_;do{sw_=LD##b(R6);sv=LD##b(R7);R6+=(d)?0u-b/8:b/8;R7+=(d)?0u-b/8:b/8;R1--;}while(R1&&((sw_==sv)==z));SCF(b,(u##b)sw_,(u##b)sv)}}
#define SCF(b,x,y) FLG_(b,x,y)
// SSE
#define V_LD(a) _mm_loadu_ps((float*)G(a))
#define V_ST(a,v) _mm_storeu_ps((float*)G(a),v)
#define V_LDSS(a) _mm_load_ss((float*)G(a))
#define V_STSS(a,v) _mm_store_ss((float*)G(a),v)
#define V_MOVSS _mm_move_ss
#define V_MOVLHPS _mm_movelh_ps
#define V_MOVHLPS _mm_movehl_ps
#define V_LDL(x,a) _mm_loadl_pi(x,(__m64*)G(a))
#define V_LDH(x,a) _mm_loadh_pi(x,(__m64*)G(a))
#define V_STL(a,x) _mm_storel_pi((__m64*)G(a),x)
#define V_STH(a,x) _mm_storeh_pi((__m64*)G(a),x)
#define V_ZERO _mm_setzero_ps
#define V_ADD _mm_add_ps
#define V_SUB _mm_sub_ps
#define V_MUL _mm_mul_ps
#define V_DIV _mm_div_ps
#define V_MIN _mm_min_ps
#define V_MAX _mm_max_ps
#define V_AND _mm_and_ps
#define V_ANDN _mm_andnot_ps
#define V_OR _mm_or_ps
#define V_XOR _mm_xor_ps
#define V_SQRT(x,y) _mm_sqrt_ps(y)
#define V_RSQRT(x,y) _mm_rsqrt_ps(y)
#define V_RCP(x,y) _mm_rcp_ps(y)
#define V_ADDSS _mm_add_ss
#define V_SUBSS _mm_sub_ss
#define V_MULSS _mm_mul_ss
#define V_DIVSS _mm_div_ss
#define V_MINSS _mm_min_ss
#define V_MAXSS _mm_max_ss
#define V_SQRTSS(x,y) _mm_move_ss(x,_mm_sqrt_ss(y))
#define V_RSQRTSS(x,y) _mm_move_ss(x,_mm_rsqrt_ss(y))
#define V_RCPSS(x,y) _mm_move_ss(x,_mm_rcp_ss(y))
#define V_SHUF(a,b,i) _mm_shuffle_ps(a,b,i)
#define V_UNPL _mm_unpacklo_ps
#define V_UNPH _mm_unpackhi_ps
#define V_GET(x) _mm_cvtss_f32(x)
#define V_CVTSI(x,v) _mm_cvtsi32_ss(x,(i32)(v))
#define CVTT(f) ((u32)_mm_cvttss_si32(_mm_set_ss(f)))
#define CVTN(f) ((u32)_mm_cvtss_si32(_mm_set_ss(f)))
#define V_MASK(x) ((u32)_mm_movemask_ps(x))
static __inline V V_CMP(V a,V b,int k){switch(k){case 0:return _mm_cmpeq_ps(a,b);case 1:return _mm_cmplt_ps(a,b);case 2:return _mm_cmple_ps(a,b);case 3:return _mm_cmpunord_ps(a,b);case 4:return _mm_cmpneq_ps(a,b);case 5:return _mm_cmpnlt_ps(a,b);case 6:return _mm_cmpnle_ps(a,b);default:return _mm_cmpord_ps(a,b);}}
static __inline V V_CMPSS(V a,V b,int k){return _mm_move_ss(a,V_CMP(a,b,k));}
// SSE2 as the translation of a DLL uses it: all registers are kept as __m128
#define P(x) _mm_castps_pd(x)
#define FP(x) _mm_castpd_ps(x)
#define I(x) _mm_castps_si128(x)
#define FI(x) _mm_castsi128_ps(x)
void rt_goto(CPU*,u32 to);// a hook in assembler goes back into the game (push address; ret)
