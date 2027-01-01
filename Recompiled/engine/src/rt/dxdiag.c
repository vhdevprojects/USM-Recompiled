// The question of the game for the DirectX version (CoCreateInstance of IDxDiagProvider): small guest objects that answer 9.0c.
#include "sys.h"
static u32 prov,cont;
N(dxd_qi){ST32(A(2),0);RET(0x80004002,3)} N(dxd_ref)RET(1,1) N(dxd_init)RET(0,2)
N(dxd_root){ST32(A(1),cont);RET(0,2)} N(dxd_child){ST32(A(2),cont);RET(0,3)} N(dxd_none)RET(0x80004001,3)
// property names are UTF-16: ...Major, ...Minor, ...Letter
N(dxd_prop){const u16*n=(const u16*)GP(A(1));char t[80];int k=0;while(n[k]&&k<79){t[k]=(char)n[k];k++;}t[k]=0;u32 v=A(2);if(strstr(t,"Major")||strstr(t,"Minor")){ST16(v,19);ST32(v+8,strstr(t,"Major")?9:0);RET(0,3)}
 if(strstr(t,"Letter")){u32 b=sys_malloc(16,16);ST32(b,2);ST16(b+4,'c');ST16(b+6,0);ST16(v,8);ST32(v+8,b+4);RET(0,3)}RET(0x80070057,3)}
u32 dxdiag_provider(void){if(!prov){static const FN p[]={i_dxd_qi,i_dxd_ref,i_dxd_ref,i_dxd_init,i_dxd_root};static const FN q[]={i_dxd_qi,i_dxd_ref,i_dxd_ref,i_dxd_none,i_dxd_none,i_dxd_child,i_dxd_none,i_dxd_none,i_dxd_prop};u32 a=sys_malloc(20,16),b=sys_malloc(36,16);for(int i=0;i<5;i++)ST32(a+4*i,sys_code(p[i],"IDxDiagProvider"));for(int i=0;i<9;i++)ST32(b+4*i,sys_code(q[i],"IDxDiagContainer"));cont=sys_malloc(8,16);ST32(cont,b);prov=sys_malloc(8,16);ST32(prov,a);}return prov;}
N(CoCreateInstance_dx){const u32*id=(const u32*)GP(A(0));u32 want[4];memcpy(want,GP(0x8c0acc),16);if(!memcmp(id,want,16)){ST32(A(4),dxdiag_provider());RET(0,5)}say("CoCreateInstance: no such object here");ST32(A(4),0);RET(0x80040154,5)}
N(SysStringLen)RET(A(0)?LD32(A(0)-4)/2:0,1) N(VariantClear){if(LD16(A(0))==8)sys_free(LD32(A(0)+8)-4);ST16(A(0),0);RET(0,1)}
