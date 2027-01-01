// Can this PC show the graphics a mod asks for? Runs in a process of its own (usm-launcher --check-graphics=...), so a broken driver cannot take the launcher with it.
// Three questions: is there a card with that version and those features of Vulkan, has it enough memory, and does the DXVK of this package start on it.
// Linux: made from graphics_win.cpp by portl.js. The third question is not asked here, DXVK native needs a window for it.

#include "platform.h"

#include <dlfcn.h>

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <utility>
#include <vector>

namespace platform {

namespace {

struct card {
    std::string name;
    double memory_mb = 0;
    bool version = false;
    bool features = false;
    bool own = false;  // a graphics card, not a part of the processor
    bool software = false;
};

card look_at(PFN_vkGetInstanceProcAddr get, VkInstance instance, VkPhysicalDevice device, uint32_t version, const std::vector<std::string> &wanted)
{
    card c;
    const auto properties = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(get(instance, "vkGetPhysicalDeviceProperties"));
    const auto memory = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(get(instance, "vkGetPhysicalDeviceMemoryProperties"));
    const auto features = reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures2>(get(instance, "vkGetPhysicalDeviceFeatures2"));
    if (properties == nullptr || memory == nullptr) {
        return c;
    }
    VkPhysicalDeviceProperties p{};
    properties(device, &p);
    c.name = p.deviceName;
    c.version = p.apiVersion >= version;
    c.own = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
    c.software = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU;
    VkPhysicalDeviceMemoryProperties m{};
    memory(device, &m);
    for (uint32_t i = 0; i < m.memoryHeapCount; ++i) {
        // A part of the processor shares the memory of the PC, whatever the heap is called
        if (!c.own || (m.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0) {
            c.memory_mb = std::max(c.memory_mb, static_cast<double>(m.memoryHeaps[i].size) / 1048576);
        }
    }
    c.features = wanted.empty();
    if (!c.version || c.features || features == nullptr || p.apiVersion < VK_API_VERSION_1_3) {  // the structures below are those of 1.3
        return c;
    }
    VkPhysicalDeviceVulkan13Features f3{};
    f3.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    VkPhysicalDeviceVulkan12Features f2{};
    f2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    f2.pNext = &f3;
    VkPhysicalDeviceFeatures2 f{};
    f.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    f.pNext = &f2;
    features(device, &f);
    const auto &g = f.features;
    const std::pair<const char *, VkBool32> known[] = {
        {"dynamicRendering", f3.dynamicRendering},
        {"synchronization2", f3.synchronization2},
        {"shaderDemoteToHelperInvocation", f3.shaderDemoteToHelperInvocation},
        {"descriptorIndexing", f2.descriptorIndexing},
        {"runtimeDescriptorArray", f2.runtimeDescriptorArray},
        {"descriptorBindingPartiallyBound", f2.descriptorBindingPartiallyBound},
        {"descriptorBindingSampledImageUpdateAfterBind", f2.descriptorBindingSampledImageUpdateAfterBind},
        {"shaderSampledImageArrayNonUniformIndexing", f2.shaderSampledImageArrayNonUniformIndexing},
        {"scalarBlockLayout", f2.scalarBlockLayout},
        {"bufferDeviceAddress", f2.bufferDeviceAddress},
        {"drawIndirectCount", f2.drawIndirectCount},
        {"timelineSemaphore", f2.timelineSemaphore},
        {"shaderClipDistance", g.shaderClipDistance},
        {"samplerAnisotropy", g.samplerAnisotropy},
        {"multiDrawIndirect", g.multiDrawIndirect},
        {"drawIndirectFirstInstance", g.drawIndirectFirstInstance},
        {"textureCompressionBC", g.textureCompressionBC},
        {"independentBlend", g.independentBlend},
        {"depthClamp", g.depthClamp},
        {"shaderInt64", g.shaderInt64},
        {"fragmentStoresAndAtomics", g.fragmentStoresAndAtomics},
        {"shaderSampledImageArrayDynamicIndexing", g.shaderSampledImageArrayDynamicIndexing},
    };
    c.features = std::all_of(wanted.begin(), wanted.end(), [&](const auto &name) {  // one we do not know counts as not there
        return std::any_of(std::begin(known), std::end(known), [&](const auto &k) { return name == k.first && k.second; });
    });
    return c;
}

}  // namespace

graphics check_graphics(const std::string &, double needed_mb, const std::string &vulkan, const std::string &features)
{
    std::vector<std::string> wanted;
    for (size_t from = 0; from < features.size();) {
        const auto to = std::min(features.find(' ', from), features.size());
        if (to > from) {
            wanted.push_back(features.substr(from, to - from));
        }
        from = to + 1;
    }
    unsigned major = 1;
    unsigned minor = 0;
    std::sscanf(vulkan.c_str(), "%u.%u", &major, &minor);
    const uint32_t version = VK_MAKE_API_VERSION(0, major, minor, 0);
    graphics out;
    out.what = graphics::no_vulkan;
    void *library = dlopen("libvulkan.so.1", RTLD_NOW);
    const auto get = library != nullptr ? reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library, "vkGetInstanceProcAddr")) : nullptr;
    const auto create = get != nullptr ? reinterpret_cast<PFN_vkCreateInstance>(get(nullptr, "vkCreateInstance")) : nullptr;
    if (create == nullptr) {
        return out;
    }
    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    info.pApplicationInfo = &app;
    VkInstance instance = nullptr;
    if (create(&info, nullptr, &instance) != VK_SUCCESS) {
        return out;
    }
    const auto list = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(get(instance, "vkEnumeratePhysicalDevices"));
    uint32_t count = 0;
    if (list == nullptr || list(instance, &count, nullptr) != VK_SUCCESS || count == 0) {
        return out;
    }
    std::vector<VkPhysicalDevice> devices(count);
    list(instance, &count, devices.data());
    std::vector<card> cards;
    for (uint32_t i = 0; i < count; ++i) {
        if (auto c = look_at(get, instance, devices[i], version, wanted); !c.software || std::getenv("USM_SOFTWARE_VULKAN") != nullptr) {
            cards.push_back(c);
        }
    }
    if (cards.empty()) {
        return out;
    }
    // The one the game would take: what can do it first, then a real card
    std::stable_sort(cards.begin(), cards.end(), [](const card &a, const card &b) { return std::pair{a.version && a.features, a.own} > std::pair{b.version && b.features, b.own}; });
    const auto &best = cards.front();
    out.name = best.name;
    out.memory_mb = best.memory_mb;
    out.what = !best.version || !best.features ? graphics::too_old
               : best.memory_mb < needed_mb    ? graphics::little_memory
                                               : graphics::good;
    return out;
}

}  // namespace platform
