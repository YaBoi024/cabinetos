// The normal-priority library's test (Makefile, `make test`), run with the
// library in LD_PRELOAD and its entry there in WANT_ENTRY: a thread asked for
// at the highest real-time priority starts, at normal priority, as root or
// not; and LD_PRELOAD set by the program keeps the library's entry, once.
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int gPolicy = -1;

static void *body(void *x) {
    struct sched_param p;
    pthread_getschedparam(pthread_self(), &gPolicy, &p);
    return x;
}

static int check(int ok, const char *what) {
    printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    return !ok;
}

int main(void) {
    int failures = 0;
    const char *entry = getenv("WANT_ENTRY");

    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setinheritsched(&a, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&a, SCHED_FIFO);
    struct sched_param sp = {.sched_priority = sched_get_priority_max(SCHED_FIFO)};
    pthread_attr_setschedparam(&a, &sp);
    pthread_t t;
    const int r = pthread_create(&t, &a, body, NULL);
    if (r == 0) pthread_join(t, NULL);
    failures += check(r == 0 && gPolicy == SCHED_OTHER,
                      "a thread asked for at the highest real-time priority starts, at normal "
                      "priority");

    char want[2048];
    snprintf(want, sizeof(want), "/a/loader.so %s", entry ? entry : "");
    setenv("LD_PRELOAD", "/a/loader.so", 1);
    const char *now = getenv("LD_PRELOAD");
    failures += check(entry && now && strcmp(now, want) == 0,
                      "LD_PRELOAD set by the program keeps the library's entry");
    setenv("LD_PRELOAD", want, 1);
    now = getenv("LD_PRELOAD");
    failures += check(now && strcmp(now, want) == 0, "and holds it once");

    printf("%s\n", failures ? "normal-priority test FAILED" : "normal-priority test passed");
    return failures ? 1 : 0;
}
