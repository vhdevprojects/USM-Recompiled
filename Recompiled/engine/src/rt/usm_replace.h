// Files of a mod instead of files of the game: mods/<folder>/replace/<path as seen from the game folder>. Used by the game (sys/kern.c) and by the renderer of the mod.
// Only for reading, and only below data, mods and shaders: savegames, settings and programs are never replaced. C and C++, Windows and Linux.
// Order: mods/replace first, then the mods by priority (mod.json, high before low, standard 100), equal ones by id. A mod with "id=0" in mods/enabled.txt is left out.
#pragma once
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef USM_REPLACE_LIST // the game brings its own list of a folder
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif
#endif
#ifdef __cplusplus
#define USM_REPLACE_KEEP inline // one list for all parts of the renderer
#else
#define USM_REPLACE_KEEP static
#endif
typedef struct usm_rep { char *key, *file; int dir; } usm_rep; // key: small letters, '/'; dir: length of the folder in the key, with '/'
typedef struct usm_rep_mod { char id[128], dir[900]; int priority; } usm_rep_mod;
typedef struct usm_rep_all { usm_rep* e; int n, room, ready; size_t root; char game[700]; } usm_rep_all;
USM_REPLACE_KEEP usm_rep_all usm_reps;
static inline void usm_rep_key(char* o, size_t m, const char* p) { size_t n = 0; while (*p == '/' || *p == '\\' || (*p == '.' && (p[1] == '/' || p[1] == '\\'))) p++; for (; *p && n + 1 < m; p++) { const char c = *p == '\\' ? '/' : (char)tolower((unsigned char)*p); if (c == '/' && n && o[n - 1] == '/') continue; if (c == '/' && (p[1] == '.') && (p[2] == '/' || p[2] == '\\')) { p++; continue; } if (c == '/' && p[1] == '.' && p[2] == '.' && (p[3] == '/' || p[3] == '\\')) { while (n && o[n - 1] != '/') n--; if (n) n--; p += 2; continue; } o[n++] = c; } o[n] = 0; }
static inline int usm_rep_may(const char* k) { const char* d = strrchr(k, '.'); return (!strncmp(k, "data/", 5) || !strncmp(k, "mods/", 5) || !strncmp(k, "shaders/", 8)) && !(d && (!strcmp(d, ".exe") || !strcmp(d, ".dll") || !strcmp(d, ".so"))) && !strstr(k, "/replace/"); }
static inline int usm_rep_cmp(const void* a, const void* b) { return strcmp(((const usm_rep*)a)->key, ((const usm_rep*)b)->key); }
static inline int usm_rep_mods(const void* a, const void* b) { const usm_rep_mod *x = (const usm_rep_mod*)a, *y = (const usm_rep_mod*)b; return x->priority != y->priority ? (x->priority < y->priority ? 1 : -1) : strcmp(x->id, y->id); }
static inline void usm_rep_add(const char* key, const char* file) {
    char k[900]; usm_rep_key(k, sizeof k, key); if (!usm_rep_may(k)) return; for (int i = 0; i < usm_reps.n; i++) if (!strcmp(usm_reps.e[i].key, k)) return; /* the stronger mod was here first */
    if (usm_reps.n == usm_reps.room) { const int r = usm_reps.room * 2 + 64; usm_rep* e = (usm_rep*)realloc(usm_reps.e, (size_t)r * sizeof *e); if (!e) return; usm_reps.e = e; usm_reps.room = r; }
    usm_rep* e = &usm_reps.e[usm_reps.n]; e->key = (char*)malloc(strlen(k) + 1); e->file = (char*)malloc(strlen(file) + 1); if (!e->key || !e->file) return; strcpy(e->key, k); strcpy(e->file, file); const char* s = strrchr(k, '/'); e->dir = s ? (int)(s - k) + 1 : 0; usm_reps.n++; }
typedef struct usm_rep_dir { const char *dir, *rel; int deep; void (*mod)(const char*, void*); void* u; } usm_rep_dir; // mod: only the names of the folders in dir
static inline void usm_rep_walk(const char* dir, const char* rel, int deep, void (*mod)(const char*, void*), void* u);
static inline void usm_rep_item(usm_rep_dir* w, const char* n, int d) { char q[1300], r[900]; if (n[0] == '.') return; if (w->mod) { if (d) w->mod(n, w->u); return; } snprintf(q, sizeof q, "%s/%s", w->dir, n); snprintf(r, sizeof r, "%s%s%s", w->rel, n, d ? "/" : ""); if (d) usm_rep_walk(q, r, w->deep + 1, 0, 0); else usm_rep_add(r, q); }
#ifndef USM_REPLACE_LIST
static inline void usm_rep_list_dir(usm_rep_dir* w) {
    char q[1300];
#ifdef _WIN32
    WIN32_FIND_DATAA f; snprintf(q, sizeof q, "%s/*", w->dir); HANDLE h = FindFirstFileA(q, &f); if (h == INVALID_HANDLE_VALUE) return; do usm_rep_item(w, f.cFileName, (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0); while (FindNextFileA(h, &f)); FindClose(h);
#else
    DIR* h = opendir(w->dir); if (!h) return; struct dirent* f; while ((f = readdir(h))) { struct stat s; snprintf(q, sizeof q, "%s/%s", w->dir, f->d_name); usm_rep_item(w, f->d_name, !stat(q, &s) && S_ISDIR(s.st_mode)); } closedir(h);
#endif
}
#else
static void usm_rep_list_dir(usm_rep_dir* w);
#endif
static inline void usm_rep_walk(const char* dir, const char* rel, int deep, void (*mod)(const char*, void*), void* u) { usm_rep_dir w; w.dir = dir; w.rel = rel; w.deep = deep; w.mod = mod; w.u = u; if (deep <= 12 && usm_reps.n < 20000) usm_rep_list_dir(&w); }
static inline char* usm_rep_text(const char* f) { FILE* h = fopen(f, "rb"); if (!h) return 0; char* t = (char*)malloc(65537); size_t n = t ? fread(t, 1, 65536, h) : 0; fclose(h); if (t) t[n] = 0; return t; }
static inline int usm_rep_value(const char* t, const char* key, char* o, size_t m) { char k[80]; snprintf(k, sizeof k, "\"%s\"", key); const char* s = strstr(t, k); if (!s) return 0; s += strlen(k); while (*s && isspace((unsigned char)*s)) s++; if (*s++ != ':') return 0; while (*s && (isspace((unsigned char)*s) || *s == '"')) s++; size_t n = 0; while (*s && !strchr("\",}\r\n", *s) && n + 1 < m) o[n++] = *s++; o[n] = 0; return n > 0; }
typedef struct usm_rep_list { usm_rep_mod m[256]; int n; char* on; const char* game; } usm_rep_list;
static inline void usm_rep_one(const char* name, void* u) {
    usm_rep_list* l = (usm_rep_list*)u; char q[1300], v[40]; if (l->n >= 256) return; usm_rep_mod* m = &l->m[l->n]; snprintf(q, sizeof q, "%s/mods/%s/mod.json", l->game, name); char* t = usm_rep_text(q); if (!t) return;
    if (usm_rep_value(t, "id", m->id, sizeof m->id)) { char line[160]; size_t n = (size_t)snprintf(line, sizeof line, "%s=0", m->id); int off = 0; for (const char* s = l->on; s && *s && !off;) { while (*s == ' ' || *s == '\t') s++; off = !strncmp(s, line, n); s = strchr(s, '\n'); if (s) s++; } if (!off) { m->priority = usm_rep_value(t, "priority", v, sizeof v) ? atoi(v) : 100; snprintf(m->dir, sizeof m->dir, "%s/mods/%s/replace", l->game, name); l->n++; } } free(t); }
// Once, before the first file is read. Gives the number of the files
static inline int usm_replace_start(const char* game) {
    if (usm_reps.ready) return usm_reps.n; usm_reps.ready = 1; snprintf(usm_reps.game, sizeof usm_reps.game, "%s", game); size_t n = strlen(usm_reps.game); while (n && (usm_reps.game[n - 1] == '/' || usm_reps.game[n - 1] == '\\')) usm_reps.game[--n] = 0; usm_reps.root = n;
    usm_rep_list* l = (usm_rep_list*)calloc(1, sizeof *l); if (!l) return 0; char q[900]; l->game = usm_reps.game; snprintf(q, sizeof q, "%s/mods/enabled.txt", usm_reps.game); l->on = usm_rep_text(q); snprintf(q, sizeof q, "%s/mods", usm_reps.game);
    { const char* only = getenv("USM_MODS"); if (!only || strcmp(only, "none")) { usm_rep_walk(q, "", 0, usm_rep_one, l); qsort(l->m, (size_t)l->n, sizeof l->m[0], usm_rep_mods); snprintf(q, sizeof q, "%s/mods/replace", usm_reps.game); usm_rep_walk(q, "", 0, 0, 0); for (int i = 0; i < l->n; i++) usm_rep_walk(l->m[i].dir, "", 0, 0, 0); } }
    free(l->on); free(l); if (usm_reps.n) qsort(usm_reps.e, (size_t)usm_reps.n, sizeof usm_reps.e[0], usm_rep_cmp); return usm_reps.n; }
// The file of a mod for a path, relative to the game folder or whole. 0: none, take the path itself
static inline const char* usm_replace(const char* path) {
    if (!usm_reps.n || !path) return 0; const char* p = path; size_t n = usm_reps.root, i = 0; for (; i < n && p[i]; i++) { const char a = p[i] == '\\' ? '/' : (char)tolower((unsigned char)p[i]), b = usm_reps.game[i] == '\\' ? '/' : (char)tolower((unsigned char)usm_reps.game[i]); if (a != b) break; } if (n && i == n && (p[n] == '/' || p[n] == '\\')) p += n;
    char k[900]; usm_rep_key(k, sizeof k, p); int lo = 0, hi = usm_reps.n - 1; while (lo <= hi) { const int m = (lo + hi) / 2, c = strcmp(usm_reps.e[m].key, k); if (!c) return usm_reps.e[m].file; if (c < 0) lo = m + 1; else hi = m - 1; } return 0; }
#ifdef __cplusplus
#include <string>
static inline std::string usm_over(const std::string& path) { const char* f = usm_replace(path.c_str()); return f ? std::string(f) : path; }
#endif
