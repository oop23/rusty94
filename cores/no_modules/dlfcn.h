#pragma once
// For a console: libsvgm can load cores from modules, a console has none. Every question is answered with "there is no such thing".
typedef struct { const char *dli_fname; void *dli_fbase; const char *dli_sname; void *dli_saddr; } Dl_info;
#define RTLD_NOW 2
#define RTLD_LOCAL 0
static inline void *dlopen(const char *path, int how) { (void)path; (void)how; return 0; }
static inline void *dlsym(void *h, const char *name) { (void)h; (void)name; return 0; }
static inline int dlclose(void *h) { (void)h; return 0; }
static inline int dladdr(const void *at, Dl_info *out) { (void)at; (void)out; return 0; }
