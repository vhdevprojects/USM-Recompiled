// The parts of DXVK's d3d9_interfaces.h (3.2.1, zlib licence) that the bridge uses
#pragma once
#include <d3d9.h>
#include <vulkan/vulkan.h>
struct ID3D9VkInteropTexture : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetVulkanImageInfo(VkImage*, VkImageLayout*, VkImageCreateInfo*) = 0;
};
struct ID3D9VkInteropDevice : public IUnknown {
    virtual void STDMETHODCALLTYPE GetVulkanHandles(VkInstance*, VkPhysicalDevice*, VkDevice*) = 0;
    virtual void STDMETHODCALLTYPE GetSubmissionQueue(VkQueue*, uint32_t* index, uint32_t* family) = 0;
    virtual void STDMETHODCALLTYPE TransitionTextureLayout(ID3D9VkInteropTexture*, const VkImageSubresourceRange*, VkImageLayout, VkImageLayout) = 0;
    virtual void STDMETHODCALLTYPE FlushRenderingCommands() = 0;
    virtual void STDMETHODCALLTYPE LockSubmissionQueue() = 0;
    virtual void STDMETHODCALLTYPE ReleaseSubmissionQueue() = 0;
    virtual void STDMETHODCALLTYPE LockDevice() = 0;
    virtual void STDMETHODCALLTYPE UnlockDevice() = 0;
    virtual bool STDMETHODCALLTYPE WaitForResource(IDirect3DResource9*, DWORD) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateImage(const void*, IDirect3DResource9**) = 0;
};
// Only in our own build (dxvk-patch\): the function records into DXVK's own submission, on its command thread and in order; the game's thread does not wait
struct ID3D9VkInteropQueue : public IUnknown {
    virtual void STDMETHODCALLTYPE EmitExternal(void (*function)(void*, VkCommandBuffer, const VkImage*, const VkImageLayout*), void* argument, UINT textures, ID3D9VkInteropTexture**, const VkImageLayout*) = 0;
};
static const GUID IID_InteropTexture = {0xd56344f5, 0x8d35, 0x46fd, {0x80, 0x6d, 0x94, 0xc3, 0x51, 0xb4, 0x72, 0xc1}};
static const GUID IID_InteropDevice = {0x2eaa4b89, 0x0107, 0x4bdb, {0x87, 0xf7, 0x0f, 0x54, 0x1c, 0x49, 0x3c, 0xe0}};
static const GUID IID_InteropQueue = {0x5b1f0a52, 0x7c3e, 0x4d0a, {0x9b, 0x1e, 0x21, 0x5e, 0x66, 0x0c, 0x4a, 0x71}};
