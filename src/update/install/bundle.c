#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#include "../update.h"

#include <dirent.h>
#include <removefile.h>
#include <sys/stat.h>
#include <unistd.h>

static bool run(const char *const *arguments) { return vv_process(arguments, NULL, NULL, NULL) == 0; }

static bool join(char *out, size_t room, const char *folder, const char *name) {
    const int n = snprintf(out, room, "%s/%s", folder, name);
    return n > 0 && (size_t)n < room;
}

static bool find(const char *folder, char *out, size_t room) {
    DIR *dir = opendir(folder);
    bool found = false;
    for (struct dirent *e; dir && !found && (e = readdir(dir));) {
        struct stat s;
        const size_t n = strlen(e->d_name);
        found = n > 4 && !strcmp(e->d_name + n - 4, ".app") && join(out, room, folder, e->d_name) &&
            !lstat(out, &s) && S_ISDIR(s.st_mode);
    }
    if (dir) closedir(dir);
    return found;
}

bool vv_bundle_trusted(const VividUpdater *u, const char *app) {
    const size_t n = strlen(u->requirement) + 4;
    char *requirement = malloc(n);
    if (!requirement) return false;
    snprintf(requirement, n, "-R=%s", u->requirement);
    const bool ok = run((const char *const[]){"/usr/bin/codesign", "--verify", "--deep",
        requirement, "--", app, NULL});
    free(requirement);
    return ok;
}

typedef struct { char text[64]; size_t used; } Line;
static bool line(void *context, const uint8_t *data, size_t bytes) {
    Line *l = context;
    if (bytes >= sizeof(l->text) - l->used) return false;
    memcpy(l->text + l->used, data, bytes);
    l->used += bytes;
    return true;
}

static bool same(const char *a, const char *b) {
    if (!*a || !*b) return false;
    while (*a || *b) {
        char *enda = (char *)(uintptr_t)a, *endb = (char *)(uintptr_t)b;
        const bool digits = (!*a || (*a >= '0' && *a <= '9')) && (!*b || (*b >= '0' && *b <= '9'));
        if (!digits || (*a ? strtoull(a, &enda, 10) : 0) != (*b ? strtoull(b, &endb, 10) : 0)) return false;
        if ((*enda && *enda != '.') || (*endb && *endb != '.')) return false;
        a = enda + (*enda == '.' && enda[1]);
        b = endb + (*endb == '.' && endb[1]);
    }
    return true;
}

static bool expected(const VividUpdater *u, const char *app) {
    char info[4200];
    Line found = {0};
    if (!join(info, sizeof(info), app, "Contents/Info.plist") ||
            vv_process((const char *const[]){"/usr/bin/plutil", "-extract", "CFBundleShortVersionString",
            "raw", "-o", "-", "--", info, NULL}, line, &found, NULL)) return false;
    found.text[strcspn(found.text, "\r\n")] = 0;
    return same(found.text, u->release.version);
}

static bool install(VividUpdater *u, const VvAsset *asset, const char *work, const char *app,
                    char *mount, size_t room) {
    char archive[4200], folder[4200], fresh[4200];
    const bool zip = !strcmp(asset->name + strlen(asset->name) - 4, ".zip");
    if (!join(archive, sizeof(archive), work, zip ? "update.zip" : "update.dmg") ||
            !join(folder, sizeof(folder), work, "contents") || mkdir(folder, 0700))
        return vv_update_fail(u, "The update has no place to unpack");
    if (!vv_update_download(u, asset, archive)) return false;
    vv_update_stage(u, VV_UPDATE_PREPARING);
    if (zip) {
        if (!run((const char *const[]){"/usr/bin/ditto", "-x", "-k", "--sequesterRsrc", "--rsrc",
            archive, folder, NULL}))
            return vv_update_fail(u, "The update could not be unpacked");
    } else {
        if (!run((const char *const[]){"/usr/bin/hdiutil", "attach", "-nobrowse", "-readonly", "-quiet",
            "-mountpoint", folder, archive, NULL}))
            return vv_update_fail(u, "The disk image of the update could not be opened");
        snprintf(mount, room, "%s", folder);
    }
    /* Everything is checked before the first byte reaches the installed bundle. */
    vv_update_stage(u, VV_UPDATE_VERIFYING);
    if (!find(folder, fresh, sizeof(fresh))) return vv_update_fail(u, "The update contains no application");
    if (!vv_bundle_trusted(u, fresh))
        return vv_update_fail(u, "The update isn't signed by the maker of %s", u->app);
    if (!expected(u, fresh))
        return vv_update_fail(u, "The update doesn't hold version %s", u->release.version);
    if (atomic_load(&u->cancel)) return vv_update_fail(u, "The update was stopped");
    vv_update_stage(u, VV_UPDATE_INSTALLING);
    return vv_bundle_swap(u, fresh, app);
}

bool vv_install_bundle(VividUpdater *u, const char *app) {
    const VvAsset *asset = vv_release_asset(&u->release, VV_PLACE_BUNDLE);
    if (!u->requirement)
        return vv_update_fail(u, "The update can't be verified, because no signature is required");
    if (!asset) return vv_update_fail(u, "This release has no macOS version yet");
    const char *temp = getenv("TMPDIR");
    char work[4096], mount[4200] = "";
    const int n = snprintf(work, sizeof(work), "%s/vividupdate.XXXXXXXX",
        temp && *temp == '/' ? temp : "/tmp");
    if (n < 0 || (size_t)n >= sizeof(work) || !mkdtemp(work))
        return vv_update_fail(u, "The update has no place to unpack");
    const bool ok = install(u, asset, work, app, mount, sizeof(mount));
    if (*mount && !run((const char *const[]){"/usr/bin/hdiutil", "detach", "-quiet", mount, NULL}))
        run((const char *const[]){"/usr/bin/hdiutil", "detach", "-quiet", "-force", mount, NULL});
    removefile(work, NULL, REMOVEFILE_RECURSIVE);
    return ok;
}
#else
#include "../update.h"

bool vv_install_bundle(VividUpdater *u, const char *app) {
    (void)app;
    return vv_update_fail(u, "This isn't macOS");
}
#endif
