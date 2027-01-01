#pragma once

#include <cstdint>

// Everything that writes into USM.exe calls this right before it writes, see modapi/patch_registry.h. kind as in usm_patch_kind:
// 1 = call, 2 = whole function, 3 = table, 4 = bytes, 5 = nop, 6 = import
extern "C" void usm_patch_note(uint32_t address, int kind, uint32_t size, uint32_t target);
