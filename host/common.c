#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t stopping;

static void on_stop(int n) { (void)n; stopping = 1; }

int32_t lull_catch(void) {
    struct sigaction a;
    memset(&a, 0, sizeof a);
    a.sa_handler = on_stop;
    if (sigaction(SIGTERM, &a, NULL) || sigaction(SIGINT, &a, NULL) || sigaction(SIGHUP, &a, NULL)) return -1;
    signal(SIGPIPE, SIG_IGN);
    return 0;
}

int32_t lull_stopping(void) { return stopping; }

int32_t lull_pid(void) { return getpid(); }

int32_t lull_alive(int32_t pid) { return pid > 0 && (kill(pid, 0) == 0 || errno == EPERM); }

int32_t lull_end(int32_t pid) { return pid > 0 ? kill(pid, SIGTERM) : -1; }
