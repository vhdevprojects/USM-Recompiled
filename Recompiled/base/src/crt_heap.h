#pragma once

#include <cstddef>

// Heap functions of the C runtime that owns the game's memory.
//
// Objects are shared between our code and the original executable, so memory
// allocated on one side is regularly released on the other. The executable uses
// the heap of msvcr71.dll, which differs from the heap of the runtime this
// project is linked with. The proxy DLL therefore provides its own definitions
// of these functions (see game_crt_heap.cpp), while tests and standalone builds
// use the defaults from crt_heap.cpp.
namespace crt_heap {

void *malloc(std::size_t size);

void *realloc(void *ptr, std::size_t size);

void free(void *ptr);

void *aligned_malloc(std::size_t size, std::size_t alignment);

void aligned_free(void *ptr);

std::size_t msize(void *ptr);

}  // namespace crt_heap
