// All pictures of a Bink film as raw BGRA: dump.exe FILE OUT.raw
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct { unsigned w, h, frames, num, last, rate, div; } BINK;
int main(int c, char** v) {
    HMODULE l = LoadLibraryA("bink_orig.dll"); if (!l || c < 3) return 1;
    BINK*(WINAPI*open)(const char*, unsigned) = (void*)GetProcAddress(l, "_BinkOpen@8"); int(WINAPI*dof)(BINK*) = (void*)GetProcAddress(l, "_BinkDoFrame@4"); void(WINAPI*next)(BINK*) = (void*)GetProcAddress(l, "_BinkNextFrame@4");
    int(WINAPI*copy)(BINK*, void*, int, unsigned, unsigned, unsigned, unsigned) = (void*)GetProcAddress(l, "_BinkCopyToBuffer@28"); void(WINAPI*track)(unsigned, unsigned*) = (void*)GetProcAddress(l, "_BinkSetSoundTrack@8"); if (track) track(0, 0);
    BINK* b = open(v[1], 0); if (!b) return 3; unsigned char* p = malloc(b->w * b->h * 4); FILE* o = fopen(v[2], "wb"); if (!o) return 4;
    for (unsigned i = 1; i <= b->frames; i++) { dof(b); copy(b, p, b->w * 4, b->h, 0, 0, 3); fwrite(p, 4, b->w * b->h, o); if (i < b->frames) next(b); }
    fclose(o); printf("%u pictures\n", b->frames); return 0;
}
