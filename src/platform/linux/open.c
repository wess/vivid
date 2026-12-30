#define _GNU_SOURCE
#if defined(__linux__)
#include "host.h"

#include <pthread.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static void *reap(void *data) {
    waitpid((pid_t)(intptr_t)data, NULL, 0);
    return NULL;
}

static bool run(const char *target) {
    char program[] = "xdg-open", *copy = vv_strdup(target);
    char *const arguments[] = {program, copy, NULL};
    pid_t child;
    pthread_t thread;
    const bool ok = copy && !posix_spawnp(&child, program, NULL, NULL, arguments, environ);
    free(copy);
    if (ok && !pthread_create(&thread, NULL, reap, (void *)(intptr_t)child)) pthread_detach(thread);
    return ok;
}

bool linux_open(void *data, const char *target, int how) {
    LinuxApp *app = data;
    if (!how) return run(target);
    if (access(target, F_OK)) return false;
    if (how == 2 && linux_reveal(app, target)) return true;
    char *uri = linux_uri(target), *slash = uri && how == 2 ? strrchr(uri, '/') : NULL;
    if (slash && slash[1]) slash[1] = 0;
    const bool ok = uri && run(uri);
    free(uri);
    return ok;
}

char *linux_app_path(void *data) {
    (void)data;
    const char *image = getenv("APPIMAGE");
    if (image && *image == '/') return vv_strdup(image);
    for (size_t size = 256; size <= 65536; size *= 2) {
        char *path = malloc(size);
        const ssize_t n = path ? readlink("/proc/self/exe", path, size) : -1;
        if (n >= 0 && (size_t)n < size) { path[n] = 0; return path; }
        free(path);
        if (n < 0) return NULL;
    }
    return NULL;
}

char *linux_helper(void *data, const char *name) {
    (void)data;
    char path[4096];
    const ssize_t n = readlink("/proc/self/exe", path, sizeof(path));
    const size_t more = strlen(name) + 1;
    char *slash = n > 0 && (size_t)n < sizeof(path) ? memrchr(path, '/', (size_t)n) : NULL;
    if (!slash || (size_t)(slash + 1 - path) + more > sizeof(path)) return NULL;
    memcpy(slash + 1, name, more);
    struct stat about;
    return !stat(path, &about) && S_ISREG(about.st_mode) && !access(path, X_OK) ? vv_strdup(path) : NULL;
}
#else
typedef int vivid_open_linux_unused;
#endif
