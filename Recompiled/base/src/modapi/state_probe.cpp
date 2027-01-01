#include "state_probe.h"

#include "modern/controller_ini.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

DWORD g_wait = 0;

// File: base address of the DLL, then for each section address, size, bytes
void write(const char *name)
{
    HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(&g_wait), &self);
    const auto base = reinterpret_cast<const uint8_t *>(self);
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
    const auto *section = IMAGE_FIRST_SECTION(nt);
    FILE *file = std::fopen((modern_ini::exe_dir() + name).c_str(), "wb");
    if (file == nullptr) {
        return;
    }
    const uint32_t head[2] = {reinterpret_cast<uint32_t>(base), nt->OptionalHeader.ImageBase};
    std::fwrite(head, 1, sizeof(head), file);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (std::memcmp(section->Name, ".data\0", 6) == 0 || std::memcmp(section->Name, ".bss\0", 5) == 0) {
            const uint32_t part[2] = {section->VirtualAddress, section->Misc.VirtualSize};
            std::fwrite(part, 1, sizeof(part), file);
            std::fwrite(base + section->VirtualAddress, 1, section->Misc.VirtualSize, file);
        }
    }
    std::fclose(file);
}

DWORD WINAPI later(void *)
{
    Sleep(g_wait);
    write("state_after.bin");
    return 0;
}

}  // namespace

namespace state_probe {

void start()
{
    char seconds[16]{};
    if (GetEnvironmentVariableA("USM_STATE_PROBE", seconds, sizeof(seconds)) == 0) {
        return;
    }
    g_wait = static_cast<DWORD>(std::atoi(seconds)) * 1000;
    write("state_before.bin");
    if (const HANDLE thread = CreateThread(nullptr, 0, later, nullptr, 0, nullptr); thread != nullptr) {
        CloseHandle(thread);
    }
}

}  // namespace state_probe
