#pragma once

#include <cstddef>
#include <cstdint>

// The numbers of the recorded and choreographed moves stand in files of the mod (characters/moves/*.bin) and not in the
// program: "USMM", number of bytes, checksum (FNV-1a), then the arrays one after the other.
namespace motion_data {

struct part {
    void *to;
    size_t bytes;
};

// false: the file is missing or does not fit, the arrays are not touched. Whoever needs them stays off then
bool load(const char *name, const part *parts, size_t count);

template <size_t N>
bool load(const char *name, const part (&parts)[N])
{
    return load(name, parts, N);
}

}  // namespace motion_data
