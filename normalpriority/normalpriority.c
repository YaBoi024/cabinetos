// libcabinetos-normal-priority.so: Linux Loader's games at normal priority
// (#840). Built 32- and 64-bit (Makefile), put in the image by
// build_files/install-linuxloader.sh, and handed to Linux Loader by the
// console as its preload (lindberghArgs, frontend/src/standalone_lindbergh.cpp).
//
// WHAT IT FIXES: Raw Thrills games ask for their threads at real-time
// priority, the highest there is (pthread_attr_setinheritsched with
// PTHREAD_EXPLICIT_SCHED, then SCHED_FIFO), as a cabinet running them as
// root may. The console's user may not, so the thread is refused and the
// game ends a second after its start ("couldn't start game thread", Galaga
// Assault on the reference console, 2026-12-13). Here such a thread starts at
// the normal priority of the game's other threads instead: Galaga Assault,
// started as the console starts it, then played its full 25 s off-screen.
// Not real-time rights for the game: a thread at the highest real-time
// priority that never yields can freeze the console
// (docs/decisions/2026-12-13-linux-loader-games-at-normal-priority.md).
//
// HOW IT GETS INTO A GAME: Linux Loader starts each game with its own
// library preloaded, and sets the game's LD_PRELOAD itself, putting aside
// what it was given (setEnvironmentVariables in its mainShared.c, and
// linuxloader64.c for the 64-bit games). So this library, preloaded into
// Linux Loader by the console, keeps its own entry in LD_PRELOAD whenever a
// program it is in sets it, and so is in every game Linux Loader starts. Its
// entry is kept as the console wrote it, a "$LIB" in it for ld.so, so a 32-bit
// program loads the 32-bit build and a 64-bit one the 64-bit build. Preloaded,
// its definition is the one a game gets: ld.so's, and Linux Loader's own
// rebinding of a Raw Thrills game's imports, which puts the preloaded
// libraries' definitions first (rtDump.c).
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

// This library's own entry in the preload list it was loaded by, as given.
// Empty when it was not loaded that way: then it keeps nothing.
static char gEntry[1024];

static int isSep(char c) { return c == ' ' || c == ':'; }

// Whether the list holds the entry as one of its words.
static int holds(const char *list, const char *entry) {
    const size_t n = strlen(entry);
    for (const char *p = list; (p = strstr(p, entry)); p += n)
        if ((p == list || isSep(p[-1])) && (p[n] == '\0' || isSep(p[n]))) return 1;
    return 0;
}

// The word of LD_PRELOAD that names this library's file.
__attribute__((constructor)) static void remember(void) {
    Dl_info info;
    const char *list = getenv("LD_PRELOAD");
    if (!list || !dladdr((void *)remember, &info) || !info.dli_fname) return;
    const char *base = strrchr(info.dli_fname, '/');
    base = base ? base + 1 : info.dli_fname;
    const size_t baseLen = strlen(base);
    const char *word = list;
    while (*word) {
        while (isSep(*word)) ++word;
        const char *end = word;
        while (*end && !isSep(*end)) ++end;
        const size_t len = (size_t)(end - word);
        if (len >= baseLen && len < sizeof(gEntry) && !memcmp(end - baseLen, base, baseLen) &&
            (len == baseLen || end[-(long)baseLen - 1] == '/')) {
            memcpy(gEntry, word, len);
            gEntry[len] = '\0';
            return;
        }
        word = end;
    }
}

// A thread asked for with a scheduling of its own takes its creator's: the
// normal priority every program of the console's user runs at.
int pthread_attr_setinheritsched(pthread_attr_t *attr, int inherit) {
    static int (*real)(pthread_attr_t *, int);
    (void)inherit;
    if (!real) *(void **)&real = dlsym(RTLD_NEXT, "pthread_attr_setinheritsched");
    return real ? real(attr, PTHREAD_INHERIT_SCHED) : 0;
}

// LD_PRELOAD set by a program keeps this library's entry, once.
int setenv(const char *name, const char *value, int overwrite) {
    static int (*real)(const char *, const char *, int);
    if (!real) *(void **)&real = dlsym(RTLD_NEXT, "setenv");
    if (!real) return -1;
    if (strcmp(name, "LD_PRELOAD") != 0 || !gEntry[0] || holds(value, gEntry))
        return real(name, value, overwrite);
    char *joined = malloc(strlen(value) + strlen(gEntry) + 2);
    if (!joined) return real(name, value, overwrite);
    strcpy(joined, value);
    if (joined[0]) strcat(joined, " ");
    strcat(joined, gEntry);
    const int r = real(name, joined, overwrite);
    free(joined);
    return r;
}
