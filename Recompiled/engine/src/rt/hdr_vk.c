// HDR with DXVK. Direct3D 11 cannot open what DXVK shares (memory of Vulkan's own kind, OpenSharedResource -> 80070057). So the other way round:
// Direct3D 11 makes the picture, Vulkan opens its memory, and for each picture one copy goes from the game's texture into it on DXVK's queue.
// Before each submit Direct3D 11 takes the mutex and gives it back: then it is free for sure and the graphics card never waits for it (a wait that runs out there costs the whole device).
// Any failure: hdr_vk_failed() says 1, Present fails, the mod goes on without HDR. A keyed mutex keeps the order on the graphics card: Vulkan writes with key 0, Direct3D 11 reads with key 1. DXVK is used unchanged (3.2.1, its interop interfaces).
#ifdef _WIN32
#define COBJMACROS
#define VK_NO_PROTOTYPES
#define VK_USE_PLATFORM_WIN32_KHR
#include <windows.h>
#include <dxgi1_2.h>
#include <vulkan/vulkan.h>
#include "hdr_vk.h"
void say(const char*f,...);
typedef struct{struct TexVt*v;}VkTex;struct TexVt{HRESULT(WINAPI*QueryInterface)(VkTex*,const GUID*,void**);ULONG(WINAPI*AddRef)(VkTex*);ULONG(WINAPI*Release)(VkTex*);
 HRESULT(WINAPI*GetVulkanImageInfo)(VkTex*,VkImage*,VkImageLayout*,VkImageCreateInfo*);};
typedef struct{struct DevVt*v;}VkDev;struct DevVt{HRESULT(WINAPI*QueryInterface)(VkDev*,const GUID*,void**);ULONG(WINAPI*AddRef)(VkDev*);ULONG(WINAPI*Release)(VkDev*);
 void(WINAPI*GetVulkanHandles)(VkDev*,VkInstance*,VkPhysicalDevice*,VkDevice*);void(WINAPI*GetSubmissionQueue)(VkDev*,VkQueue*,uint32_t*,uint32_t*);void*TransitionTextureLayout;
 void(WINAPI*FlushRenderingCommands)(VkDev*);void(WINAPI*LockSubmissionQueue)(VkDev*);void(WINAPI*ReleaseSubmissionQueue)(VkDev*);};
static const GUID ID_TEX={0xd56344f5,0x8d35,0x46fd,{0x80,0x6d,0x94,0xc3,0x51,0xb4,0x72,0xc1}},ID_DEV={0x2eaa4b89,0x0107,0x4bdb,{0x87,0xf7,0x0f,0x54,0x1c,0x49,0x3c,0xe0}};
static const GUID ID_RES1={0x30961379,0x4609,0x4a41,{0x99,0x8e,0x54,0xfe,0x56,0x7e,0xe0,0xc1}},ID_MUTEX={0x9d8e1289,0xd7b3,0x465f,{0x81,0x26,0x25,0x0e,0x34,0x9a,0xf8,0x5d}};
#define FNS(X) X(GetDeviceQueue)X(CreateImage)X(DestroyImage)X(GetImageMemoryRequirements)X(AllocateMemory)X(FreeMemory)X(BindImageMemory)X(CreateCommandPool)X(DestroyCommandPool)X(AllocateCommandBuffers)\
 X(ResetCommandBuffer)X(BeginCommandBuffer)X(EndCommandBuffer)X(CmdPipelineBarrier)X(CmdCopyImage)X(CreateFence)X(DestroyFence)X(ResetFences)X(WaitForFences)X(QueueSubmit)X(GetMemoryWin32HandlePropertiesKHR)
#define X(n) PFN_vk##n n;
int hdr_vk_force;static struct{FNS(X)
#undef X
 VkDev*dev;IDirect3DTexture9*t9;VkDevice d;VkQueue q;VkImage from,to;VkImageLayout layout;VkDeviceMemory mem;VkCommandPool pool;VkCommandBuffer cb[3];VkFence fence[3];int sent[3],at,failed;uint32_t w,h;ID3D11Texture2D*t;IDXGIKeyedMutex*m;}g;
static void shut(void){
 if(g.d){for(int i=0;i<3;i++)if(g.fence[i]){if(g.sent[i])g.WaitForFences(g.d,1,&g.fence[i],1,2000000000ull);g.DestroyFence(g.d,g.fence[i],0);}
  if(g.pool)g.DestroyCommandPool(g.d,g.pool,0);if(g.to)g.DestroyImage(g.d,g.to,0);if(g.mem)g.FreeMemory(g.d,g.mem,0);}
 if(g.m)IDXGIKeyedMutex_Release(g.m);if(g.dev)g.dev->v->Release(g.dev);if(g.t9)IDirect3DTexture9_Release(g.t9);memset(&g,0,sizeof g);}
void hdr_vk_gone(void*t){if(t&&t==(void*)g.t)shut();}
static int no(const char*what,long why,HRESULT*r,ID3D11Texture2D*t){say("HDR with DXVK: %s -> %08lx",what,why);shut();if(t)ID3D11Texture2D_Release(t);*r=E_FAIL;return -1;}
int hdr_vk_open(IDirect3DTexture9*t9,ID3D11Device*d11,ID3D11Texture2D**out,HRESULT*r){
 VkTex*vt=0;*out=0;if(!t9||!d11||FAILED(IDirect3DTexture9_QueryInterface(t9,&ID_TEX,(void**)&vt))||!vt)return 0;
 shut();IDirect3DTexture9_AddRef(t9);g.t9=t9;/* stays until no copy runs any more */if(hdr_vk_force==1){vt->v->Release(vt);return no("test: opening fails",0,r,0);}VkImageCreateInfo have={VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};HRESULT x=vt->v->GetVulkanImageInfo(vt,&g.from,&g.layout,&have);vt->v->Release(vt);if(FAILED(x))return no("no picture of Vulkan",x,r,0);
 DXGI_FORMAT f=have.format==VK_FORMAT_R16G16B16A16_SFLOAT?DXGI_FORMAT_R16G16B16A16_FLOAT:have.format==VK_FORMAT_B8G8R8A8_UNORM?DXGI_FORMAT_B8G8R8A8_UNORM:DXGI_FORMAT_UNKNOWN;if(!f)return no("format",have.format,r,0);
 IDirect3DDevice9*d9=0;IDirect3DTexture9_GetDevice(t9,&d9);if(d9){IDirect3DDevice9_QueryInterface(d9,&ID_DEV,(void**)&g.dev);IDirect3DDevice9_Release(d9);}if(!g.dev)return no("no device of Vulkan",0,r,0);
 VkInstance in=0;VkPhysicalDevice pd=0;VkDevice d=0;uint32_t index=0,family=0;g.dev->v->GetVulkanHandles(g.dev,&in,&pd,&d);g.dev->v->GetSubmissionQueue(g.dev,&g.q,&index,&family);
 HMODULE l=GetModuleHandleA("vulkan-1.dll");PFN_vkGetInstanceProcAddr gi=l?(PFN_vkGetInstanceProcAddr)(void*)GetProcAddress(l,"vkGetInstanceProcAddr"):0;PFN_vkGetDeviceProcAddr gd=gi?(PFN_vkGetDeviceProcAddr)gi(in,"vkGetDeviceProcAddr"):0;if(!gd||!d)return no("no functions of Vulkan",0,r,0);
#define X(n) if(!(g.n=(PFN_vk##n)gd(d,"vk" #n)))return no("function " #n " is missing",0,r,0);
 FNS(X)
#undef X
 g.d=d;g.w=have.extent.width;g.h=have.extent.height;
 // the picture, made by Direct3D 11
 D3D11_TEXTURE2D_DESC de={g.w,g.h,1,1,f,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX|D3D11_RESOURCE_MISC_SHARED_NTHANDLE};ID3D11Texture2D*t=0;
 x=ID3D11Device_CreateTexture2D(d11,&de,0,&t);if(FAILED(x))return no("picture of Direct3D 11",x,r,0);
 IDXGIResource1*rs=0;HANDLE h=0;x=ID3D11Texture2D_QueryInterface(t,&ID_RES1,(void**)&rs);if(!FAILED(x)){x=IDXGIResource1_CreateSharedHandle(rs,0,DXGI_SHARED_RESOURCE_READ|DXGI_SHARED_RESOURCE_WRITE,0,&h);IDXGIResource1_Release(rs);}
 if(!FAILED(x))x=ID3D11Texture2D_QueryInterface(t,&ID_MUTEX,(void**)&g.m);if(FAILED(x)||!h){if(h)CloseHandle(h);return no("handle",x,r,t);}
 // the same memory on the side of Vulkan
 const VkExternalMemoryHandleTypeFlagBits kind=VK_EXTERNAL_MEMORY_HANDLE_TYPE_D3D11_TEXTURE_BIT;VkExternalMemoryImageCreateInfo ex={VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO,0,kind};
 VkImageCreateInfo ic={VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,&ex,0,VK_IMAGE_TYPE_2D,have.format,{g.w,g.h,1},1,1,VK_SAMPLE_COUNT_1_BIT,VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_SHARING_MODE_EXCLUSIVE,0,0,VK_IMAGE_LAYOUT_UNDEFINED};
 VkResult v=g.CreateImage(d,&ic,0,&g.to);VkMemoryRequirements rq={0};VkMemoryWin32HandlePropertiesKHR hp={VK_STRUCTURE_TYPE_MEMORY_WIN32_HANDLE_PROPERTIES_KHR};
 if(!v){g.GetImageMemoryRequirements(d,g.to,&rq);v=g.GetMemoryWin32HandlePropertiesKHR(d,kind,h,&hp);}
 if(!v){uint32_t bits=rq.memoryTypeBits&hp.memoryTypeBits,n=0;if(!bits)v=VK_ERROR_FEATURE_NOT_PRESENT;else{while(!(bits>>n&1))n++;VkMemoryDedicatedAllocateInfo de2={VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO,0,g.to};VkImportMemoryWin32HandleInfoKHR im={VK_STRUCTURE_TYPE_IMPORT_MEMORY_WIN32_HANDLE_INFO_KHR,&de2,kind,h};
  VkMemoryAllocateInfo al={VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,&im,rq.size,n};v=g.AllocateMemory(d,&al,0,&g.mem);if(!v)v=g.BindImageMemory(d,g.to,g.mem,0);}}
 CloseHandle(h);if(v)return no("Vulkan does not open it",v,r,t);
 VkCommandPoolCreateInfo pi={VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,0,VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,family};v=g.CreateCommandPool(d,&pi,0,&g.pool);
 if(!v){VkCommandBufferAllocateInfo ca={VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,0,g.pool,VK_COMMAND_BUFFER_LEVEL_PRIMARY,3};v=g.AllocateCommandBuffers(d,&ca,g.cb);}
 for(int i=0;i<3&&!v;i++){VkFenceCreateInfo fi={VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};v=g.CreateFence(d,&fi,0,&g.fence[i]);}if(v)return no("command buffers",v,r,t);
 g.t=t;*out=t;*r=S_OK;say("HDR with DXVK: %u x %u, format %d, handed over by a picture of Direct3D 11",g.w,g.h,(int)have.format);return 1;}
int hdr_vk_copy(ID3D11DeviceContext*c,ID3D11Resource*to,ID3D11Resource*from){
 if(!g.t||(void*)from!=(void*)g.t)return 0;if(g.failed)return 1;int i=g.at;VkResult v=VK_SUCCESS;HRESULT x=S_OK;const char*at="mutex before the copy";
 x=IDXGIKeyedMutex_AcquireSync(g.m,0,200);if(x==S_OK)x=IDXGIKeyedMutex_ReleaseSync(g.m,0);if(x!=S_OK)goto bad;at="Vulkan";
 if(g.sent[i]){v=g.WaitForFences(g.d,1,&g.fence[i],1,1000000000ull);if(!v){g.ResetFences(g.d,1,&g.fence[i]);g.sent[i]=0;}}
 if(!v){VkCommandBuffer cb=g.cb[i];VkCommandBufferBeginInfo b={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,0,VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};g.ResetCommandBuffer(cb,0);g.BeginCommandBuffer(cb,&b);
  const VkImageSubresourceRange all={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};const int same=g.layout==VK_IMAGE_LAYOUT_GENERAL;VkImageLayout src=same?VK_IMAGE_LAYOUT_GENERAL:VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
  VkImageMemoryBarrier in[2]={{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,0,VK_ACCESS_MEMORY_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,g.layout,src,VK_QUEUE_FAMILY_IGNORED,VK_QUEUE_FAMILY_IGNORED,g.from,all},
   {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,0,0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_QUEUE_FAMILY_IGNORED,VK_QUEUE_FAMILY_IGNORED,g.to,all}};
  g.CmdPipelineBarrier(cb,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,0,0,0,2,in);
  VkImageCopy r={{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},{0,0,0},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},{0,0,0},{g.w,g.h,1}};g.CmdCopyImage(cb,g.from,src,g.to,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&r);
  VkImageMemoryBarrier ou[2]={{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,0,VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,src,g.layout,VK_QUEUE_FAMILY_IGNORED,VK_QUEUE_FAMILY_IGNORED,g.from,all},
   {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_MEMORY_READ_BIT,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL,VK_QUEUE_FAMILY_IGNORED,VK_QUEUE_FAMILY_IGNORED,g.to,all}};
  g.CmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,0,0,0,2,ou);v=g.EndCommandBuffer(cb);
  if(!v){uint64_t k0=0,k1=1;uint32_t ms=1000;VkWin32KeyedMutexAcquireReleaseInfoKHR km={VK_STRUCTURE_TYPE_WIN32_KEYED_MUTEX_ACQUIRE_RELEASE_INFO_KHR,0,1,&g.mem,&k0,&ms,1,&g.mem,&k1};VkSubmitInfo s={VK_STRUCTURE_TYPE_SUBMIT_INFO,&km,0,0,0,1,&cb};
   g.dev->v->FlushRenderingCommands(g.dev);g.dev->v->LockSubmissionQueue(g.dev);if(hdr_vk_force!=3)v=hdr_vk_force==2?VK_ERROR_DEVICE_LOST:g.QueueSubmit(g.q,1,&s,g.fence[i]);g.dev->v->ReleaseSubmissionQueue(g.dev);if(!v&&hdr_vk_force!=3){g.sent[i]=1;g.at=(i+1)%3;}}}
 if(v)goto bad;at="mutex after the copy";x=IDXGIKeyedMutex_AcquireSync(g.m,1,1000);if(x!=S_OK)goto bad;/* also when it was left by somebody who is gone */
 ID3D11DeviceContext_CopyResource(c,to,from);x=IDXGIKeyedMutex_ReleaseSync(g.m,0);if(x==S_OK)return 1;at="mutex after showing";
bad:g.failed=1;say("HDR with DXVK: a picture was not handed over (%s, Vulkan %d, Direct3D 11 %08lx): going on without HDR",at,(int)v,(long)x);return 1;}
int hdr_vk_failed(void){return g.failed;}
#endif
