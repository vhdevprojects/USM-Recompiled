// The few things the renderer and the bridge take from windows.h, for Linux. Lies before the types of DXVK native in the list of folders; the sources of the renderer stay as they are
#pragma once
#include_next <windows.h>
#undef small
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <string>
#include <vector>
static inline void Sleep(unsigned ms) { if (!ms) { sched_yield(); return; } timespec t{(time_t)(ms / 1000), (long)(ms % 1000) * 1000000}; nanosleep(&t, nullptr); }
// Windows does not care about capitals in names, Linux does: the path as it is, or else with the capitals the disk has
static inline std::string real_path(const char* p)
{
    if (!access(p, F_OK)) return p;
    std::string out = p[0] == '/' ? "/" : "", rest = p;
    for (size_t at = 0; at < rest.size();) {
        const size_t e = std::min(rest.find('/', at), rest.size()); const std::string n = rest.substr(at, e - at); at = e + 1; if (n.empty()) continue;
        std::string hit = n; if (access((out + n).c_str(), F_OK)) if (DIR* d = opendir(out.empty() ? "." : out.c_str())) { while (dirent* f = readdir(d)) if (!strcasecmp(f->d_name, n.c_str())) { hit = f->d_name; break; } closedir(d); }
        out += hit; if (e < rest.size()) out += '/';
    }
    return out;
}
// clock
static inline int QueryPerformanceFrequency(LARGE_INTEGER* f) { f->QuadPart = 1000000000; return 1; }
static inline int QueryPerformanceCounter(LARGE_INTEGER* c) { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); c->QuadPart = (int64_t)t.tv_sec * 1000000000 + t.tv_nsec; return 1; }
// A thread that may wait: nice 5 is allowed for everybody. Linux has it for each thread
#define THREAD_PRIORITY_BELOW_NORMAL 5
static inline int GetCurrentThread() { return (int)syscall(SYS_gettid); }
static inline int SetThreadPriority(int thread, int nice) { return setpriority(PRIO_PROCESS, (id_t)thread, nice) == 0; }
// libraries
static inline HMODULE LoadLibraryA(const char* n) { return (HMODULE)dlopen(!strcmp(n, "vulkan-1.dll") ? "libvulkan.so.1" : n, RTLD_NOW | RTLD_LOCAL); }
static inline void* GetProcAddress(HMODULE l, const char* n) { return l ? dlsym((void*)l, n) : nullptr; }
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 4
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 2
static inline int GetModuleHandleExA(unsigned, const char* address, HMODULE* out) { Dl_info i; *out = dladdr((const void*)address, &i) ? (HMODULE)dlopen(i.dli_fname, RTLD_NOW | RTLD_NOLOAD) : nullptr; return *out != nullptr; }
static inline unsigned GetLastError() { return 0; }
// a file read through a mapping. The handle is the number of the file + 1
#define GENERIC_READ 0
#define FILE_SHARE_READ 0
#define OPEN_EXISTING 0
#define PAGE_READONLY 0
#define FILE_MAP_READ 0
#ifndef INVALID_HANDLE_VALUE
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#endif
static inline HANDLE CreateFileA(const char* p, int, int, void*, int, int, void*) { const int f = open(real_path(p).c_str(), O_RDONLY | O_CLOEXEC); return f < 0 ? INVALID_HANDLE_VALUE : (HANDLE)(intptr_t)(f + 1); }
static inline int GetFileSizeEx(HANDLE h, LARGE_INTEGER* n) { struct stat s; n->QuadPart = fstat((int)(intptr_t)h - 1, &s) ? 0 : s.st_size; return 1; }
static inline HANDLE CreateFileMappingA(HANDLE h, void*, int, int, int, void*) { const int f = dup((int)(intptr_t)h - 1); return f < 0 ? nullptr : (HANDLE)(intptr_t)(f + 1); }
static inline void* MapViewOfFile(HANDLE h, int, int, int, int) { LARGE_INTEGER n; GetFileSizeEx(h, &n); void* p = n.QuadPart ? mmap(nullptr, (size_t)n.QuadPart, PROT_READ, MAP_PRIVATE, (int)(intptr_t)h - 1, 0) : MAP_FAILED; return p == MAP_FAILED ? nullptr : p; }
static inline int CloseHandle(HANDLE h) { return close((int)(intptr_t)h - 1) == 0; }
static inline int UnmapViewOfFile(const void*) { return 0; }  // would need the size: see ports.js
// "folder/*.end", sorted by name
struct WIN32_FIND_DATAA { char cFileName[256]; unsigned nFileSizeLow, nFileSizeHigh, dwFileAttributes; };
struct find_list { std::vector<std::string> names; size_t at = 0; };
static inline int FindNextFileA(HANDLE h, WIN32_FIND_DATAA* d) { auto& l = *(find_list*)h; if (l.at >= l.names.size()) return 0; memset(d, 0, sizeof *d); snprintf(d->cFileName, sizeof d->cFileName, "%s", l.names[l.at++].c_str()); return 1; }
static inline int FindClose(HANDLE h) { delete (find_list*)h; return 1; }
static inline HANDLE FindFirstFileA(const char* pattern, WIN32_FIND_DATAA* d)
{
    const std::string p = pattern; const size_t s = p.rfind('/'); const std::string end = p.substr(p.rfind('*') + 1); auto* l = new find_list; DIR* f = opendir(real_path(p.substr(0, s + 1).c_str()).c_str());
    for (dirent* e; f && (e = readdir(f));) { const std::string n = e->d_name; if (n[0] != '.' && n.size() >= end.size() && !strcasecmp(n.c_str() + n.size() - end.size(), end.c_str())) l->names.push_back(n); }
    if (f) closedir(f); std::sort(l->names.begin(), l->names.end(), [](const std::string& a, const std::string& b) { return strcasecmp(a.c_str(), b.c_str()) < 0; }); /* as NTFS lists them */ if (FindNextFileA((HANDLE)l, d)) return (HANDLE)l; delete l; return INVALID_HANDLE_VALUE;
}
struct FILETIME_ { unsigned dwLowDateTime, dwHighDateTime; };
struct WIN32_FILE_ATTRIBUTE_DATA { unsigned nFileSizeLow, nFileSizeHigh; FILETIME_ ftLastWriteTime; };
#define GetFileExInfoStandard 0
static inline int GetFileAttributesExA(const char* p, int, WIN32_FILE_ATTRIBUTE_DATA* a) { struct stat s; if (stat(real_path(p).c_str(), &s)) return 0; a->nFileSizeLow = (unsigned)s.st_size; a->nFileSizeHigh = (unsigned)((uint64_t)s.st_size >> 32); const uint64_t t = ((uint64_t)s.st_mtim.tv_sec + 11644473600ull) * 10000000 + s.st_mtim.tv_nsec / 100; a->ftLastWriteTime = {(unsigned)t, (unsigned)(t >> 32)}; return 1; }
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define MOVEFILE_REPLACE_EXISTING 1
static inline int MoveFileExA(const char* a, const char* b, int) { return rename(a, b) == 0; }
static inline int DeleteFileA(const char* p) { return unlink(p) == 0; }
struct IO_COUNTERS { uint64_t ReadOperationCount, WriteOperationCount, OtherOperationCount, ReadTransferCount, WriteTransferCount, OtherTransferCount; };
static inline HANDLE GetCurrentProcess() { return nullptr; }
static inline int GetProcessIoCounters(HANDLE, IO_COUNTERS* c) { memset(c, 0, sizeof *c); unsigned long long v; FILE* f = fopen("/proc/self/io", "r"); if (!f) return 0; if (fscanf(f, "rchar: %llu", &v) == 1) c->ReadTransferCount = v; fclose(f); return 1; }
#define FILE_ATTRIBUTE_DIRECTORY 16
#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES 0xffffffffu
#endif
static inline unsigned GetFileAttributesA(const char* p) { struct stat s; return stat(p, &s) ? INVALID_FILE_ATTRIBUTES : S_ISDIR(s.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 128; }
struct PROCESS_MEMORY_COUNTERS { unsigned cb; size_t PeakWorkingSetSize, WorkingSetSize, PagefileUsage, PeakPagefileUsage; };
static inline int GetProcessMemoryInfo(HANDLE, PROCESS_MEMORY_COUNTERS* m, unsigned) { rusage r; getrusage(RUSAGE_SELF, &r); memset(m, 0, sizeof *m); m->PeakWorkingSetSize = m->WorkingSetSize = m->PagefileUsage = m->PeakPagefileUsage = (size_t)r.ru_maxrss * 1024; return 1; }
#define IDLE_PRIORITY_CLASS 19
static inline int SetPriorityClass(HANDLE, int nice) { return setpriority(PRIO_PROCESS, 0, nice) == 0; }
static inline int CompareFileTime(const FILETIME_* a, const FILETIME_* b) { const uint64_t x = (uint64_t)a->dwHighDateTime << 32 | a->dwLowDateTime, y = (uint64_t)b->dwHighDateTime << 32 | b->dwLowDateTime; return x < y ? -1 : x > y; }
#ifdef CASE_FREE
#define fopen(p, m) fopen(real_path(p).c_str(), m)
#endif
