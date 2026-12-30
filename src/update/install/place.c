#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#include "../update.h"

#include <limits.h>
#include <mach-o/dyld.h>
#include <unistd.h>

VvInstalled vv_installed(void) {
    VvInstalled out = {0};
    char path[PATH_MAX], real[PATH_MAX];
    uint32_t room = sizeof(path);
    if (_NSGetExecutablePath(path, &room) || !realpath(path, real)) return out;
    for (unsigned i = 0; i < 3; ++i) {
        char *slash = strrchr(real, '/');
        if (!slash) return out;
        *slash = 0;
    }
    const size_t n = strlen(real);
    if (n < 5 || strcmp(real + n - 4, ".app")) return out;
    /* macOS runs a fresh download from a read-only copy, which can't be updated. */
    if (strstr(real, "/AppTranslocation/") || access(real, W_OK)) return out;
    snprintf(out.path, sizeof(out.path), "%s", real);
    out.kind = VV_PLACE_BUNDLE;
    return out;
}
#elif defined(__linux__)
#define _DEFAULT_SOURCE
#include "../update.h"

#include <limits.h>
#include <unistd.h>

VvInstalled vv_installed(void) {
    VvInstalled out = {0};
    const char *image = getenv("APPIMAGE"), *mount = getenv("APPDIR");
    char self[PATH_MAX], real[PATH_MAX], folder[PATH_MAX];
    const ssize_t n = readlink("/proc/self/exe", self, sizeof(self) - 1);
    if (!image || *image != '/' || !mount || n <= 0) return out;
    self[n] = 0;
    /* Programs that an AppImage starts inherit its variables, but don't run from inside it. */
    if (!realpath(mount, folder) || !realpath(image, real)) return out;
    const size_t inside = strlen(folder);
    if (strncmp(self, folder, inside) || self[inside] != '/' || access(real, W_OK) ||
            strlen(real) >= sizeof(out.path)) return out;
    memcpy(out.path, real, strlen(real) + 1);
    out.kind = VV_PLACE_APPIMAGE;
    return out;
}
#else
#include "../update.h"

VvInstalled vv_installed(void) { return (VvInstalled){0}; }
#endif
