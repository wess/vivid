#if !defined(_WIN32)
#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#elif defined(__linux__)
#define _GNU_SOURCE
#endif
#include "../update.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

/* An AppImage points the loader at its own libraries, which would break the system's programs. */
static char **surroundings(void) {
    size_t n = 0, kept = 0;
    while (environ[n]) n++;
    char **out = calloc(n + 1, sizeof(*out));
    for (size_t i = 0; out && i < n; ++i)
        if (strncmp(environ[i], "LD_", 3) && strncmp(environ[i], "DYLD_", 5)) out[kept++] = environ[i];
    return out;
}

static bool start(const char *const *arguments, int out, pid_t *child) {
    posix_spawn_file_actions_t files;
    posix_spawnattr_t attributes;
    char **variables = surroundings();
    bool ok = false;
    if (!variables || posix_spawn_file_actions_init(&files)) { free(variables); return false; }
    if (!posix_spawnattr_init(&attributes)) {
        short flags = POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK;
#if defined(__APPLE__)
        flags |= POSIX_SPAWN_CLOEXEC_DEFAULT;
#endif
        sigset_t none, usual;
        sigemptyset(&none);
        sigemptyset(&usual);
        sigaddset(&usual, SIGPIPE);
        posix_spawnattr_setsigmask(&attributes, &none);
        posix_spawnattr_setsigdefault(&attributes, &usual);
        ok = !posix_spawnattr_setflags(&attributes, flags) && !posix_spawn_file_actions_addopen(&files, 0,
            "/dev/null", O_RDONLY, 0) && !posix_spawn_file_actions_adddup2(&files, out, 1) &&
            !posix_spawn_file_actions_addopen(&files, 2, "/dev/null", O_WRONLY, 0) &&
            !posix_spawnp(child, arguments[0], &files, &attributes,
            (char *const *)(uintptr_t)arguments, variables);
        posix_spawnattr_destroy(&attributes);
    }
    posix_spawn_file_actions_destroy(&files);
    free(variables);
    return ok;
}

static bool channel(int ends[2]) {
#if defined(__linux__)
    return !pipe2(ends, O_CLOEXEC);
#else
    if (pipe(ends)) return false;
    fcntl(ends[0], F_SETFD, FD_CLOEXEC);
    fcntl(ends[1], F_SETFD, FD_CLOEXEC);
    return true;
#endif
}

int vv_process(const char *const *arguments, VvSink sink, void *context, const atomic_bool *cancel) {
    enum { PATIENCE = 100 };
    int ends[2], status = 0;
    pid_t child;
    if (!channel(ends)) return -1;
    const bool started = start(arguments, ends[1], &child);
    close(ends[1]);
    if (!started) { close(ends[0]); return -1; }
    uint8_t data[65536];
    bool stopped = false;
    for (;;) {
        if (cancel && atomic_load(cancel)) { stopped = true; break; }
        struct pollfd p = {.fd = ends[0], .events = POLLIN};
        const int ready = poll(&p, 1, PATIENCE);
        if (ready == 0 || (ready < 0 && errno == EINTR)) continue;
        const ssize_t n = ready < 0 ? -1 : read(ends[0], data, sizeof(data));
        if (n < 0 && errno == EINTR) continue;
        if (n == 0) break;
        if (n < 0 || (sink && !sink(context, data, (size_t)n))) { stopped = true; break; }
    }
    close(ends[0]);
    if (stopped) kill(child, SIGKILL);
    while (waitpid(child, &status, 0) < 0) if (errno != EINTR) return -1;
    return stopped || !WIFEXITED(status) ? -1 : WEXITSTATUS(status);
}
#else
typedef int VvNoPosixProcess;
#endif
