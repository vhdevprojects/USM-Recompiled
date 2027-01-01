// Pipelines are built by a few threads of low priority while the files are read, and kept in a file of their own (pipelines.bin).
// Head of the file: driver, card, driver version, a sum over all shaders, length and sum of what follows. Anything else there: start empty.
#include "vk.h"
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <thread>
Opening opening;
static double clock_() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static uint64_t sum(const void* p, size_t n, uint64_t h = 14695981039346656037ull) { auto* b = (const uint8_t*)p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull; return h; }
static bool read(const std::string& f, std::vector<uint8_t>& v) { FILE* h = fopen(usm_over(f).c_str(), "rb"); if (!h) return false; fseek(h, 0, SEEK_END); long n = ftell(h); fseek(h, 0, SEEK_SET); v.resize(n > 0 ? n : 0); bool ok = fread(v.data(), 1, v.size(), h) == v.size(); fclose(h); return ok; }
struct Head { char magic[8]; uint8_t driver[16]; uint32_t vendor, card, version, zero; uint64_t shaders, size, check; };
struct Gpu::Pipes {
    struct Job { VkPipeline* to; bool comp; std::string name; GP g; uint64_t size; };
    std::mutex m; std::condition_variable more, idle; std::vector<Job> jobs; std::vector<std::thread> th; int busy = 0, made = 0, hits = 0; bool end = false; std::string error, slowest; double slow = 0, waited = 0; VkPipelineCache cache = 0; Head head{}; size_t was = 0; std::string file;
};
void Gpu::pipes(const char* folder) {
    if (work) return; work = std::make_shared<Pipes>(); Pipes& w = *work; Head& h = w.head; memcpy(h.magic, "PIPES001", 8);
    VkPhysicalDeviceIDProperties id{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES}; VkPhysicalDeviceProperties2 pr{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &id}; vkGetPhysicalDeviceProperties2(pd, &pr); memcpy(h.driver, id.driverUUID, 16); h.vendor = pr.properties.vendorID; h.card = pr.properties.deviceID; h.version = pr.properties.driverVersion;
    std::vector<std::string> names; WIN32_FIND_DATAA fd; HANDLE q_ = FindFirstFileA((root + "spv/*.spv").c_str(), &fd); if (q_ != INVALID_HANDLE_VALUE) { do names.push_back(fd.cFileName); while (FindNextFileA(q_, &fd)); FindClose(q_); } std::sort(names.begin(), names.end());
    h.shaders = 14695981039346656037ull; std::vector<uint8_t> b; for (auto& n : names) if (read(root + "spv/" + n, b)) h.shaders = sum(b.data(), b.size(), sum(n.data(), n.size(), h.shaders));
    VkPipelineCacheCreateInfo ci{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO}; if (folder && *folder) { w.file = folder; if (w.file.back() != '/' && w.file.back() != '\\') w.file += '/'; w.file += "pipelines.bin";
        if (read(w.file, b) && b.size() > sizeof(Head)) { Head o; memcpy(&o, b.data(), sizeof o); size_t n = b.size() - sizeof(Head); if (!memcmp(&o, &h, offsetof(Head, size)) && o.size == n && o.check == sum(b.data() + sizeof(Head), n)) ci.initialDataSize = w.was = n, ci.pInitialData = b.data() + sizeof(Head); } }
    if (vkCreatePipelineCache(dev, &ci, 0, &w.cache) != VK_SUCCESS) { ci.initialDataSize = w.was = 0; ci.pInitialData = nullptr; if (vkCreatePipelineCache(dev, &ci, 0, &w.cache) != VK_SUCCESS) w.cache = 0; }
    int n = std::clamp((int)std::thread::hardware_concurrency() / 2, 1, 6); for (int i = 0; i < n; i++) w.th.emplace_back([this, &w] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); std::unique_lock<std::mutex> l(w.m); for (;;) {
        w.more.wait(l, [&] { return w.end || !w.jobs.empty(); }); if (w.end) return; /* the largest first: it decides how long all of it takes */ size_t k = 0; for (size_t j = 1; j < w.jobs.size(); j++) if (w.jobs[j].size > w.jobs[k].size) k = j; Pipes::Job j = std::move(w.jobs[k]); w.jobs.erase(w.jobs.begin() + k); w.busy++; l.unlock();
        VkPipeline p = 0; bool hit = false; std::string bad; double t = clock_(); try { p = j.comp ? compute_(j.name, w.cache, hit) : graphics_(j.g, w.cache, hit); } catch (const std::exception& e) { bad = e.what(); } t = clock_() - t;
        l.lock(); if (p) *j.to = p, madeP.push_back(p); if (!bad.empty() && w.error.empty()) w.error = bad; w.made++; w.hits += hit; if (t > w.slow) w.slow = t, w.slowest = j.name; opening.done++; w.busy--; if (w.jobs.empty() && !w.busy) w.idle.notify_all(); } });
}
void Gpu::later(VkPipeline& to, bool comp, const std::string& name, const GP& g) {
    if (!work) pipes(nullptr); auto size = [&](const std::string& n) -> uint64_t { WIN32_FILE_ATTRIBUTE_DATA a; return !n.empty() && GetFileAttributesExA(usm_over(root + "spv/" + n + ".spv").c_str(), GetFileExInfoStandard, &a) ? a.nFileSizeLow : 0; };
    Pipes::Job j{&to, comp, name, g, comp ? size(name) : size(g.vs) + size(g.fs)}; opening.all++; { std::lock_guard<std::mutex> l(work->m); work->jobs.push_back(std::move(j)); waiting = true; } work->more.notify_one();
}
void Gpu::ready() {
    if (!waiting) return; double t = clock_(); std::unique_lock<std::mutex> l(work->m); work->idle.wait(l, [&] { return work->jobs.empty() && !work->busy; }); waiting = false; work->waited += clock_() - t; if (!work->error.empty()) { std::string e = work->error; l.unlock(); fatal(e.c_str()); }
}
void Gpu::keep() {
    if (!work || work->file.empty() || !work->cache || waiting) return; Pipes& w = *work; size_t n = 0; if (vkGetPipelineCacheData(dev, w.cache, &n, 0) != VK_SUCCESS || !n || n == w.was) return; std::vector<uint8_t> b(n); if (vkGetPipelineCacheData(dev, w.cache, &n, b.data()) != VK_SUCCESS) return;
    Head h = w.head; h.size = n; h.check = sum(b.data(), n); std::string t = w.file + ".new"; FILE* f = fopen(t.c_str(), "wb"); if (!f) return; bool ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(b.data(), 1, n, f) == n; ok = !fclose(f) && ok; if (ok && MoveFileExA(t.c_str(), w.file.c_str(), MOVEFILE_REPLACE_EXISTING)) w.was = n; else DeleteFileA(t.c_str());
}
void Gpu::unpipe() { // before the device goes away
    if (!work) return; { std::lock_guard<std::mutex> l(work->m); work->end = true; work->jobs.clear(); } work->more.notify_all(); for (auto& t : work->th) t.join(); waiting = false; keep(); if (work->cache) vkDestroyPipelineCache(dev, work->cache, 0); work.reset();
}
std::string Gpu::told(double all) {
    if (!work) return ""; char b[480]; Pipes& w = *work; snprintf(b, 480, "opened in %.2f s: %d pipelines, %d from the file, slowest %s %.2f s, waited %.2f s for them; files %.0f MB; uploads %.0f MB in %.2f s", all, w.made, w.hits, w.slowest.c_str(), w.slow, w.waited, opening.read / 1048576., opening.sent / 1048576., opening.sending / 1e6); return b;
}
