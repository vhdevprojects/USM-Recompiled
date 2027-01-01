// The few calls of DXGI and Direct3D 11 the mod needs for real HDR output (look_hdr.cpp), as guest objects on the real ones. Windows only.
// No general Direct3D 11: D3D11CreateDevice only answers after Direct3DCreate9Ex was asked for, methods nobody uses stop with a clear message.
// HDRTEST=1: tests without an HDR display. The display then counts as HDR with 1000 nits; the picture is as it would be handed over.
#include "rt.h"
#ifdef _WIN32
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <d3d9.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include "sys.h"
#include "guest_d3d9.h"
#include "hdr_vk.h"
extern IDirect3DTexture9*d3d_shared;extern u32 d3d_shared_h;
#ifdef _MSC_VER
#pragma comment(lib,"user32")
#endif
typedef struct{u32 vt,kind,refs,pad;u64 host;}XO;// guest object: owns one reference of the real one as long as refs > 0
enum{X_FACTORY,X_ADAPTER,X_OUTPUT,X_DEVICE,X_DXDEVICE,X_CONTEXT,X_CHAIN,X_TEXTURE,X_N};
static u32 vt[X_N];static int test=-1;static int testing(void){if(test<0){test=getenv("HDRTEST")!=0;if(test)say("HDRTEST: the display counts as HDR");}return test;}
#define XH(a) ((void*)(uintptr_t)((XO*)GP(a))->host)
static void methods(void);
static u32 obj(void*h,int kind){if(!vt[0])methods();u32 g=sys_malloc(sizeof(XO),16);XO*o=(XO*)GP(g);o->vt=vt[kind];o->kind=kind;o->refs=1;o->pad=0;o->host=(u64)(uintptr_t)h;return g;}
static void x_add(CPU*c){RET(++((XO*)GP(A(0)))->refs,1)}
static void x_rel(CPU*c){XO*o=(XO*)GP(A(0));u32 r=--o->refs;if(!r){hdr_vk_gone((void*)(uintptr_t)o->host);if(o->host)IUnknown_Release((IUnknown*)(uintptr_t)o->host);o->host=0;sys_free(A(0));}RET(r,1)}
static void x_none(CPU*c){say("DXGI / Direct3D 11: this version only has the calls for HDR, an unknown method was called from %x",LD32(c->r[4]));sys_exit(82);}
static const struct{const GUID*id;int kind;}IDS[]={{&IID_IDXGIFactory2,X_FACTORY},{&IID_IDXGIFactory5,X_FACTORY},{&IID_IDXGIOutput6,X_OUTPUT},{&IID_IDXGIDevice1,X_DXDEVICE},{&IID_IDXGISwapChain3,X_CHAIN},{&IID_ID3D11Texture2D,X_TEXTURE}};
static int kind_of(const GUID*g){for(unsigned i=0;i<sizeof IDS/sizeof*IDS;i++)if(!memcmp(IDS[i].id,g,16))return IDS[i].kind;return -1;}
static void x_query(CPU*c){const GUID*id=(const GUID*)GP(A(1));int k=kind_of(id);void*h=XH(A(0)),*x=0;u32 r=E_NOINTERFACE;ST32(A(2),0);if(k>=0){if(h)r=IUnknown_QueryInterface((IUnknown*)h,id,&x);else r=k==X_OUTPUT?0:E_NOINTERFACE;if(!FAILED(r))ST32(A(2),obj(x,k));}RET(r,3)}
// ---- monitors: the handle is a number for the guest, 0x10001 for the first one seen
static HMONITOR mon[16];static u32 monitor_g(HMONITOR m){for(u32 i=0;i<16;i++){if(!mon[i])mon[i]=m;if(mon[i]==m)return 0x10001+i;}return 0x10011;}
void i_MonitorFromWindow(CPU*c){HWND w=(HWND)sys_hwnd(A(0));HMONITOR m=w?MonitorFromWindow(w,A(1)):0;RET(m?monitor_g(m):0x10001,2)}
extern int host_hdr;void i_GetDisplayConfigBufferSizes(CPU*c){if(!host_hdr)RET(50,3)RET(GetDisplayConfigBufferSizes(A(0),(UINT32*)GP(A(1)),(UINT32*)GP(A(2))),3)}
void i_QueryDisplayConfig(CPU*c){if(!host_hdr)RET(50,6)RET(QueryDisplayConfig(A(0),(UINT32*)GP(A(1)),(DISPLAYCONFIG_PATH_INFO*)GP(A(2)),(UINT32*)GP(A(3)),(DISPLAYCONFIG_MODE_INFO*)GP(A(4)),(DISPLAYCONFIG_TOPOLOGY_ID*)GP(A(5))),6)}
void i_DisplayConfigGetDeviceInfo(CPU*c){RET(DisplayConfigGetDeviceInfo((DISPLAYCONFIG_DEVICE_INFO_HEADER*)GP(A(0))),1)}
// ---- DXGI. An object without a real one behind it (host 0) only exists with HDRTEST, when the PC has no display that is awake
void i_CreateDXGIFactory1(CPU*c){typedef HRESULT(WINAPI*F)(REFIID,void**);static F f;if(!f){HMODULE l=LoadLibraryA("dxgi.dll");f=l?(F)(void*)GetProcAddress(l,"CreateDXGIFactory1"):0;}void*x=0;u32 r=f&&kind_of((const GUID*)GP(A(0)))==X_FACTORY?f((const GUID*)GP(A(0)),&x):E_NOINTERFACE;ST32(A(1),FAILED(r)?0:obj(x,X_FACTORY));RET(r,2)}
static void f_adapters(CPU*c){IDXGIAdapter1*a=0;u32 r=IDXGIFactory2_EnumAdapters1((IDXGIFactory2*)XH(A(0)),A(1),&a);ST32(A(2),FAILED(r)?0:obj(a,X_ADAPTER));RET(r,3)}
static void f_current(CPU*c){RET(IDXGIFactory2_IsCurrent((IDXGIFactory2*)XH(A(0))),1)}
static void f_window(CPU*c){RET(IDXGIFactory2_MakeWindowAssociation((IDXGIFactory2*)XH(A(0)),(HWND)sys_hwnd(A(1)),A(2)),3)}
static void f_feature(CPU*c){RET(IDXGIFactory5_CheckFeatureSupport((IDXGIFactory5*)XH(A(0)),(DXGI_FEATURE)A(1),GP(A(2)),A(3)),4)}
static void f_chain(CPU*c){IDXGISwapChain1*s=0;/* the descriptions have no pointers: same layout */u32 r=A(4)||A(5)?(u32)E_INVALIDARG:(u32)IDXGIFactory2_CreateSwapChainForHwnd((IDXGIFactory2*)XH(A(0)),(IUnknown*)XH(A(1)),(HWND)sys_hwnd(A(2)),(const DXGI_SWAP_CHAIN_DESC1*)GP(A(3)),0,0,&s);say("HDR: swap chain -> %08x",r);ST32(A(6),FAILED(r)?0:obj(s,X_CHAIN));RET(r,7)}
static void a_outputs(CPU*c){IDXGIOutput*o=0;u32 r=IDXGIAdapter1_EnumOutputs((IDXGIAdapter1*)XH(A(0)),A(1),&o);if(FAILED(r)&&testing()&&!A(1)){say("HDRTEST: no display is awake, an invented one answers");ST32(A(2),obj(0,X_OUTPUT));RET(0,3)}ST32(A(2),FAILED(r)?0:obj(o,X_OUTPUT));RET(r,3)}
static void a_desc(CPU*c){DXGI_ADAPTER_DESC1 d;u32 r=IDXGIAdapter1_GetDesc1((IDXGIAdapter1*)XH(A(0)),&d);u32 g=A(1);if(!FAILED(r)){memcpy(GP(g),&d,272);SIZE_T m[3]={d.DedicatedVideoMemory,d.DedicatedSystemMemory,d.SharedSystemMemory};for(int i=0;i<3;i++)ST32(g+272+4*i,m[i]>0xffffffffu?0xffffffffu:(u32)m[i]);memcpy(GP(g+284),&d.AdapterLuid,8);ST32(g+292,d.Flags);}RET(r,2)}
static void a_parent(CPU*c){void*x=0;const GUID*id=(const GUID*)GP(A(1));u32 r=kind_of(id)==X_FACTORY?IDXGIAdapter1_GetParent((IDXGIAdapter1*)XH(A(0)),id,&x):E_NOINTERFACE;ST32(A(2),FAILED(r)?0:obj(x,X_FACTORY));RET(r,3)}
static void o_desc(CPU*c){DXGI_OUTPUT_DESC1 d;memset(&d,0,sizeof d);void*h=XH(A(0));u32 r=h?IDXGIOutput6_GetDesc1((IDXGIOutput6*)h,&d):0,g=A(1);if(testing()){d.ColorSpace=DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;d.MaxLuminance=1000;}
 if(!FAILED(r)){memcpy(GP(g),&d,88);ST32(g+88,h?monitor_g(d.Monitor):0x10001);ST32(g+92,d.BitsPerColor);ST32(g+96,d.ColorSpace);memcpy(GP(g+100),d.RedPrimary,44);}RET(r,2)}
// ---- swap chain
static int nshown;static void s_buffer(CPU*c){void*x=0;const GUID*id=(const GUID*)GP(A(2));u32 r=kind_of(id)==X_TEXTURE?IDXGISwapChain3_GetBuffer((IDXGISwapChain3*)XH(A(0)),A(1),id,&x):E_NOINTERFACE;ST32(A(3),FAILED(r)?0:obj(x,X_TEXTURE));RET(r,4)}
void native_over(CPU*c);void native_shown(void);// native.c: the bridge learns that the picture is finished
static void s_present(CPU*c){if(hdr_vk_failed()){say("HDR: given up, the ordinary picture follows");RET(DXGI_ERROR_DEVICE_REMOVED,3)}native_over(c);d3d_frame();u32 r=IDXGISwapChain3_Present((IDXGISwapChain3*)XH(A(0)),A(1),A(2));if(!FAILED(r))native_shown();/* else the ordinary Present of this picture follows */if(!nshown++)say("HDR: first picture shown -> %08x",r);RET(r,3)}
static void s_desc(CPU*c){RET(IDXGISwapChain3_GetDesc1((IDXGISwapChain3*)XH(A(0)),(DXGI_SWAP_CHAIN_DESC1*)GP(A(1))),2)}
static void s_resize(CPU*c){u32 r=IDXGISwapChain3_ResizeBuffers((IDXGISwapChain3*)XH(A(0)),A(1),A(2),A(3),(DXGI_FORMAT)A(4),A(5));say("HDR: new size %u x %u -> %08x",A(2),A(3),r);RET(r,6)}
static void s_space(CPU*c){u32 r=IDXGISwapChain3_SetColorSpace1((IDXGISwapChain3*)XH(A(0)),(DXGI_COLOR_SPACE_TYPE)A(1));say("HDR: colour space %u -> %08x",A(1),r);RET(r,2)}
// ---- Direct3D 11
static ID3D11Device*d11;static ID3D11DeviceContext*ctx11;
void i_D3D11CreateDevice(CPU*c){static PFN_D3D11_CREATE_DEVICE f;if(!f){HMODULE l=LoadLibraryA("d3d11.dll");f=l?(PFN_D3D11_CREATE_DEVICE)(void*)GetProcAddress(l,"D3D11CreateDevice"):0;}
 if(!f||!d3d_ex||!A(0)||A(4)||!A(7)||!A(9)){say("D3D11CreateDevice: only there for HDR");if(A(7))ST32(A(7),0);if(A(9))ST32(A(9),0);RET(E_FAIL,10)}
 ID3D11Device*d=0;ID3D11DeviceContext*x=0;D3D_FEATURE_LEVEL l=(D3D_FEATURE_LEVEL)0;u32 r=f((IDXGIAdapter*)XH(A(0)),(D3D_DRIVER_TYPE)A(1),0,A(3),0,0,D3D11_SDK_VERSION,&d,&l,&x);say("HDR: Direct3D 11 device -> %08x, level %x",r,l);
 ST32(A(7),FAILED(r)?0:obj(d,X_DEVICE));ST32(A(9),FAILED(r)?0:obj(x,X_CONTEXT));if(A(8))ST32(A(8),l);d11=d;ctx11=x;RET(r,10)}
static void d_open(CPU*c){if(d3d_shared&&A(1)==d3d_shared_h&&kind_of((const GUID*)GP(A(2)))==X_TEXTURE){ID3D11Texture2D*t=0;HRESULT q=0;{static int nth;const char*e=getenv("HDRFAILOPEN");/* tests: the opening with this number fails, 2 = after a new size */hdr_vk_force=e&&++nth==atoi(e);}int k=hdr_vk_open(d3d_shared,(ID3D11Device*)XH(A(0)),&t,&q);if(k){ST32(A(3),k>0?obj(t,X_TEXTURE):0);RET(q,4)}}
 void*x=0;const GUID*id=(const GUID*)GP(A(2));/* handles of this old kind fit in 32 bits */u32 r=kind_of(id)==X_TEXTURE?ID3D11Device_OpenSharedResource((ID3D11Device*)XH(A(0)),(HANDLE)(intptr_t)(i32)A(1),id,&x):E_NOINTERFACE;say("HDR: shared picture %x -> %08x",A(1),r);ST32(A(3),FAILED(r)?0:obj(x,X_TEXTURE));RET(r,4)}
static void d_latency(CPU*c){RET(IDXGIDevice1_SetMaximumFrameLatency((IDXGIDevice1*)XH(A(0)),A(1)),2)}
// HDRSHOT=FILE: picture number HDRAT (default 1500) as raw floats: width, height, then RGBA per pixel; 1.0 = 80 nits
static float half(u16 h){u32 e=h>>10&31,m=h&1023;float v=e?(1+m/1024.0f):m/1024.0f;int p=e?(int)e-15:-14;while(p>0){v*=2;p--;}while(p<0){v/=2;p++;}return h>>15?-v:v;}
static void shot(ID3D11Resource*from){static int n;const char*f=getenv("HDRSHOT"),*at=getenv("HDRAT");if(!f||++n!=(at?atoi(at):1500))return;ID3D11Texture2D*t=(ID3D11Texture2D*)from,*m=0;D3D11_TEXTURE2D_DESC d;ID3D11Texture2D_GetDesc(t,&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;
 if(FAILED(ID3D11Device_CreateTexture2D(d11,&d,0,&m))){say("HDRSHOT: no copy");return;}ID3D11DeviceContext_CopyResource(ctx11,(ID3D11Resource*)m,from);D3D11_MAPPED_SUBRESOURCE q;if(!FAILED(ID3D11DeviceContext_Map(ctx11,(ID3D11Resource*)m,0,D3D11_MAP_READ,0,&q))){FILE*o=fopen(f,"wb");if(o){fwrite(&d.Width,4,1,o);fwrite(&d.Height,4,1,o);for(UINT y=0;y<d.Height;y++){const u16*p=(const u16*)((const u8*)q.pData+y*(size_t)q.RowPitch);for(UINT x=0;x<4*d.Width;x++){float v=half(p[x]);fwrite(&v,4,1,o);}}fclose(o);char q[600];snprintf(q,600,"%s.bmp",f);d3d_shot(q);/* the ordinary picture of the same moment */say("HDRSHOT: %s, format %u",f,d.Format);}ID3D11DeviceContext_Unmap(ctx11,(ID3D11Resource*)m,0);}ID3D11Texture2D_Release(m);}
static void c_copy(CPU*c){{static int nth;const char*e=getenv("HDRFAIL");/* tests: HDRFAIL=PICTURE:KIND, kinds see hdr_vk.h */int p=0,k=2;if(e&&sscanf(e,"%d:%d",&p,&k)&&++nth==p)hdr_vk_force=k;}if(!hdr_vk_copy((ID3D11DeviceContext*)XH(A(0)),(ID3D11Resource*)XH(A(1)),(ID3D11Resource*)XH(A(2))))ID3D11DeviceContext_CopyResource((ID3D11DeviceContext*)XH(A(0)),(ID3D11Resource*)XH(A(1)),(ID3D11Resource*)XH(A(2)));shot((ID3D11Resource*)XH(A(1)));RET(0,3)}
// ---- method tables. The place of a method comes from the header of the SDK, so it cannot be counted wrong
#define V(k,T) {FN f[160];const int n=sizeof(T##Vtbl)/sizeof(void*);for(int i=0;i<n;i++)f[i]=x_none;f[0]=x_query;f[1]=x_add;f[2]=x_rel;
#define M(T,m,fn) f[offsetof(T##Vtbl,m)/sizeof(void*)]=fn;
#define W(k,T) vt[k]=sys_com(#T,f,0,n);}
static void methods(void){
 V(X_FACTORY,IDXGIFactory5)M(IDXGIFactory5,EnumAdapters1,f_adapters)M(IDXGIFactory5,IsCurrent,f_current)M(IDXGIFactory5,MakeWindowAssociation,f_window)M(IDXGIFactory5,CheckFeatureSupport,f_feature)M(IDXGIFactory5,CreateSwapChainForHwnd,f_chain)W(X_FACTORY,IDXGIFactory5)
 V(X_ADAPTER,IDXGIAdapter1)M(IDXGIAdapter1,EnumOutputs,a_outputs)M(IDXGIAdapter1,GetDesc1,a_desc)M(IDXGIAdapter1,GetParent,a_parent)W(X_ADAPTER,IDXGIAdapter1)
 V(X_OUTPUT,IDXGIOutput6)M(IDXGIOutput6,GetDesc1,o_desc)W(X_OUTPUT,IDXGIOutput6)
 V(X_DEVICE,ID3D11Device)M(ID3D11Device,OpenSharedResource,d_open)W(X_DEVICE,ID3D11Device)
 V(X_DXDEVICE,IDXGIDevice1)M(IDXGIDevice1,SetMaximumFrameLatency,d_latency)W(X_DXDEVICE,IDXGIDevice1)
 V(X_CONTEXT,ID3D11DeviceContext)M(ID3D11DeviceContext,CopyResource,c_copy)W(X_CONTEXT,ID3D11DeviceContext)
 V(X_CHAIN,IDXGISwapChain3)M(IDXGISwapChain3,GetBuffer,s_buffer)M(IDXGISwapChain3,Present,s_present)M(IDXGISwapChain3,GetDesc1,s_desc)M(IDXGISwapChain3,ResizeBuffers,s_resize)M(IDXGISwapChain3,SetColorSpace1,s_space)W(X_CHAIN,IDXGISwapChain3)
 V(X_TEXTURE,ID3D11Texture2D)W(X_TEXTURE,ID3D11Texture2D)}
#endif
