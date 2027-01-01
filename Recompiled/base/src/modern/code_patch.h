#pragma once

#include <windows.h>

#include <cstdint>
#include <cstring>

#include "../modapi/patch_registry.h"

// Changes code or tables of the game at any time, also after the start when they are protected again.
// Only from the main thread and never in a function that is running.
namespace code_patch {

inline bool write(uint32_t address, const void *data, uint32_t size, int kind = 4)  // usm_patch_kind, 4 = bytes
{
    DWORD old = 0;
    auto *at = reinterpret_cast<void *>(address);
    if (VirtualProtect(at, size, PAGE_EXECUTE_READWRITE, &old) == 0) {
        return false;
    }
    usm_patch_note(address, kind, size, 0);
    std::memcpy(at, data, size);
    VirtualProtect(at, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, size);
    return true;
}

template <typename Func>
bool call(uint32_t address, Func function)
{
    uint8_t code[5] = {0xE8};
    const uint32_t distance = reinterpret_cast<uint32_t>(function) - address - 5;
    std::memcpy(code + 1, &distance, 4);
    return write(address, code, sizeof(code), 1);
}

template <typename T>
bool pointer(uint32_t address, T target)
{
    const auto value = reinterpret_cast<uint32_t>(target);
    return write(address, &value, sizeof(value), address >= 0x0086F000 ? 3 : 4);
}

}  // namespace code_patch
