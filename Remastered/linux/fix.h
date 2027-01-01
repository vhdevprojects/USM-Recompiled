// what bridge.cpp uses of windows.h beside the types; for Linux
#pragma once
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
// settings of the rooms ([Remastered] Interiors, 0.9.2)
#include <stdio.h>
#include <stdlib.h>
static inline int _putenv_s(const char* name, const char* value) { return setenv(name, value, 1); }
static inline int GetPrivateProfileIntA(const char* section, const char* key, int standard, const char* file) {
    FILE* f = fopen(file, "r"); if (!f) return standard;
    char line[1024]; bool in = false; int found = standard; const size_t s = strlen(section), k = strlen(key);
    while (fgets(line, sizeof line, f)) {
        const char* p = line; while (*p == ' ' || *p == '\t') ++p;
        if (*p == '[') { in = !strncasecmp(p + 1, section, s) && p[1 + s] == ']'; continue; }
        if (!in || strncasecmp(p, key, k)) continue;
        p += k; while (*p == ' ' || *p == '\t') ++p;
        if (*p == '=') { found = atoi(p + 1); break; }
    }
    fclose(f); return found;
}
