// Direct3D 9 for the translated game: guest COM objects (32 bit, vtable of host codes) that lead to the real objects.
// Uses only d3d9.h and sys.h, so the same file works with the d3d9.dll of Windows and with DXVK native.
// Locked memory: drivers give addresses above 4 GB, so the game writes into a buffer below 4 GB that is copied at Unlock.
#define COBJMACROS
#define INITGUID
#include "rt.h"
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <d3d9.h>
#include "sys.h"
#include "guest_d3d9.h"
FN native_wrap(const char*n,FN f);IDirect3D9*d3d_create(void);void*d3d_proc(const char*n);
typedef struct{u32 vt,type;u64 host;u32 len,usage,pool,shadow;u32 nl,filled;struct{u32 off,n,fl,mem;}l[4];u32 pn,po,pf,ulo,uhi,isz;}GO;static void unbind(GO*q);// guest object
D3DSTAT d3d_stat;static IDirect3DDevice9*dev;void*d3d_device(void){return dev;}
#define D3D_SEE(n,r) if(FAILED(r))d3d_fail(n,r);
static void d3d_fail(const char*n,u32 r){static int k;if(k++<60)say("D3D %s -> %08x",n,r);}
#include "d3d9_gen.inc"
// ---- what is set already is not handed to Direct3D again. An entry holds if its number is that of the moment: SG values, OG objects (a freed object's address
// may come back for another one). Unknown after CreateDevice, Reset, state blocks and Draw..UP. While a state block is recorded everything goes through.
static volatile u32 SG=1,OG=1;static int rec,nofilt;/* D3DNOFILTER=1: everything goes through */typedef struct{u32 v,g;}SE;static SE Srs[256],Sss[21][16],Sts[8][36],Stx[21],Svs,Sps,Svd,Sib;static struct{u32 v,o,s,g;}Svb[16];
static u32 Cv[256][4],Cp[224][4],Gv[256],Gp[224];static void forget(void){SG++;OG++;}
#ifdef D3DCOUNT
static u64 nc[12],nr[12],nok,nbad;static const char*const NC[]={"RenderState","SamplerState","StageState","Texture","VertexShader","PixelShader","Declaration","Indices","Stream","VS constants","PS constants","draws"};
static u64 nth;void d3d_counts(void){for(int i=0;i<12;i++)say("calls %s: %llu, repeated %llu",NC[i],nc[i],nr[i]);say("FILTER: %llu dropped calls asked, %llu right, %llu wrong",nok+nbad,nok,nbad);say("calls from another thread than the first: %llu, forgotten %u values %u objects",nth,SG,OG);}
static DWORD tid0;
#define CT(i) {nc[i]++;DWORD t_=GetCurrentThreadId();if(!tid0)tid0=t_;else if(tid0!=t_)nth++;}
#define CR(i) nr[i]++;verify(c,i);
// is what the filter drops really set in the device? asked for every dropped call
static void vbad(int i,u32 a,u32 b){if(nbad++<40)say("FILTER WRONG %s %x %x",NC[i],a,b);}
static void verify(CPU*c,int i){IDirect3DDevice9*o=(IDirect3DDevice9*)d3d_host(A(0));DWORD v=0;IUnknown*p=0;HRESULT r=0;int ok=1;static float q[1024];
 switch(i){case 0:r=IDirect3DDevice9_GetRenderState(o,(D3DRENDERSTATETYPE)A(1),&v);ok=v==A(2);break;case 1:r=IDirect3DDevice9_GetSamplerState(o,A(1),(D3DSAMPLERSTATETYPE)A(2),&v);ok=v==A(3);break;
 case 2:r=IDirect3DDevice9_GetTextureStageState(o,A(1),(D3DTEXTURESTAGESTATETYPE)A(2),&v);ok=v==A(3);break;case 3:r=IDirect3DDevice9_GetTexture(o,A(1),(IDirect3DBaseTexture9**)&p);ok=(void*)p==d3d_host(A(2));break;
 case 4:r=IDirect3DDevice9_GetVertexShader(o,(IDirect3DVertexShader9**)&p);ok=(void*)p==d3d_host(A(1));break;case 5:r=IDirect3DDevice9_GetPixelShader(o,(IDirect3DPixelShader9**)&p);ok=(void*)p==d3d_host(A(1));break;
 case 6:r=IDirect3DDevice9_GetVertexDeclaration(o,(IDirect3DVertexDeclaration9**)&p);ok=(void*)p==d3d_host(A(1));break;case 7:r=IDirect3DDevice9_GetIndices(o,(IDirect3DIndexBuffer9**)&p);ok=(void*)p==d3d_host(A(1));break;
 case 8:{UINT a=0,b=0;r=IDirect3DDevice9_GetStreamSource(o,A(1),(IDirect3DVertexBuffer9**)&p,&a,&b);ok=(void*)p==d3d_host(A(2))&&(!A(2)||a==A(3)&&b==A(4));break;}
 case 9:r=IDirect3DDevice9_GetVertexShaderConstantF(o,A(1),q,A(3));ok=!memcmp(q,GP(A(2)),16*A(3));break;case 10:r=IDirect3DDevice9_GetPixelShaderConstantF(o,A(1),q,A(3));ok=!memcmp(q,GP(A(2)),16*A(3));break;}
 if(p)IUnknown_Release(p);if(FAILED(r)){static int k;if(k++<5)say("FILTER: %s cannot be asked, %x",NC[i],r);return;}if(ok)nok++;else vbad(i,A(1),A(2));}
#else
#define CT(i)
#define CR(i)
#endif
#define KEEP(i,e,val,G,k) CT(i)const u32 g_=G;SE*e_=&(e);if(!rec&&e_->g==g_&&e_->v==(val)){CR(i)RET(0,k)}
#define KEPT(r,val) if(!(r)&&!rec){e_->v=(val);e_->g=g_;}
#define DEV_ IDirect3DDevice9*o=(IDirect3DDevice9*)d3d_host(A(0));
// render states that make drivers do something even with the same value (POINTSIZE, ADAPTIVETESS_X/Y) always go through
static void d_Device_SetRenderState(CPU*c){const u32 n=A(1),v=A(2);static SE no;const int k=n<256&&n!=154&&n!=180&&n!=181;KEEP(0,*(k?&Srs[n]:&no),v,k?SG:~0u,3)DEV_ u32 r=IDirect3DDevice9_SetRenderState(o,(D3DRENDERSTATETYPE)n,v);D3D_SEE("Device.SetRenderState",r)if(k){KEPT(r,v)}RET(r,3)}
static void d_Device_SetSamplerState(CPU*c){const u32 s=A(1),t=A(2),v=A(3),i=s<16?s:s>=256&&s<=260?s-240:99;static SE no;const int k=i<21&&t<16;KEEP(1,*(k?&Sss[i][t]:&no),v,k?SG:~0u,4)DEV_ u32 r=IDirect3DDevice9_SetSamplerState(o,s,(D3DSAMPLERSTATETYPE)t,v);D3D_SEE("Device.SetSamplerState",r)if(k){KEPT(r,v)}RET(r,4)}
static void d_Device_SetTextureStageState(CPU*c){const u32 s=A(1),t=A(2),v=A(3);static SE no;const int k=s<8&&t<36;KEEP(2,*(k?&Sts[s][t]:&no),v,k?SG:~0u,4)DEV_ u32 r=IDirect3DDevice9_SetTextureStageState(o,s,(D3DTEXTURESTAGESTATETYPE)t,v);D3D_SEE("Device.SetTextureStageState",r)if(k){KEPT(r,v)}RET(r,4)}
static u32 alive(u32 v);static void d_Device_SetTexture(CPU*c){const u32 s=A(1),v=alive(A(2)),i=s<16?s:s>=256&&s<=260?s-240:99;static SE no;const int k=i<21;KEEP(3,*(k?&Stx[i]:&no),v,k?OG:~0u,3)DEV_ u32 r=IDirect3DDevice9_SetTexture(o,s,(IDirect3DBaseTexture9*)d3d_host(v));D3D_SEE("Device.SetTexture",r)if(k){KEPT(r,v)}RET(r,3)}
static void d_Device_SetVertexShader(CPU*c){const u32 v=A(1);KEEP(4,Svs,v,OG,2)DEV_ u32 r=IDirect3DDevice9_SetVertexShader(o,(IDirect3DVertexShader9*)d3d_host(v));D3D_SEE("Device.SetVertexShader",r)KEPT(r,v)RET(r,2)}
static void d_Device_SetPixelShader(CPU*c){const u32 v=A(1);KEEP(5,Sps,v,OG,2)DEV_ u32 r=IDirect3DDevice9_SetPixelShader(o,(IDirect3DPixelShader9*)d3d_host(v));D3D_SEE("Device.SetPixelShader",r)KEPT(r,v)RET(r,2)}
static void d_Device_SetVertexDeclaration(CPU*c){const u32 v=A(1);KEEP(6,Svd,v,OG,2)DEV_ u32 r=IDirect3DDevice9_SetVertexDeclaration(o,(IDirect3DVertexDeclaration9*)d3d_host(v));D3D_SEE("Device.SetVertexDeclaration",r)KEPT(r,v)RET(r,2)}
static void d_Device_SetFVF(CPU*c){Svd.g=0;DEV_ u32 r=IDirect3DDevice9_SetFVF(o,A(1));D3D_SEE("Device.SetFVF",r)RET(r,2)}
static int cknown(u32(*C)[4],u32*G,u32 a,const u32*p,u32 n,u32 g){for(u32 i=0;i<n;i++)if(G[a+i]!=g||memcmp(C[a+i],p+4*i,16))return 0;return 1;}
static void ckeep(u32(*C)[4],u32*G,u32 a,const u32*p,u32 n,u32 g){memcpy(C[a],p,16*n);for(u32 i=0;i<n;i++)G[a+i]=g;}
static void d_Device_SetVertexShaderConstantF(CPU*c){const u32 a=A(1),n=A(3),g=SG;const u32*p=(const u32*)GP(A(2));const int k=!rec&&A(2)&&a<256&&n<=256-a;CT(9)if(k&&cknown(Cv,Gv,a,p,n,g)){CR(9)RET(0,4)}DEV_ u32 r=IDirect3DDevice9_SetVertexShaderConstantF(o,a,(const float*)p,n);D3D_SEE("Device.SetVertexShaderConstantF",r)if(k&&!r)ckeep(Cv,Gv,a,p,n,g);RET(r,4)}
static void d_Device_SetPixelShaderConstantF(CPU*c){const u32 a=A(1),n=A(3),g=SG;const u32*p=(const u32*)GP(A(2));const int k=!rec&&A(2)&&a<224&&n<=224-a;CT(10)if(k&&cknown(Cp,Gp,a,p,n,g)){CR(10)RET(0,4)}DEV_ u32 r=IDirect3DDevice9_SetPixelShaderConstantF(o,a,(const float*)p,n);D3D_SEE("Device.SetPixelShaderConstantF",r)if(k&&!r)ckeep(Cp,Gp,a,p,n,g);RET(r,4)}
static void d_Device_BeginStateBlock(CPU*c){rec=1;forget();real_BeginStateBlock(c);}static void d_Device_EndStateBlock(CPU*c){real_EndStateBlock(c);rec=nofilt;forget();}
static void d_Device_DrawPrimitiveUP(CPU*c){CT(11)Svb[0].g=0;real_DrawPrimitiveUP(c);}static void d_Device_DrawIndexedPrimitiveUP(CPU*c){CT(11)Svb[0].g=0;Sib.g=0;real_DrawIndexedPrimitiveUP(c);}
// ---- map real object -> guest object
static CRITICAL_SECTION cs;static u32*map,mapn,mapc;static u32 vtg[T_COUNT];
static u32 hsh(void*p,int t){u64 x=((u64)(uintptr_t)p>>3)*0x9E3779B97F4A7C15ull+t*0x9E3779B1u;return(u32)(x>>32);}
static void put(u32 g){GO*o=(GO*)GP(g);u32 i=hsh((void*)(uintptr_t)o->host,o->type);while(map[i&=mapn-1]>1)i++;map[i]=g;}
static void grow(void){u32*m=map,n=mapn;mapn=n?n*2:4096;map=(u32*)calloc(mapn,4);mapc=0;for(u32 i=0;i<n;i++)if(m[i]>1){put(m[i]);mapc++;}free(m);}
static u32 find(void*h,int t,int del){u32 i=hsh(h,t);for(;;i++){i&=mapn-1;u32 g=map[i];if(!g)return 0;if(g>1){GO*o=(GO*)GP(g);if(o->host==(u64)(uintptr_t)h&&o->type==t){if(del)map[i]=1;return g;}}}}
static u32 alive(u32 v){if(!v)return 0;const GO*q=(GO*)GP(v);if(q->host&&(q->vt==vtg[T_Texture]&&q->type==T_Texture||q->vt==vtg[T_CubeTexture]&&q->type==T_CubeTexture||q->vt==vtg[T_VolumeTexture]&&q->type==T_VolumeTexture))return v;static int n;if(n++<20){say("D3D: a texture that is gone already is drawn, left out (%x)",v);}return 0;}
void*d3d_host(u32 g){return g?(void*)(uintptr_t)((GO*)GP(g))->host:0;}
u32 d3d_guest(void*h,int t){if(!h)return 0;if(t<0){D3DRESOURCETYPE r=IDirect3DBaseTexture9_GetType((IDirect3DBaseTexture9*)h);t=r==D3DRTYPE_VOLUMETEXTURE?T_VolumeTexture:r==D3DRTYPE_CUBETEXTURE?T_CubeTexture:T_Texture;}
 EnterCriticalSection(&cs);u32 g=find(h,t,0);if(!g){if(mapc*2>=mapn)grow();g=sys_malloc(sizeof(GO),16);GO*o=(GO*)GP(g);memset(o,0,sizeof*o);o->vt=vtg[t];o->type=t;o->host=(u64)(uintptr_t)h;put(g);mapc++;d3d_stat.objects++;
  if(t==T_VertexBuffer){D3DVERTEXBUFFER_DESC d;IDirect3DVertexBuffer9_GetDesc((IDirect3DVertexBuffer9*)h,&d);o->len=d.Size;o->usage=d.Usage;o->pool=d.Pool;}
  if(t==T_IndexBuffer){D3DINDEXBUFFER_DESC d;IDirect3DIndexBuffer9_GetDesc((IDirect3DIndexBuffer9*)h,&d);o->len=d.Size;o->usage=d.Usage;o->pool=d.Pool;o->isz=d.Format==D3DFMT_INDEX32?4:2;}}
 LeaveCriticalSection(&cs);return g;}
static void d_AddRef(CPU*c){IUnknown*o=(IUnknown*)d3d_host(A(0));u32 r=IUnknown_AddRef(o);RET(r,1)}
static void d_Release(CPU*c){u32 g=A(0);GO*q=(GO*)GP(g);IUnknown*o=(IUnknown*)(uintptr_t)q->host;int t=q->type;u32 r;
 EnterCriticalSection(&cs);r=IUnknown_Release(o);if(!r){find(o,t,1);OG++;unbind(q);if(q->shadow)sys_free(q->shadow);q->host=0;sys_free(g);d3d_stat.objects--;if((void*)o==(void*)dev){dev=0;say("D3D device released");}}LeaveCriticalSection(&cs);RET(r,1)}
static int same(const GUID*a,const GUID*b){return!memcmp(a,b,16);}
static void d_QueryInterface(CPU*c){GO*q=(GO*)GP(A(0));IUnknown*o=(IUnknown*)(uintptr_t)q->host;const GUID*id=(const GUID*)GP(A(1));void*x=0;u32 r=IUnknown_QueryInterface(o,id,&x);u32 g=0;if(!r&&x){int t=0;if(same(id,&IID_IUnknown)||same(id,&IID_IDirect3DResource9)||same(id,&IID_IDirect3DBaseTexture9)||same(id,VTS[q->type].id))t=q->type;else for(int i=1;i<T_COUNT;i++)if(same(id,VTS[i].id))t=i;
  if(t)g=x==(void*)o&&t==q->type?A(0):d3d_guest(x,t);else{IUnknown_Release((IUnknown*)x);r=0x80004002;}}ST32(A(2),g);RET(r,3)}
// ---- buffers. A dynamic buffer keeps a copy below 4 GB, the real buffer is only locked at Unlock.
static u32 uret,lret;static u32 unlockb(GO*q);static u32 lockb(GO*q,u32 off,u32 n,u32 fl,u32*out){if(!n)n=q->len-off;if(q->nl>=4){/* locked again and again without Unlock: Direct3D allows that */static int q_;if(q_++<5)say("D3D: %s buffer of %u bytes, usage %x, locked %u times without Unlock (last %u+%u, flags %x, caller %x)",q->type==T_VertexBuffer?"vertex":"index",q->len,q->usage,q->nl,off,n,fl,lret);
  if(q->usage&D3DUSAGE_DYNAMIC){while(q->nl)unlockb(q);/* what was written so far goes over; the memory of a dynamic buffer stays valid */}
  else{for(int i=q->nl-1;i>=0;i--)if(q->l[i].off<=off&&q->l[i].off+q->l[i].n>=off+n){*out=q->l[i].mem+(off-q->l[i].off);return 0;}return D3DERR_INVALIDCALL;}}
 u32 m;int k=q->nl;
 if(q->usage&D3DUSAGE_DYNAMIC){if(!q->shadow)q->shadow=sys_malloc(q->len+16,16);m=q->shadow+off;q->l[k].mem=0;}
 else{void*p=0;u32 r=q->type==T_VertexBuffer?IDirect3DVertexBuffer9_Lock((IDirect3DVertexBuffer9*)(uintptr_t)q->host,off,n,&p,fl):IDirect3DIndexBuffer9_Lock((IDirect3DIndexBuffer9*)(uintptr_t)q->host,off,n,&p,fl);if(FAILED(r)){d3d_fail("Lock",r);return r;}
  m=sys_malloc(n+16,16);q->l[k].mem=m;if(q->filled){memcpy(GP(m),p,n);d3d_stat.copied_in+=n;}*(void**)GP(m+((n+7)&~7))=p;}
 if(!m)return E_OUTOFMEMORY;q->l[k].off=off;q->l[k].n=n;q->l[k].fl=fl;q->nl++;*out=m;return 0;}
// Large locks of dynamic buffers: the game locks its whole ring buffer (1 MB) and writes a part of it. What was locked waits (pn bytes from po on) and
// each draw brings over what it reads, in one piece [ulo,uhi). The first real lock has the flags of the game, the others do not overwrite.
#define LAZY 32768u
static int putb(GO*q,u32 off,u32 n,u32 fl){void*p=0,*h=(void*)(uintptr_t)q->host;const int vb=q->type==T_VertexBuffer;u32 r=vb?IDirect3DVertexBuffer9_Lock((IDirect3DVertexBuffer9*)h,off,n,&p,fl):IDirect3DIndexBuffer9_Lock((IDirect3DIndexBuffer9*)h,off,n,&p,fl);if(FAILED(r)){d3d_fail("Lock at Unlock",r);return r;}
 memcpy(p,GP(q->shadow+off),n);d3d_stat.copied+=n;d3d_stat.locks++;return vb?IDirect3DVertexBuffer9_Unlock((IDirect3DVertexBuffer9*)h):IDirect3DIndexBuffer9_Unlock((IDirect3DIndexBuffer9*)h);}
static void bring(GO*q,u32 lo,u32 hi){const u32 a=q->po,e=q->po+q->pn;if(lo<a)lo=a;if(hi>e)hi=e;if(lo>=hi)return;if(q->uhi&&lo>=q->ulo&&hi<=q->uhi)return;lo&=~63u;if(lo<a)lo=a;hi=e-hi>LAZY?hi+LAZY:e;
 if(!q->uhi){putb(q,lo,hi-lo,q->pf);q->pf=D3DLOCK_NOOVERWRITE;q->ulo=lo;q->uhi=hi;return;}
 if(lo<q->ulo){putb(q,lo,q->ulo-lo,D3DLOCK_NOOVERWRITE);q->ulo=lo;}if(hi>q->uhi){putb(q,q->uhi,hi-q->uhi,D3DLOCK_NOOVERWRITE);q->uhi=hi;}}
static struct{GO*q;u32 off,st,freq;}ST_[16];static GO*IX;static u32 nst;static int d3d_check=-1;
static void unbind(GO*q){for(int i=0;i<16;i++)if(ST_[i].q==q)ST_[i].q=0;if(IX==q)IX=0;}
static void need(u32 lo,u32 cnt){for(u32 i=0;i<nst;i++){GO*q=ST_[i].q;if(!q||!q->pn)continue;if(!ST_[i].st||ST_[i].freq>1)bring(q,0,q->len);else{const u32 a=ST_[i].off+lo*ST_[i].st;bring(q,a,a+cnt*ST_[i].st);}}}
// a state block sets the buffers behind our back
static void d_StateBlock_Apply(CPU*c){IDirect3DStateBlock9*b=(IDirect3DStateBlock9*)d3d_host(A(0));u32 r=IDirect3DStateBlock9_Apply(b);forget();D3D_SEE("StateBlock.Apply",r)if(dev){for(u32 i=0;i<nst;i++){IDirect3DVertexBuffer9*v=0;UINT of=0,st=0;ST_[i].q=0;if(!FAILED(IDirect3DDevice9_GetStreamSource(dev,i,&v,&of,&st))&&v){EnterCriticalSection(&cs);u32 g=find(v,T_VertexBuffer,0);LeaveCriticalSection(&cs);ST_[i].q=g?(GO*)GP(g):0;ST_[i].off=of;ST_[i].st=st;IDirect3DVertexBuffer9_Release(v);}}
  IDirect3DIndexBuffer9*x=0;IX=0;if(!FAILED(IDirect3DDevice9_GetIndices(dev,&x))&&x){EnterCriticalSection(&cs);u32 g=find(x,T_IndexBuffer,0);LeaveCriticalSection(&cs);IX=g?(GO*)GP(g):0;IDirect3DIndexBuffer9_Release(x);}}RET(r,1)}
static u32 corners(u32 t,u32 n){switch(t){case 1:return n;case 2:return 2*n;case 3:return n+1;case 4:return 3*n;default:return n+2;}}
static void d_Device_SetStreamSource(CPU*c){u32 i=A(1);const u32 g_=OG;CT(8)if(!rec&&i<16&&Svb[i].g==g_&&Svb[i].v==A(2)&&Svb[i].o==A(3)&&Svb[i].s==A(4)){CR(8)RET(0,5)}DEV_ if(i<16){ST_[i].q=A(2)?(GO*)GP(A(2)):0;ST_[i].off=A(3);ST_[i].st=A(4);if(i>=nst)nst=i+1;}u32 r=IDirect3DDevice9_SetStreamSource(o,i,(IDirect3DVertexBuffer9*)d3d_host(A(2)),A(3),A(4));D3D_SEE("Device.SetStreamSource",r)if(!r&&!rec&&i<16){Svb[i].v=A(2);Svb[i].o=A(3);Svb[i].s=A(4);Svb[i].g=g_;}RET(r,5)}
static void d_Device_SetStreamSourceFreq(CPU*c){IDirect3DDevice9*o=(IDirect3DDevice9*)d3d_host(A(0));if(A(1)<16)ST_[A(1)].freq=A(2);u32 r=IDirect3DDevice9_SetStreamSourceFreq(o,A(1),A(2));D3D_SEE("Device.SetStreamSourceFreq",r)RET(r,3)}
static void d_Device_SetIndices(CPU*c){KEEP(7,Sib,A(1),OG,2)DEV_ IX=A(1)?(GO*)GP(A(1)):0;u32 r=IDirect3DDevice9_SetIndices(o,(IDirect3DIndexBuffer9*)d3d_host(A(1)));D3D_SEE("Device.SetIndices",r)KEPT(r,A(1))RET(r,2)}
static void d_Device_DrawPrimitive(CPU*c){CT(11)IDirect3DDevice9*o=(IDirect3DDevice9*)d3d_host(A(0));need(A(2),corners(A(1),A(3)));u32 r=IDirect3DDevice9_DrawPrimitive(o,(D3DPRIMITIVETYPE)A(1),A(2),A(3));D3D_SEE("Device.DrawPrimitive",r)RET(r,4)}
static void d_Device_DrawIndexedPrimitive(CPU*c){CT(11)IDirect3DDevice9*o=(IDirect3DDevice9*)d3d_host(A(0));const u32 n=corners(A(1),A(6));need(A(2)+A(3),A(4));if(IX&&IX->pn)bring(IX,A(5)*IX->isz,(A(5)+n)*IX->isz);
 if(d3d_check<0)d3d_check=getenv("D3DCHECK")!=0;if(d3d_check){/* is the range the game names true? */int p=0;for(u32 i=0;i<nst;i++)p|=ST_[i].q&&ST_[i].q->pn;if(p&&IX){static u32 ok,bad,un;void*hp=0;const u32 at=A(5)*IX->isz;IDirect3DIndexBuffer9*hb=(IDirect3DIndexBuffer9*)(uintptr_t)IX->host;const uint8_t*ip=0;
   if(IX->shadow)ip=(const uint8_t*)GP(IX->shadow+at);else if(!FAILED(IDirect3DIndexBuffer9_Lock(hb,at,n*IX->isz,&hp,D3DLOCK_READONLY)))ip=(const uint8_t*)hp;
   if(!ip){if(un++<5)say("D3DCHECK: indices cannot be read");}else{u32 lo=~0u,hi=0;for(u32 i=0;i<n;i++){u32 v=IX->isz==4?((const u32*)ip)[i]:((const uint16_t*)ip)[i];if(v<lo)lo=v;if(v>hi)hi=v;}
    if(lo<A(3)||hi>=A(3)+A(4)){if(bad++<20)say("D3DCHECK: indices %u..%u, named %u + %u",lo,hi,A(3),A(4));}else if(!(ok++%20000))say("D3DCHECK: %u draws right, %u wrong, %u unread",ok,bad,un);}
   if(hp)IDirect3DIndexBuffer9_Unlock(hb);}}
 u32 r=IDirect3DDevice9_DrawIndexedPrimitive(o,(D3DPRIMITIVETYPE)A(1),(INT)A(2),A(3),A(4),A(5),A(6));D3D_SEE("Device.DrawIndexedPrimitive",r)RET(r,7)}
static void d_Device_ProcessVertices(CPU*c){IDirect3DDevice9*o=(IDirect3DDevice9*)d3d_host(A(0));need(A(1),A(3));u32 r=IDirect3DDevice9_ProcessVertices(o,A(1),A(2),A(3),(IDirect3DVertexBuffer9*)d3d_host(A(4)),(IDirect3DVertexDeclaration9*)d3d_host(A(5)),A(6));D3D_SEE("Device.ProcessVertices",r)RET(r,7)}
static struct{u32 len,n,fl,at,usage;u64 c;}LS[200];static int nls;static void lstat(GO*q,u32 n,u32 fl,u32 at){for(int i=0;i<nls;i++)if(LS[i].len==q->len&&LS[i].n==n&&LS[i].at==at&&LS[i].fl==fl){LS[i].c++;return;}if(nls<200){LS[nls].len=q->len;LS[nls].n=n;LS[nls].fl=fl;LS[nls].at=at;LS[nls].usage=q->usage;LS[nls++].c=1;}}
void d3d_locks(void){for(int k=0;k<12;k++){int b=-1;for(int i=0;i<nls;i++)if(LS[i].c&&(b<0||LS[i].c*LS[i].n>LS[b].c*LS[b].n))b=i;if(b<0)return;say("locks: buffer of %u bytes usage %x, %u bytes locked, flags %x, unlocked at %x: %llu times, %.1f MB",LS[b].len,LS[b].usage,LS[b].n,LS[b].fl,LS[b].at,LS[b].c,LS[b].c*(double)LS[b].n/1e6);LS[b].c=0;}}
int d3d_count;static u32 unlockb(GO*q){if(!q->nl)return 0;int k=--q->nl;u32 n=q->l[k].n,off=q->l[k].off,fl=q->l[k].fl,m=q->l[k].mem,r=0;void*p=0;int vb=q->type==T_VertexBuffer;void*h=(void*)(uintptr_t)q->host;
 if(!m){if(fl&D3DLOCK_READONLY)return 0;if(d3d_count)lstat(q,n,fl,uret);if(n>=2*LAZY){if(q->pn&&(off>q->po||off+n<q->po+q->pn))bring(q,q->po,q->po+q->pn);q->pf=(fl&D3DLOCK_DISCARD)||!(q->pn&&!q->uhi)?fl:q->pf;q->pn=n;q->po=off;q->ulo=q->uhi=0;return 0;}
  if(q->pn){if(fl&D3DLOCK_DISCARD)q->pn=q->uhi=0;else if(!q->uhi&&off>=q->po&&off+n<=q->po+q->pn)return 0;/* goes over with the rest */}r=vb?IDirect3DVertexBuffer9_Lock((IDirect3DVertexBuffer9*)h,off,n,&p,fl):IDirect3DIndexBuffer9_Lock((IDirect3DIndexBuffer9*)h,off,n,&p,fl);if(FAILED(r)){d3d_fail("Lock at Unlock",r);return r;}memcpy(p,GP(q->shadow+off),n);}
 else{p=*(void**)GP(m+((n+7)&~7));if(!(fl&D3DLOCK_READONLY)){memcpy(p,GP(m),n);q->filled=1;}sys_free(m);}
 if(d3d_count)lstat(q,n,fl,uret);d3d_stat.copied+=n;d3d_stat.locks++;return vb?IDirect3DVertexBuffer9_Unlock((IDirect3DVertexBuffer9*)h):IDirect3DIndexBuffer9_Unlock((IDirect3DIndexBuffer9*)h);}
static void d_VertexBuffer_Lock(CPU*c){lret=LD32(c->r[4]);u32 p=0,r=lockb((GO*)GP(A(0)),A(1),A(2),A(4),&p);if(A(3))ST32(A(3),p);RET(r,5)}
static void d_VertexBuffer_Unlock(CPU*c){uret=LD32(c->r[4]);u32 r=unlockb((GO*)GP(A(0)));RET(r,1)}
static void d_IndexBuffer_Lock(CPU*c){d_VertexBuffer_Lock(c);}static void d_IndexBuffer_Unlock(CPU*c){d_VertexBuffer_Unlock(c);}
// ---- textures and surfaces
static int fmt(u32 f,u32*b){switch(f){case 0x31545844:*b=8;return 4;case 0x32545844:case 0x33545844:case 0x34545844:case 0x35545844:*b=16;return 4;
 case 20:*b=3;return 1;case 21:case 22:case 31:case 32:case 33:case 34:case 35:case 63:case 64:case 67:case 71:case 75:case 77:case 79:case 82:case 112:case 114:*b=4;return 1;
 case 23:case 24:case 25:case 26:case 29:case 30:case 40:case 51:case 60:case 61:case 70:case 73:case 80:case 81:case 111:*b=2;return 1;case 27:case 28:case 41:case 50:case 52:*b=1;return 1;case 36:case 110:case 113:case 115:*b=8;return 1;case 116:*b=16;return 1;}*b=0;return 1;}
typedef struct{void*o;u32 key,mem,rows,row,fl,slices,pitch,slice;u8*p;}LK;static LK lk[256];static int nlk;
static u32 lkput(void*o,u32 key,u8*p,u32 pitch,u32 slice,u32 w,u32 h,u32 d,u32 f,u32 fl,int whole,u32*mem){u32 b;int k=fmt(f,&b);u32 rows=(h+k-1)/k,row=b?(w+k-1)/k*b:pitch;if(whole||row>pitch)row=pitch;if(d>1&&!slice)slice=pitch*rows;if((f==0x31495441||f==0x32495441)&&d==1){/* ATI1, ATI2: Direct3D 9 does not know them and names a pitch for each line of pixels. The blocks follow each other without a gap (battle_damage.cpp of the mod writes them so), there is no more memory than that. Found by the DXVK agent */static u32 told;const u32 n=(w+3)/4*((h+3)/4)*(f==0x31495441?8:16);if(!told++)say("D3D: lock of %.4s %ux%u, pitch %u: %u bytes, not %u",(char*)&f,w,h,pitch,n,pitch*rows);rows=1;row=pitch=n;}u32 sz=d>1?slice*d:pitch*rows;u32 m=sys_malloc(sz+16,16);if(!m){say("D3D: no memory for a lock of %u bytes",sz);return E_OUTOFMEMORY;}
 if(!(fl&D3DLOCK_DISCARD)){for(u32 z=0;z<d;z++)for(u32 y=0;y<rows;y++)memcpy(GP(m+z*slice+y*pitch),p+z*(size_t)slice+y*(size_t)pitch,row);d3d_stat.copied_in+=sz;}
 EnterCriticalSection(&cs);int i=0;for(;i<nlk&&lk[i].o;i++);if(i==256){LeaveCriticalSection(&cs);say("D3D: too many locks");return E_FAIL;}if(i==nlk)nlk++;LK*l=&lk[i];l->o=o;l->key=key;l->mem=m;l->rows=rows;l->row=row;l->fl=fl;l->slices=d;l->pitch=pitch;l->slice=slice;l->p=p;LeaveCriticalSection(&cs);*mem=m;return 0;}
static void lkend(void*o,u32 key){EnterCriticalSection(&cs);LK l;int i;for(i=nlk-1;i>=0;i--)if(lk[i].o==o&&lk[i].key==key){l=lk[i];lk[i].o=0;while(nlk&&!lk[nlk-1].o)nlk--;break;}LeaveCriticalSection(&cs);if(i<0)return;if(!(l.fl&D3DLOCK_READONLY)){for(u32 z=0;z<l.slices;z++)for(u32 y=0;y<l.rows;y++)memcpy(l.p+z*(size_t)l.slice+y*(size_t)l.pitch,GP(l.mem+z*l.slice+y*l.pitch),l.row);d3d_stat.copied+=l.rows*l.pitch*l.slices;}sys_free(l.mem);d3d_stat.locks++;}
static u32 lockr(void*o,u32 key,D3DLOCKED_RECT*r,D3DSURFACE_DESC*d,u32 gout,RECT*q,u32 fl){u32 w=q?q->right-q->left:d->Width,h=q?q->bottom-q->top:d->Height,m=0;u32 e=lkput(o,key,(u8*)r->pBits,r->Pitch,0,w,h,1,d->Format,fl,!q,&m);ST32(gout,r->Pitch);ST32(gout+4,m);return e;}
static void d_Texture_LockRect(CPU*c){IDirect3DTexture9*o=(IDirect3DTexture9*)d3d_host(A(0));D3DLOCKED_RECT l={0};D3DSURFACE_DESC d;u32 r=IDirect3DTexture9_LockRect(o,A(1),&l,(RECT*)GP(A(3)),A(4));if(FAILED(r)){d3d_fail("Texture.LockRect",r);ST32(A(2),0);ST32(A(2)+4,0);RET(r,5)}IDirect3DTexture9_GetLevelDesc(o,A(1),&d);r=lockr(o,A(1),&l,&d,A(2),(RECT*)GP(A(3)),A(4));RET(r,5)}
static void d_Texture_UnlockRect(CPU*c){IDirect3DTexture9*o=(IDirect3DTexture9*)d3d_host(A(0));lkend(o,A(1));u32 r=IDirect3DTexture9_UnlockRect(o,A(1));RET(r,2)}
static void d_CubeTexture_LockRect(CPU*c){IDirect3DCubeTexture9*o=(IDirect3DCubeTexture9*)d3d_host(A(0));D3DLOCKED_RECT l={0};D3DSURFACE_DESC d;u32 r=IDirect3DCubeTexture9_LockRect(o,(D3DCUBEMAP_FACES)A(1),A(2),&l,(RECT*)GP(A(4)),A(5));if(FAILED(r)){d3d_fail("CubeTexture.LockRect",r);RET(r,6)}IDirect3DCubeTexture9_GetLevelDesc(o,A(2),&d);r=lockr(o,A(1)*32+A(2),&l,&d,A(3),(RECT*)GP(A(4)),A(5));RET(r,6)}
static void d_CubeTexture_UnlockRect(CPU*c){IDirect3DCubeTexture9*o=(IDirect3DCubeTexture9*)d3d_host(A(0));lkend(o,A(1)*32+A(2));u32 r=IDirect3DCubeTexture9_UnlockRect(o,(D3DCUBEMAP_FACES)A(1),A(2));RET(r,3)}
static void d_Surface_LockRect(CPU*c){IDirect3DSurface9*o=(IDirect3DSurface9*)d3d_host(A(0));D3DLOCKED_RECT l={0};D3DSURFACE_DESC d;u32 r=IDirect3DSurface9_LockRect(o,&l,(RECT*)GP(A(2)),A(3));if(FAILED(r)){d3d_fail("Surface.LockRect",r);RET(r,4)}IDirect3DSurface9_GetDesc(o,&d);r=lockr(o,0,&l,&d,A(1),(RECT*)GP(A(2)),A(3));RET(r,4)}
static void d_Surface_UnlockRect(CPU*c){IDirect3DSurface9*o=(IDirect3DSurface9*)d3d_host(A(0));lkend(o,0);u32 r=IDirect3DSurface9_UnlockRect(o);RET(r,1)}
static u32 lockv(void*o,u32 key,D3DLOCKED_BOX*l,D3DVOLUME_DESC*d,u32 g,D3DBOX*q,u32 fl){u32 w=q?q->Right-q->Left:d->Width,h=q?q->Bottom-q->Top:d->Height,z=q?q->Back-q->Front:d->Depth,m=0;u32 e=lkput(o,key,(u8*)l->pBits,l->RowPitch,l->SlicePitch,w,h,z,d->Format,fl,!q,&m);ST32(g,l->RowPitch);ST32(g+4,l->SlicePitch);ST32(g+8,m);return e;}
static void d_VolumeTexture_LockBox(CPU*c){IDirect3DVolumeTexture9*o=(IDirect3DVolumeTexture9*)d3d_host(A(0));D3DLOCKED_BOX l={0};D3DVOLUME_DESC d;u32 r=IDirect3DVolumeTexture9_LockBox(o,A(1),&l,(D3DBOX*)GP(A(3)),A(4));if(FAILED(r)){d3d_fail("VolumeTexture.LockBox",r);RET(r,5)}IDirect3DVolumeTexture9_GetLevelDesc(o,A(1),&d);r=lockv(o,A(1),&l,&d,A(2),(D3DBOX*)GP(A(3)),A(4));RET(r,5)}
static void d_VolumeTexture_UnlockBox(CPU*c){IDirect3DVolumeTexture9*o=(IDirect3DVolumeTexture9*)d3d_host(A(0));lkend(o,A(1));u32 r=IDirect3DVolumeTexture9_UnlockBox(o,A(1));RET(r,2)}
static void d_Volume_LockBox(CPU*c){IDirect3DVolume9*o=(IDirect3DVolume9*)d3d_host(A(0));D3DLOCKED_BOX l={0};D3DVOLUME_DESC d;u32 r=IDirect3DVolume9_LockBox(o,&l,(D3DBOX*)GP(A(2)),A(3));if(FAILED(r)){d3d_fail("Volume.LockBox",r);RET(r,4)}IDirect3DVolume9_GetDesc(o,&d);r=lockv(o,0,&l,&d,A(1),(D3DBOX*)GP(A(2)),A(3));RET(r,4)}
static void d_Volume_UnlockBox(CPU*c){IDirect3DVolume9*o=(IDirect3DVolume9*)d3d_host(A(0));lkend(o,0);u32 r=IDirect3DVolume9_UnlockBox(o);RET(r,1)}
static void d_Surface_GetDC(CPU*c){HDC h=0;u32 r=IDirect3DSurface9_GetDC((IDirect3DSurface9*)d3d_host(A(0)),&h);ST32(A(1),(u32)(uintptr_t)h);RET(r,2)}
static void d_Surface_ReleaseDC(CPU*c){u32 r=IDirect3DSurface9_ReleaseDC((IDirect3DSurface9*)d3d_host(A(0)),(HDC)(intptr_t)(i32)A(1));RET(r,2)}
static u32 container(const GUID*id,void*x,u32 r,u32 out){u32 g=0;if(!FAILED(r)&&x){if(same(id,&IID_IDirect3DBaseTexture9))g=d3d_guest(x,-1);else for(int i=1;i<T_COUNT;i++)if(same(id,VTS[i].id))g=d3d_guest(x,i);if(!g){IUnknown_Release((IUnknown*)x);r=E_NOINTERFACE;}}ST32(out,g);return r;}
static void d_Surface_GetContainer(CPU*c){void*x=0;const GUID*id=(const GUID*)GP(A(1));u32 r=IDirect3DSurface9_GetContainer((IDirect3DSurface9*)d3d_host(A(0)),id,&x);r=container(id,x,r,A(2));RET(r,3)}
static void d_Volume_GetContainer(CPU*c){void*x=0;const GUID*id=(const GUID*)GP(A(1));u32 r=IDirect3DVolume9_GetContainer((IDirect3DVolume9*)d3d_host(A(0)),id,&x);r=container(id,x,r,A(2));RET(r,3)}
// ---- device
static void d_D3D_RegisterSoftwareDevice(CPU*c)RET(D3DERR_INVALIDCALL,2)
int d3d_window=1,d3d_vsync;// d3d_window 0: real full screen if the program asks for it (ini Borderless = 0), 1: always in a window
void sys_exclusive(int on);static int full_(D3DPRESENT_PARAMETERS*p){sys_exclusive(!p->Windowed);return!p->Windowed;}static void nofull(D3DPRESENT_PARAMETERS*p,u32 r){say("D3D: real full screen not possible (%x), borderless instead",r);d3d_window=1;p->Windowed=1;p->FullScreen_RefreshRateInHz=0;sys_exclusive(0);}
// D3DPRESENT_PARAMETERS of the game: 14 words, the window at word 7
static void ppin(u32 g,D3DPRESENT_PARAMETERS*p){memset(p,0,sizeof*p);p->BackBufferWidth=LD32(g);p->BackBufferHeight=LD32(g+4);p->BackBufferFormat=(D3DFORMAT)LD32(g+8);p->BackBufferCount=LD32(g+12);p->MultiSampleType=(D3DMULTISAMPLE_TYPE)LD32(g+16);p->MultiSampleQuality=LD32(g+20);p->SwapEffect=(D3DSWAPEFFECT)LD32(g+24);p->hDeviceWindow=(HWND)sys_hwnd(LD32(g+28));p->Windowed=LD32(g+32);p->EnableAutoDepthStencil=LD32(g+36);p->AutoDepthStencilFormat=(D3DFORMAT)LD32(g+40);p->Flags=LD32(g+44);p->FullScreen_RefreshRateInHz=LD32(g+48);p->PresentationInterval=LD32(g+52);
 say("D3D: picture %u x %u, windowed %d, format %d, samples %d, depth %d/%d, interval %x",p->BackBufferWidth,p->BackBufferHeight,p->Windowed,p->BackBufferFormat,p->MultiSampleType,p->EnableAutoDepthStencil,p->AutoDepthStencilFormat,p->PresentationInterval);
 if(d3d_window){p->Windowed=1;p->FullScreen_RefreshRateInHz=0;}p->PresentationInterval=d3d_vsync?D3DPRESENT_INTERVAL_ONE:D3DPRESENT_INTERVAL_IMMEDIATE;}
static void ppout(u32 g,D3DPRESENT_PARAMETERS*p,int all){ST32(g,p->BackBufferWidth);ST32(g+4,p->BackBufferHeight);ST32(g+8,p->BackBufferFormat);ST32(g+12,p->BackBufferCount);if(all){ST32(g+16,p->MultiSampleType);ST32(g+20,p->MultiSampleQuality);ST32(g+24,p->SwapEffect);ST32(g+28,sys_hwnd_g(p->hDeviceWindow));ST32(g+32,p->Windowed);ST32(g+36,p->EnableAutoDepthStencil);ST32(g+40,p->AutoDepthStencilFormat);ST32(g+44,p->Flags);ST32(g+48,p->FullScreen_RefreshRateInHz);ST32(g+52,p->PresentationInterval);}}
static void d_D3D_CreateDevice(CPU*c){IDirect3D9*o=(IDirect3D9*)d3d_host(A(0));D3DPRESENT_PARAMETERS p;ppin(A(5),&p);IDirect3DDevice9*d=0;int full=full_(&p);u32 r;again:r=IDirect3D9_CreateDevice(o,A(1),(D3DDEVTYPE)A(2),(HWND)sys_hwnd(A(3)),A(4)|D3DCREATE_FPU_PRESERVE,&p,&d);if(full&&FAILED(r)){full=0;nofull(&p,r);goto again;}if(full)say("D3D: real full screen %u x %u, %u Hz",p.BackBufferWidth,p.BackBufferHeight,p.FullScreen_RefreshRateInHz);say("D3D: CreateDevice flags %x -> %x, thread %u, window of thread %u",A(4),r,GetCurrentThreadId(),GetWindowThreadProcessId((HWND)sys_hwnd(A(3)),0));ppout(A(5),&p,0);if(!r){dev=d;nofilt=getenv("D3DNOFILTER")!=0;rec=nofilt;forget();}ST32(A(6),d3d_guest(d,T_Device));RET(r,7)}
// a Reset that fails because something still lives in the default pool: what is it?
static void*sv;static void leftover(void){static int k;if(k++>1)return;int m=0,cnt[T_COUNT]={0};EnterCriticalSection(&cs);for(u32 i=0;i<mapn;i++)if(map[i]>1){GO*o=(GO*)GP(map[i]);cnt[o->type]++;IUnknown*u=(IUnknown*)(uintptr_t)o->host;u32 w=0,h=0,us=0,pool=9;
  if(o->type==T_Texture){D3DSURFACE_DESC d;if(!IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9*)u,0,&d)){w=d.Width;h=d.Height;us=d.Usage;pool=d.Pool;}}else if(o->type==T_CubeTexture){D3DSURFACE_DESC d;if(!IDirect3DCubeTexture9_GetLevelDesc((IDirect3DCubeTexture9*)u,0,&d)){w=d.Width;h=d.Height;us=d.Usage;pool=d.Pool;}}
  else if(o->type==T_VertexBuffer||o->type==T_IndexBuffer){w=o->len;us=o->usage;pool=o->pool;}else if(o->type==T_StateBlock||o->type==T_SwapChain||o->type==T_Query)pool=0;
#ifdef _WIN32
  else if(o->type==T_Surface){/* entries of surfaces that went with their texture stay in the table: only what still looks like a surface */MEMORY_BASIC_INFORMATION mb;D3DSURFACE_DESC d;
   if(VirtualQuery(u,&mb,sizeof mb)&&mb.State==MEM_COMMIT&&!(mb.Protect&(PAGE_NOACCESS|PAGE_GUARD))&&*(void**)u==sv&&++cnt[0]&&!IDirect3DSurface9_GetDesc((IDirect3DSurface9*)u,&d)&&(cnt[1+(d.Pool&3)]++,d.Pool==0)){void*x=0;IDirect3DSurface9_GetContainer((IDirect3DSurface9*)u,&IID_IDirect3DBaseTexture9,&x);w=d.Width;h=d.Height;us=d.Usage;pool=0;if(x){IUnknown_Release((IUnknown*)x);us|=0x80000000u;}}}
#endif
  if(pool==0&&m++<40){IUnknown_AddRef(u);u32 r=IUnknown_Release(u);say("  left: type %d %ux%u usage %x, %u references, guest %x",o->type,w,h,us,r,map[i]);}}
 LeaveCriticalSection(&cs);say("  %d objects of the default pool are left, surfaces known %d, alive %d, vt %p",m,cnt[T_Surface],cnt[0],sv);}
static void d_Device_Reset(CPU*c){D3DPRESENT_PARAMETERS p;ppin(A(1),&p);if(!sv){IDirect3DSurface9*b=0;if(dev&&!IDirect3DDevice9_GetBackBuffer(dev,0,0,D3DBACKBUFFER_TYPE_MONO,&b)){sv=*(void**)b;IDirect3DSurface9_Release(b);}}
#ifdef D3DCOUNT
{say("params %u x %u fmt %u count %u ms %u q %u swap %u wnd %p win %u ads %u dsf %u fl %x hz %u int %x thread %u",p.BackBufferWidth,p.BackBufferHeight,p.BackBufferFormat,p.BackBufferCount,p.MultiSampleType,p.MultiSampleQuality,p.SwapEffect,p.hDeviceWindow,p.Windowed,p.EnableAutoDepthStencil,p.AutoDepthStencilFormat,p.Flags,p.FullScreen_RefreshRateInHz,p.PresentationInterval,GetCurrentThreadId());
 for(int i=0;i<4;i++){IDirect3DSurface9*x=0;if(!IDirect3DDevice9_GetRenderTarget(dev,i,&x)&&x){D3DSURFACE_DESC d;IDirect3DSurface9_GetDesc(x,&d);say("bound target %d %ux%u fmt %u refs %u",i,d.Width,d.Height,d.Format,IDirect3DSurface9_Release(x));}}
 IDirect3DSurface9*x=0;if(!IDirect3DDevice9_GetDepthStencilSurface(dev,&x)&&x){say("bound depth");IDirect3DSurface9_Release(x);}
 for(int i=0;i<21;i++){IDirect3DBaseTexture9*t=0;if(!IDirect3DDevice9_GetTexture(dev,i<16?i:i+240,&t)&&t){say("bound texture %d",i);IDirect3DBaseTexture9_Release(t);}}
 IDirect3DDevice9_AddRef(dev);say("device refs %u, scene end %x, level %x",IDirect3DDevice9_Release(dev),IDirect3DDevice9_EndScene(dev),IDirect3DDevice9_TestCooperativeLevel(dev));}
#endif
 int full=full_(&p);u32 r=IDirect3DDevice9_Reset((IDirect3DDevice9*)d3d_host(A(0)),&p);if(full)say("D3D: Reset in full screen %u x %u, %u Hz",p.BackBufferWidth,p.BackBufferHeight,p.FullScreen_RefreshRateInHz);rec=nofilt;forget();say("D3D: Reset -> %x",r);if(r==D3DERR_INVALIDCALL)leftover();ppout(A(1),&p,0);RET(r,2)}
static void d_Device_CreateAdditionalSwapChain(CPU*c){D3DPRESENT_PARAMETERS p;ppin(A(1),&p);IDirect3DSwapChain9*s=0;u32 r=IDirect3DDevice9_CreateAdditionalSwapChain((IDirect3DDevice9*)d3d_host(A(0)),&p,&s);ST32(A(2),d3d_guest(s,T_SwapChain));RET(r,3)}
static void d_Device_GetCreationParameters(CPU*c){D3DDEVICE_CREATION_PARAMETERS p;u32 r=IDirect3DDevice9_GetCreationParameters((IDirect3DDevice9*)d3d_host(A(0)),&p);u32 g=A(1);ST32(g,p.AdapterOrdinal);ST32(g+4,p.DeviceType);ST32(g+8,sys_hwnd_g(p.hFocusWindow));ST32(g+12,p.BehaviorFlags);RET(r,2)}
static void d_Device_GetNPatchMode(CPU*c){*c->ft++=IDirect3DDevice9_GetNPatchMode((IDirect3DDevice9*)d3d_host(A(0)));c->r[4]+=8;}
static void d_Device_GetTexture(CPU*c){IDirect3DBaseTexture9*t=0;u32 r=IDirect3DDevice9_GetTexture((IDirect3DDevice9*)d3d_host(A(0)),A(1),&t);ST32(A(2),d3d_guest(t,-1));RET(r,3)}
void(*d3d_on_present)(u32);static u32 frames;

#ifdef D3DCOUNT
#define PC {static u32 k;if(!(++k%600))d3d_counts();}
#else
#define PC
#endif
static void d_Device_Present(CPU*c){PC IDirect3DDevice9*o=(IDirect3DDevice9*)d3d_host(A(0));frames++;if(d3d_on_present)d3d_on_present(frames);u32 r=IDirect3DDevice9_Present(o,(RECT*)GP(A(1)),(RECT*)GP(A(2)),(HWND)sys_hwnd(A(3)),(RGNDATA*)GP(A(4)));if(FAILED(r))d3d_fail("Present",r);RET(r,5)}
static void d_SwapChain_Present(CPU*c){IDirect3DSwapChain9*o=(IDirect3DSwapChain9*)d3d_host(A(0));frames++;if(d3d_on_present)d3d_on_present(frames);u32 r=IDirect3DSwapChain9_Present(o,(RECT*)GP(A(1)),(RECT*)GP(A(2)),(HWND)sys_hwnd(A(3)),(RGNDATA*)GP(A(4)),A(5));RET(r,6)}
static void d_SwapChain_GetPresentParameters(CPU*c){D3DPRESENT_PARAMETERS p;u32 r=IDirect3DSwapChain9_GetPresentParameters((IDirect3DSwapChain9*)d3d_host(A(0)),&p);ppout(A(1),&p,1);RET(r,2)}
// ---- Direct3D 9Ex, for the HDR output of the mod: the usual object and five methods more, of which only GetAdapterLUID does something
int d3d_ex;static void ex3(CPU*c)RET(D3DERR_INVALIDCALL,3)static void ex5(CPU*c)RET(D3DERR_INVALIDCALL,5)static void ex4(CPU*c)RET(D3DERR_INVALIDCALL,4)static void ex8(CPU*c)RET(D3DERR_INVALIDCALL,8)
static void ex_luid(CPU*c){IDirect3D9Ex*x=0;u32 r=IUnknown_QueryInterface((IUnknown*)d3d_host(A(0)),&IID_IDirect3D9Ex,(void**)&x);if(!FAILED(r)){r=IDirect3D9Ex_GetAdapterLUID(x,A(1),(LUID*)GP(A(2)));IDirect3D9Ex_Release(x);}RET(r,3)}
static const FN VX[5]={ex3,ex5,ex4,ex8,ex_luid};static void setup(void){static int once;if(!once++){InitializeCriticalSection(&cs);grow();for(int t=1;t<T_COUNT;t++){vtg[t]=sys_malloc((VTS[t].k+5)*4,16);for(u32 i=0;i<VTS[t].k;i++)ST32(vtg[t]+4*i,sys_code(native_wrap(VTS[t].n[i],VTS[t].f[i]),VTS[t].n[i]));if(t==T_D3D)for(u32 i=0;i<5;i++)ST32(vtg[t]+4*(VTS[t].k+i),sys_code(VX[i],"IDirect3D9Ex"));}}}
void i_Direct3DCreate9Ex(CPU*c){setup();IDirect3D9Ex*x=0;u32 r=(u32)E_FAIL;
#ifdef _WIN32
 typedef HRESULT(WINAPI*F)(UINT,IDirect3D9Ex**);F f=(F)d3d_proc("Direct3DCreate9Ex");if(f)r=(u32)f(D3D_SDK_VERSION,&x);
#endif
 say("Direct3DCreate9Ex -> %08x",r);if(!FAILED(r))d3d_ex=1;ST32(A(1),d3d_guest(x,T_D3D));RET(r,2)}
// the mod hands a texture over to Direct3D 11: the handle goes back to it. Without 9Ex the last argument stays unused as before
IDirect3DTexture9*d3d_shared;u32 d3d_shared_h;// the last one that was made for handing over, see hdr_vk.c
static void d_Device_CreateTexture(CPU*c){if(!d3d_ex||!A(8)){real_CreateTexture(c);return;}HANDLE h=(HANDLE)(intptr_t)(i32)LD32(A(8));IDirect3DTexture9*t=0;u32 r=IDirect3DDevice9_CreateTexture((IDirect3DDevice9*)d3d_host(A(0)),A(1),A(2),A(3),A(4),(D3DFORMAT)A(5),(D3DPOOL)A(6),&t,&h);D3D_SEE("Device.CreateTexture shared",r)ST32(A(7),d3d_guest(t,T_Texture));ST32(A(8),(u32)(uintptr_t)h);d3d_shared=t;d3d_shared_h=(u32)(uintptr_t)h;RET(r,9)}
void d3d_frame(void){frames++;if(d3d_on_present)d3d_on_present(frames);}
void i_Direct3DCreate9(CPU*c){setup();
 IDirect3D9*d=d3d_create();say("Direct3DCreate9(%x) -> %s",A(0),d?"ok":"failed");u32 g=d3d_guest(d,T_D3D);RET(g,1)}
// picture of the back buffer as BMP
int d3d_shot(const char*f){IDirect3DDevice9*d=dev;if(!d)return 0;int ok=0;IDirect3DSurface9*b=0,*m=0;D3DSURFACE_DESC q;if(FAILED(IDirect3DDevice9_GetBackBuffer(d,0,0,D3DBACKBUFFER_TYPE_MONO,&b)))return 0;IDirect3DSurface9_GetDesc(b,&q);IDirect3DSurface9*r=b,*z=0;if(q.MultiSampleType){IDirect3DDevice9_CreateRenderTarget(d,q.Width,q.Height,q.Format,D3DMULTISAMPLE_NONE,0,0,&z,0);IDirect3DDevice9_StretchRect(d,b,0,z,0,D3DTEXF_NONE);r=z;}IDirect3DDevice9_CreateOffscreenPlainSurface(d,q.Width,q.Height,q.Format,D3DPOOL_SYSTEMMEM,&m,0);
 if(m&&SUCCEEDED(IDirect3DDevice9_GetRenderTargetData(d,r,m))){D3DLOCKED_RECT l;IDirect3DSurface9_LockRect(m,&l,0,D3DLOCK_READONLY);FILE*o=fopen(f,"wb");if(o){u32 w=q.Width,h=q.Height,v;i32 s;u8 hd[54]={'B','M'};v=54+w*h*4;memcpy(hd+2,&v,4);hd[10]=54;hd[14]=40;memcpy(hd+18,&w,4);s=-(i32)h;memcpy(hd+22,&s,4);hd[26]=1;hd[28]=32;fwrite(hd,1,54,o);for(u32 y=0;y<h;y++)fwrite((u8*)l.pBits+y*(size_t)l.Pitch,4,w,o);fclose(o);ok=1;}IDirect3DSurface9_UnlockRect(m);}if(m)IDirect3DSurface9_Release(m);if(z)IDirect3DSurface9_Release(z);IDirect3DSurface9_Release(b);return ok;}
