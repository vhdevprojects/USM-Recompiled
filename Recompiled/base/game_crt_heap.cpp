// Routes every allocation of the proxy DLL to the heap of the game's own C
// runtime. Must only be linked into the DLL, see src/crt_heap.h.

#include "crt_heap.h"

#include <new>

// Aliases of the msvcr71.dll exports, declared in game_crt_heap.def.
extern "C" {
void *game_crt_malloc(std::size_t size);
void *game_crt_realloc(void *ptr, std::size_t size);
void game_crt_free(void *ptr);
void *game_crt_aligned_malloc(std::size_t size, std::size_t alignment);
void game_crt_aligned_free(void *ptr);
std::size_t game_crt_msize(void *ptr);
}

namespace crt_heap {

void *malloc(std::size_t size)
{
    return game_crt_malloc(size);
}

void *realloc(void *ptr, std::size_t size)
{
    return game_crt_realloc(ptr, size);
}

void free(void *ptr)
{
    game_crt_free(ptr);
}

void *aligned_malloc(std::size_t size, std::size_t alignment)
{
    return game_crt_aligned_malloc(size, alignment);
}

void aligned_free(void *ptr)
{
    game_crt_aligned_free(ptr);
}

std::size_t msize(void *ptr)
{
    return game_crt_msize(ptr);
}

}  // namespace crt_heap

// The remaining non-aligned forms (array, nothrow) forward to these.
void *operator new(std::size_t size)
{
    void *ptr = game_crt_malloc(size != 0 ? size : 1);
    if (ptr == nullptr) {
        throw std::bad_alloc{};
    }

    return ptr;
}

void operator delete(void *ptr) noexcept
{
    game_crt_free(ptr);
}

void operator delete(void *ptr, std::size_t) noexcept
{
    game_crt_free(ptr);
}
