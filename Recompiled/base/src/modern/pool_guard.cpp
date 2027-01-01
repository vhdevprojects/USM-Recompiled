// Fixed tables of the original without a check of their size. All of them hold what moves or falls in one step, so
// more traffic, people, waves of enemies and bosses fill them:
//  - 9 loose bodies (0x00923820): the tenth wrote to address 0x2130 in 0x005A576D
//  - 16 KB of scratch memory (0x00538D10): about 135 colliding movers ran over its end in 0x00604A90
//  - 200 candidates and 24 spheres of the collision of a step in 0x0053F2A0
//  - 300 movers on the stack of 0x00605470

#include "pool_guard.h"

#include "code_patch.h"
#include "controller_ini.h"
#include "variable.h"

#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>

namespace {

constexpr int BODY_LIMIT = 9;
constexpr uint32_t BODIES_IN_USE = 0x009363AC;
constexpr uint32_t RUNS_LOOSE = 0x80000;  // flag at +0xC of the physical interface

constexpr uint32_t SCRATCH_SIZE = 0x40000;
constexpr uint32_t CANDIDATES = 2400;  // of 12 bytes
constexpr uint32_t SPHERES = 512;      // of 16 bytes, their number follows directly
constexpr int MOVER_LIMIT = 300;
constexpr uint32_t NEXT_MOVER = 0x15C;
constexpr uint32_t FREE_MOVERS = 0x00922450;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Pools] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

struct change {
    uint32_t address;
    uint8_t size;
    uint8_t original[10];
    uint8_t operand;  // place of the number that is replaced
    uint32_t value;
};

// All or nothing: a table and the places that use it belong together
template <size_t COUNT>
bool apply(const char *name, const change (&list)[COUNT])
{
    for (const auto &item : list) {
        if (std::memcmp(reinterpret_cast<const void *>(item.address), item.original, item.size) != 0) {
            log_line("%s: unknown code at 0x%08X, left as it is", name, static_cast<unsigned>(item.address));
            return false;
        }
    }
    for (const auto &item : list) {
        if (!code_patch::write(item.address + item.operand, &item.value, sizeof(item.value))) {
            log_line("%s: could not write 0x%08X", name, static_cast<unsigned>(item.address));
            return false;
        }
    }
    return true;
}

constexpr change SCRATCH[] = {
    {0x00538D38, 5, {0x68, 0x00, 0x40, 0x00, 0x00}, 1, SCRATCH_SIZE},
    {0x00538D51, 10, {0xC7, 0x05, 0x24, 0xC7, 0x95, 0x00, 0x00, 0x40, 0x00, 0x00}, 6, SCRATCH_SIZE},
};

// Both lie in the scratch memory, sizes with the rounding of its allocator: lea esi, [edx + size - 1]
constexpr uint32_t CANDIDATE_BYTES = CANDIDATES * 12 - 1;
constexpr uint32_t SPHERE_COUNT = SPHERES * 16;
constexpr uint32_t SPHERE_BYTES = SPHERE_COUNT + 4 - 1;
constexpr change COLLISION[] = {
    {0x0053F420, 6, {0x8D, 0xB2, 0x5F, 0x09, 0x00, 0x00}, 2, CANDIDATE_BYTES},
    {0x0053FB1E, 6, {0x8D, 0xB2, 0x5F, 0x09, 0x00, 0x00}, 2, CANDIDATE_BYTES},
    {0x0053F5CE, 6, {0x8D, 0xB2, 0x83, 0x01, 0x00, 0x00}, 2, SPHERE_BYTES},
    {0x0053FB07, 6, {0x8D, 0xB2, 0x83, 0x01, 0x00, 0x00}, 2, SPHERE_BYTES},
    {0x0053F5E9, 5, {0xB9, 0x18, 0x00, 0x00, 0x00}, 1, SPHERES},
    {0x0053F601, 6, {0x89, 0xAE, 0x80, 0x01, 0x00, 0x00}, 2, SPHERE_COUNT},
    {0x0053F668, 6, {0x8B, 0x86, 0x80, 0x01, 0x00, 0x00}, 2, SPHERE_COUNT},
    {0x0053F6D1, 6, {0x8B, 0x88, 0x80, 0x01, 0x00, 0x00}, 2, SPHERE_COUNT},
    {0x0053FAB0, 6, {0x8B, 0x88, 0x80, 0x01, 0x00, 0x00}, 2, SPHERE_COUNT},
    {0x0053FAD6, 6, {0x8B, 0x88, 0x80, 0x01, 0x00, 0x00}, 2, SPHERE_COUNT},
    {0x0053FAE0, 6, {0x89, 0x88, 0x80, 0x01, 0x00, 0x00}, 2, SPHERE_COUNT},
};

template <typename T>
T &at(void *object, uint32_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

// The list of the movers of this step, cut behind the last one the stack of the caller has room for
void *__cdecl movers_of_step(float seconds, const void *filter)
{
    void *first = reinterpret_cast<void *(__cdecl *)(float, const void *)>(0x0053F2A0)(seconds, filter);

    void *last = first;
    for (int i = 1; last != nullptr && i < MOVER_LIMIT; ++i) {
        last = at<void *>(last, NEXT_MOVER);
    }
    if (last == nullptr) {
        return first;
    }

    void *rest = at<void *>(last, NEXT_MOVER);
    at<void *>(last, NEXT_MOVER) = nullptr;
    int left_out = 0;
    while (rest != nullptr) {
        void *next = at<void *>(rest, NEXT_MOVER);
        // As at 0x00605521: what lies in the scratch memory goes with it
        if (!reinterpret_cast<bool(__cdecl *)(void *)>(0x00512730)(rest)) {
            at<void *>(rest, 0) = var<void *>(FREE_MOVERS);
            var<void *>(FREE_MOVERS) = rest;
        }
        rest = next;
        ++left_out;
    }

    static int s_reports = 0;
    if (left_out > 0 && s_reports < 10) {
        ++s_reports;
        log_line("%d movers more than %d in one step, without collision this time", left_out, MOVER_LIMIT);
    }
    return first;
}

}  // namespace

// 0x004F2460, start of a loose body. 1 = leave it out
extern "C" [[gnu::used]] int __cdecl pool_guard_bodies_full(void *physics)
{
    if (var<int>(BODIES_IN_USE) < BODY_LIMIT || (at<uint32_t>(physics, 0xC) & RUNS_LOOSE) != 0) {
        return 0;
    }

    static int s_reports = 0;
    if (s_reports < 10) {
        ++s_reports;
        log_line("all %d loose bodies in use, one more left out", BODY_LIMIT);
    }
    return 1;
}

[[gnu::naked]] void start_body()
{
    asm("push ecx\n\t"
        "push ecx\n\t"
        "call _pool_guard_bodies_full\n\t"
        "add esp, 4\n\t"
        "pop ecx\n\t"
        "test eax, eax\n\t"
        "jne 1f\n\t"
        "push 0xFFFFFFFF\n\t"
        "push 0x0082F174\n\t"
        "push 0x004F2467\n\t"
        "ret\n\t"
        "1:\n\t"
        "ret 4");
}

void pool_guard_patch()
{
    apply("scratch memory", SCRATCH);
    // 37 KB of it, so only with the larger one
    if (var<uint32_t>(0x00538D39) == SCRATCH_SIZE) {
        apply("collision of a step", COLLISION);
    }

    constexpr uint8_t MOVERS_CALL[] = {0xE8, 0x04, 0x9E, 0xF3, 0xFF};
    if (std::memcmp(reinterpret_cast<const void *>(0x00605497), MOVERS_CALL, sizeof(MOVERS_CALL)) == 0) {
        code_patch::call(0x00605497, &movers_of_step);
    } else {
        log_line("movers of a step: unknown code, not guarded");
    }

    constexpr uint8_t START[] = {0x6A, 0xFF, 0x68, 0x74, 0xF1, 0x82, 0x00};
    if (std::memcmp(reinterpret_cast<const void *>(0x004F2460), START, sizeof(START)) == 0) {
        uint8_t code[sizeof(START)] = {0xE9, 0, 0, 0, 0, 0x90, 0x90};
        const uint32_t distance = reinterpret_cast<uint32_t>(&start_body) - 0x004F2460 - 5;
        std::memcpy(code + 1, &distance, sizeof(distance));
        code_patch::write(0x004F2460, code, sizeof(code));
    } else {
        log_line("loose bodies: unknown code, not guarded");
    }
}
