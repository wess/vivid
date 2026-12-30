#include "../internal.h"

#include <vivid/window.h>

#if defined(_WIN32)
#include <windows.h>

void vv_relaunch(const char *path) {
    wchar_t wide[32768], line[32771];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, 32768)) return;
    if (swprintf(line, 32771, L"\"%ls\"", wide) < 0) return;
    STARTUPINFOW start = {.cb = sizeof(start)};
    PROCESS_INFORMATION process;
    if (!CreateProcessW(wide, line, NULL, NULL, FALSE, 0, NULL, NULL, &start, &process)) return;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}
#else
#include <fcntl.h>
#include <spawn.h>
#include <unistd.h>

extern char **environ;

/* The path is an argument, never part of the script. */
void vv_relaunch(const char *path) {
    static char script[] = "while kill -0 \"$1\" 2>/dev/null; do sleep 0.1; done; "
        "case \"$2\" in *.app) exec open -n \"$2\";; *) exec \"$2\";; esac";
    char pid[24];
    snprintf(pid, sizeof(pid), "%ld", (long)getpid());
    char shell[] = "/bin/sh", flag[] = "-c", name[] = "sh";
    char *copy = strdup(path);
    char *const arguments[] = {shell, flag, script, name, pid, copy, NULL};
    posix_spawn_file_actions_t files;
    posix_spawnattr_t attributes;
    if (!copy || posix_spawn_file_actions_init(&files)) { free(copy); return; }
    if (!posix_spawnattr_init(&attributes)) {
        /* Its own group keeps a signal to this process, such as Control-C, away from it. */
        posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
        posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDWR, 0);
        posix_spawn_file_actions_adddup2(&files, 0, 1);
        posix_spawn_file_actions_adddup2(&files, 0, 2);
        pid_t child;
        posix_spawn(&child, shell, &files, &attributes, arguments, environ);
        posix_spawnattr_destroy(&attributes);
    }
    posix_spawn_file_actions_destroy(&files);
    free(copy);
}
#endif

bool vivid_restart(Vivid *ui, const char *path) {
    if (!ui || !ui->hub->host->window) return false;
    const char *target = path && *path ? path : vivid_app_path(ui);
    if (!target) return false;
    char *copy = malloc(strlen(target) + 1);
    if (!copy) return false;
    memcpy(copy, target, strlen(target) + 1);
    free(ui->hub->restart);
    ui->hub->restart = copy;
    if (vivid_window(ui, VV_APP_QUIT)) return true;
    free(ui->hub->restart);
    ui->hub->restart = NULL;
    return false;
}
