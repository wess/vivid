#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#include "../update.h"

#include <errno.h>
#include <fcntl.h>
#include <removefile.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

/* The contents change places in one step, so a crash leaves the old version or the new one. */
typedef struct { char root[4400], app[4400], fresh[4500], old[4500]; } Stage;

static bool print(char *out, size_t room, const char *a, const char *b, const char *c) {
    const int n = snprintf(out, room, "%s%s%s", a, b, c);
    return n > 0 && (size_t)n < room;
}

/* The name never changes, so the next update removes what a crash left. */
static bool prepare(Stage *s, const char *app) {
    char folder[4096];
    const char *name = strrchr(app, '/');
    if (!name || !name[1] || (size_t)(name - app) >= sizeof(folder)) return false;
    snprintf(folder, sizeof(folder), "%.*s", (int)(name - app), app);
    char beside[sizeof(s->root)], inside[sizeof(s->root)];
    snprintf(beside, sizeof(beside), "%s/.%s.vividupdate", folder, name + 1);
    if (strlen(beside) + 1 >= sizeof(beside) || !print(inside, sizeof(inside), app, "/.vividupdate", ""))
        return false;
    removefile(beside, NULL, REMOVEFILE_RECURSIVE);
    removefile(inside, NULL, REMOVEFILE_RECURSIVE);
    const char *root = !mkdir(beside, 0700) ? beside : !mkdir(inside, 0700) ? inside : NULL;
    if (!root) return false;
    snprintf(s->root, sizeof(s->root), "%s", root);
    return print(s->app, sizeof(s->app), root, name, "") && !mkdir(s->app, 0755) &&
        print(s->fresh, sizeof(s->fresh), s->app, "/Contents", "") &&
        print(s->old, sizeof(s->old), app, "/Contents", "");
}

static bool exchange(const Stage *s) {
    if (!renamex_np(s->fresh, s->old, RENAME_SWAP)) return true;
    if (errno != ENOTSUP && errno != EINVAL) return false;
    char aside[4500];
    if (!print(aside, sizeof(aside), s->root, "/old", "") || rename(s->old, aside)) return false;
    if (!rename(s->fresh, s->old)) return true;
    rename(aside, s->old);
    return false;
}

static bool swap(VividUpdater *u, const Stage *s, const char *fresh, int folder) {
    char from[4400];
    if (!print(from, sizeof(from), fresh, "/Contents", "") ||
        vv_process((const char *const[]){"/usr/bin/ditto", from, s->fresh, NULL}, NULL, NULL, &u->cancel))
        return vv_update_fail(u, "The update could not be copied into place");
    if (!vv_bundle_trusted(u, s->app))
        return vv_update_fail(u, "The copied update failed its signature check");
    sync();
    fcntl(folder, F_FULLFSYNC); /* The names must not reach the disk before the files. */
    if (atomic_load(&u->cancel)) return vv_update_fail(u, "The update was stopped");
    return exchange(s) || vv_update_fail(u, "The update could not be put in place: %s", strerror(errno));
}

bool vv_bundle_swap(VividUpdater *u, const char *fresh, const char *app) {
    Stage s = {0};
    const int folder = open(app, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (folder < 0)
        return vv_update_fail(u, "The installed application can't be opened: %s", strerror(errno));
    bool ok = !flock(folder, LOCK_EX | LOCK_NB) || vv_update_fail(u,
        "Another update of %s is running", u->app);
    if (ok) {
        ok = prepare(&s, app) ? swap(u, &s, fresh, folder) : vv_update_fail(u,
            "There is no permission to change %s", u->app);
        if (*s.root) removefile(s.root, NULL, REMOVEFILE_RECURSIVE);
    }
    close(folder);
    return ok;
}
#else
typedef int VvNoSwap;
#endif
