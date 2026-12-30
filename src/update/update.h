#ifndef VV_UPDATE_H
#define VV_UPDATE_H

#include "../internal.h"
#include "../task/thread.h"
#include <vivid/update.h>

typedef struct { uint32_t h[8]; uint64_t bytes; uint8_t block[64]; } VvDigest;
void vv_digest_open(VvDigest *digest);
void vv_digest_add(VvDigest *digest, const void *data, size_t bytes);
void vv_digest_text(VvDigest *digest, char out[65]);
bool vv_digest_find(const char *listing, const char *name, char out[65]);

/* Returns the exit code, or -1 when it didn't start or was stopped. */
typedef bool (*VvSink)(void *context, const uint8_t *data, size_t bytes);
int vv_process(const char *const *arguments, VvSink sink, void *context, const atomic_bool *cancel);

extern const char *vv_curl;
#define VV_ACCEPT "Accept: application/vnd.github+json"
bool vv_fetch(const char *url, const char *agent, const char *accept, uint64_t most, VvSink sink,
              void *context, const atomic_bool *cancel);
bool vv_unhex(const char *text, uint8_t *out, size_t bytes);
/* The signed lines tie the file to an app and a version, so an old one can't pass for a new one. */
bool vv_signed(const VividUpdater *update, const char *version, const char digest[65], const char *signature);
/* The caller frees it. */
char *vv_fetch_text(const char *url, const char *agent, size_t *bytes, const atomic_bool *cancel);

typedef enum { VV_PLACE_OTHER, VV_PLACE_BUNDLE, VV_PLACE_APPIMAGE } VvInstall;
typedef struct { VvInstall kind; char path[4096]; } VvInstalled;
VvInstalled vv_installed(void);

typedef struct { char *name, *url; uint64_t bytes; } VvAsset;
typedef struct { char version[48], page[512]; VvAsset *assets; size_t count; } VvRelease;
bool vv_release_read(const char *json, size_t bytes, VvRelease *out, char error[256]);
void vv_release_free(VvRelease *release);
const VvAsset *vv_release_asset(const VvRelease *release, VvInstall kind);
/* Exclusive is a file about this asset alone, which must then have its digest. */
const VvAsset *vv_release_checksum(const VvRelease *release, const VvAsset *asset, bool *exclusive);

struct VividUpdater {
    char *app, *version, *url, *requirement, *agent, *title;
    bool checksum, stay;
    bool signing;
    uint8_t key[32];
    VvLock lock;
    VividUpdateStatus status;
    VvRelease release;
    char told[48];
    atomic_bool cancel, running;
    VvThread thread;
    bool started; /* The thread still has to be joined. */
    bool installing;
    VividSender *sender; /* The lock guards these two while a check runs. */
    unsigned action, timer;
    Vivid *window;
};
/* Used by the thread. */
void vv_update_stage(VividUpdater *update, VividUpdateStage stage);
bool vv_update_fail(VividUpdater *update, const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;
bool vv_update_download(VividUpdater *update, const VvAsset *asset, const char *path);
bool vv_install_bundle(VividUpdater *update, const char *app);
bool vv_bundle_trusted(const VividUpdater *update, const char *app);
bool vv_bundle_swap(VividUpdater *update, const char *fresh, const char *app);
bool vv_install_appimage(VividUpdater *update, const char *image);

#endif
