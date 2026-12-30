#include "../update.h"

#if !defined(_WIN32)
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

/* The download lands next to the image, since a rename can't cross to another disk. */
bool vv_install_appimage(VividUpdater *u, const char *image) {
    const VvAsset *asset = vv_release_asset(&u->release, VV_PLACE_APPIMAGE);
    if (!asset) return vv_update_fail(u, "This release has no AppImage for this processor yet");
    const char *slash = strrchr(image, '/');
    const size_t n = strlen(image) + 16;
    char *next = malloc(n);
    if (!next) return vv_update_fail(u, "There is not enough memory");
    const size_t folder = slash ? (size_t)(slash - image) + 1 : 0;
    snprintf(next, n, "%.*s.%s.update", (int)folder, image, image + folder);
    bool ok = vv_update_download(u, asset, next);
    if (ok) {
        vv_update_stage(u, VV_UPDATE_INSTALLING);
        if (chmod(next, 0755) || rename(next, image))
            ok = vv_update_fail(u, "The AppImage could not be replaced: %s", strerror(errno));
    }
    if (!ok) unlink(next);
    free(next);
    return ok;
}
#else
bool vv_install_appimage(VividUpdater *u, const char *image) {
    (void)image;
    return vv_update_fail(u, "This isn't Linux");
}
#endif
