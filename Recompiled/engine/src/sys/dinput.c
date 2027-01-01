// DirectInput 8: keyboard, mouse and controllers as guest COM objects, fed by user.c
#include "plat.h"
#include <stdio.h>
void sys_keyboard(u8*o);void sys_mouse(int*x,int*y,int*z,int*b);int sys_focus(void);
#define D(x) static void d_##x(CPU*c)
#define NOTIMPL 0x80004001u
static u32 vd,vi;// object: table, count, kind (1 keyboard, 2 mouse, 3.. controller), range low, high
D(QI){if(A(2))ST32(A(2),0);RET(0x80004002u,3)} D(AddRef){u32 p=A(0),n=LD32(p+4)+1;ST32(p+4,n);RET(n,1)} D(Release){u32 p=A(0),n=LD32(p+4)-1;ST32(p+4,n);if(!n)sys_free(p);RET(n,1)}
D(ok1)RET(0,1) D(ok2)RET(0,2) D(ok3)RET(0,3) D(no2)RET(NOTIMPL,2) D(no3)RET(NOTIMPL,3) D(no4)RET(NOTIMPL,4) D(no5)RET(NOTIMPL,5) D(no6)RET(NOTIMPL,6)
D(Caps){u32 p=A(0),o=A(1),k=LD32(p+8);memset(GP(o+4),0,LD32(o)-4);ST32(o+4,1);ST32(o+8,k==1?0x13:k==2?0x12:0x215);ST32(o+12,k>2?6:k==2?3:0);ST32(o+16,k>2?12:k==2?5:256);ST32(o+20,k>2);RET(0,2)}
D(SetProp){u32 p=A(0),h=A(2);if(A(1)==4){ST32(p+12,LD32(h+16));ST32(p+16,LD32(h+20));}RET(0,3)}
static i32 ax(u32 p,int v){double lo=(i32)LD32(p+12),hi=(i32)LD32(p+16);return(i32)(lo+(hi-lo)*((v+32768)/65535.0));}
D(State){u32 p=A(0),n=A(1),o=A(2),k=LD32(p+8);u8*b=GP(o);if(k==1){u8 t[256];sys_keyboard(t);memcpy(b,t,n<256?n:256);RET(0,3)}if(k==2){memset(b,0,n);int x,y,z,m;sys_mouse(&x,&y,&z,&m);ST32(o,x);ST32(o+4,y);ST32(o+8,z);for(int i=0;i<5&&12+(u32)i<n;i++)b[12+i]=m>>i&1?0x80:0;RET(0,3)}
 SYSPAD s;memset(b,0,n);if(!sys_pad((int)k-3,&s))RET(0x8007001Eu,3)ST32(o,ax(p,s.lx));ST32(o+4,ax(p,-1-s.ly));ST32(o+8,ax(p,(s.lt-s.rt)*128));ST32(o+12,ax(p,s.rx));ST32(o+16,ax(p,-1-s.ry));ST32(o+20,ax(p,0));int u=s.buttons&1,d=s.buttons&2,l=s.buttons&4,r=s.buttons&8,v=u?(r?4500:l?31500:0):d?(r?13500:l?22500:18000):r?9000:l?27000:-1;ST32(o+32,v);for(int i=1;i<4;i++)ST32(o+32+4*i,-1);static const u8 bt[10]={12,13,14,15,8,9,5,4,6,7};for(int i=0;i<10;i++)b[48+i]=s.buttons>>bt[i]&1?0x80:0;RET(0,3)}
D(Data){if(A(3))ST32(A(3),0);RET(0,5)}
static void inst(u32 o,u32 k){u32 n=LD32(o);memset(GP(o+4),0,n-4);ST32(o+4,k<3?0x6F1D2B60u+(k==1):0x55534D00u+k);ST32(o+8,0x11CFD5A0u);ST32(o+12,0x4544C7BFu);ST32(o+16,0x00005453u);ST32(o+20,k<3?0x6F1D2B60u+(k==1):0x55534D00u);ST32(o+36,k==1?0x13:k==2?0x12:0x215);snprintf(S_(o+40),260,"%s",k==1?"Keyboard":k==2?"Mouse":"Controller");if(n>=560)snprintf(S_(o+300),260,"%s",S_(o+40));}
D(Info){inst(A(1),LD32(A(0)+8));RET(0,2)}
D(Create){u32 g=A(1),k=LD32(g);k=k==0x6F1D2B61u?1:k==0x6F1D2B60u?2:(k&0xffffff00u)==0x55534D00u?k&255:0;if(!k){ST32(A(2),0);RET(0x80040154u,4)}u32 p=sys_calloc(32,16);ST32(p,vd);ST32(p+4,1);ST32(p+8,k);ST32(p+12,0);ST32(p+16,65535);ST32(A(2),p);say("DirectInput device: %s",k==1?"keyboard":k==2?"mouse":"controller");RET(0,4)}
D(Enum){u32 cl=A(1),cb=A(2),u=A(3);if(cl==4||cl==0)for(int i=0;i<4;i++){SYSPAD s;if(!sys_pad(i,&s))continue;u32 o=sys_calloc(580,16);ST32(o,580);inst(o,3+i);u32 v[2]={o,u};u32 r=sys_call(c,cb,2,v,0,0);sys_free(o);if(!r)break;}RET(0,5)}
void i_DirectInput8Create(CPU*c){if(!vd){static const FN f[32]={d_QI,d_AddRef,d_Release,d_Caps,d_no4,d_no3,d_SetProp,d_ok1,d_ok1,d_State,d_Data,d_ok2,d_ok2,d_ok3,d_no4,d_Info,d_no3,d_no4,d_no5,d_no4,d_no3,d_no2,d_no2,d_no4,d_no2,d_ok1,d_no5,d_no5,d_no5,d_no4,d_no4,d_no2};static const FN g[11]={d_QI,d_AddRef,d_Release,d_Create,d_Enum,d_ok2,d_no3,d_ok3,d_no4,d_no6,d_no5};vd=sys_com("IDirectInputDevice8",f,0,32);vi=sys_com("IDirectInput8",g,0,11);}
 u32 p=sys_calloc(32,16);ST32(p,vi);ST32(p+4,1);ST32(A(3),p);say("DirectInput8Create -> 0");RET(0,5)}
