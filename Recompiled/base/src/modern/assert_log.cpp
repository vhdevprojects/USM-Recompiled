#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "assert.h"

namespace {

void write(const char *kind, const char *expression, const char *file, int line)
{
    char path[MAX_PATH];
    const auto size = GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (size == 0 || size >= MAX_PATH - 20) {
        return;
    }

    if (auto *slash = std::strrchr(path, '\\')) {
        std::strcpy(slash + 1, "usm_asserts.log");
    }

    if (FILE *log = std::fopen(path, "a")) {
        std::fprintf(log, "%10lu %s %s:%d  %s\n", GetTickCount(), kind, file, line, expression);
        std::fclose(log);
    }
}

}  // namespace

extern "C" void usm_log_note(const char *text)
{
    write("note", text, "", 0);
}

extern "C" void usm_assert_failed(const char *expression, const char *file, int line)
{
    static struct {
        const char *file;
        int line;
    } s_seen[256];
    static volatile LONG s_count = 0;

    const auto count = s_count;
    for (LONG i = 0; i < count && i < 256; ++i) {
        if (s_seen[i].line == line && s_seen[i].file == file) {
            return;
        }
    }

    const auto slot = InterlockedIncrement(&s_count) - 1;
    if (slot >= 256) {
        s_count = 256;
        return;
    }

    s_seen[slot] = {file, line};
    write("failed", expression, file, line);
}

extern "C" void usm_assert_stop(const char *expression, const char *file, int line)
{
    write("STOP", expression, file, line);
    char text[1024];
    std::snprintf(text, sizeof(text), "%s\n%s:%d", expression, file, line);
    MessageBoxA(nullptr, text, "OpenUSM: part of the program not implemented", MB_ICONERROR | MB_TASKMODAL);
    TerminateProcess(GetCurrentProcess(), 3);
    std::abort();
}
