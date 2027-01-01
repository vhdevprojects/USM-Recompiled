#include "crt_heap.h"

#include <cstdlib>
#include <malloc.h>

namespace crt_heap {

void *malloc(std::size_t size)
{
    return ::malloc(size);
}

void *realloc(void *ptr, std::size_t size)
{
    return ::realloc(ptr, size);
}

void free(void *ptr)
{
    ::free(ptr);
}

void *aligned_malloc(std::size_t size, std::size_t alignment)
{
    return ::_aligned_malloc(size, alignment);
}

void aligned_free(void *ptr)
{
    ::_aligned_free(ptr);
}

std::size_t msize(void *ptr)
{
    return ::_msize(ptr);
}

}  // namespace crt_heap
