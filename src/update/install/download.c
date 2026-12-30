#if !defined(_WIN32)
#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#endif
#include "../update.h"

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

typedef struct { VividUpdater *update; VvDigest digest; uint64_t done; int file; double shown; } Save;

static bool save(void *context, const uint8_t *data, size_t bytes) {
    Save *s = context;
    vv_digest_add(&s->digest, data, bytes);
    s->done += bytes;
    while (bytes) {
        const ssize_t n = write(s->file, data, bytes);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        data += n;
        bytes -= (size_t)n;
    }
    const double now = vv_now();
    if (now - s->shown > 0.12) {
        s->shown = now;
        vv_lock(&s->update->lock);
        s->update->status.done = s->done;
        vv_unlock(&s->update->lock);
        vivid_send(s->update->sender, s->update->action, NULL, NULL);
    }
    return true;
}

static bool signature(VividUpdater *u, const VvAsset *asset, const char actual[65]) {
    const size_t n = strlen(asset->name);
    const VvAsset *found = NULL;
    for (size_t i = 0; i < u->release.count && !found; ++i) {
        const VvAsset *a = &u->release.assets[i];
        if (!strncmp(a->name, asset->name, n) && !strcmp(a->name + n, ".sig")) found = a;
    }
    if (!found) return vv_update_fail(u, "This release has no signature for %s", asset->name);
    char *text = vv_fetch_text(found->url, u->agent, NULL, &u->cancel);
    if (!text) return vv_update_fail(u, "The signature of the download could not be read");
    const bool ok = vv_signed(u, u->release.version, actual, text);
    free(text);
    return ok || vv_update_fail(u, "%s isn't signed by the makers of %s", asset->name, u->app);
}

static bool genuine(VividUpdater *u, const VvAsset *asset, const char actual[65]) {
    bool exclusive;
    if (u->signing && !signature(u, asset, actual)) return false;
    const VvAsset *sums = vv_release_checksum(&u->release, asset, &exclusive);
    if (!sums) return !u->checksum || vv_update_fail(u, "This release has no SHA-256 for %s", asset->name);
    char *listing = vv_fetch_text(sums->url, u->agent, NULL, &u->cancel), expected[65];
    if (!listing) return vv_update_fail(u, "The checksum of the download could not be read");
    const bool listed = vv_digest_find(listing, asset->name, expected);
    free(listing);
    if (!listed)
        return (!u->checksum && !exclusive) || vv_update_fail(u, "%s has no SHA-256 for %s",
            sums->name, asset->name);
    return !memcmp(expected, actual, 64) || vv_update_fail(u, "%s doesn't match its SHA-256", asset->name);
}

bool vv_update_download(VividUpdater *u, const VvAsset *asset, const char *path) {
    enum { UNKNOWN_SIZE = 1 << 30 };
    static const uint64_t largest = UINT64_C(4) << 30;
    if (asset->bytes > largest) return vv_update_fail(u, "The download is too large");
    vv_lock(&u->lock);
    u->status.done = 0;
    u->status.total = asset->bytes;
    vv_unlock(&u->lock);
    vv_update_stage(u, VV_UPDATE_DOWNLOADING);
    unlink(path);
    /* A new file only, because a planted link must not decide what gets written. */
    Save s = {.update = u, .file = open(path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600)};
    if (s.file < 0) return vv_update_fail(u, "The download could not be saved: %s", strerror(errno));
    vv_digest_open(&s.digest);
    const bool fetched = vv_fetch(asset->url, u->agent, VV_ACCEPT, asset->bytes ? asset->bytes : UNKNOWN_SIZE,
        save, &s, &u->cancel);
    const bool stored = !close(s.file);
    char actual[65];
    vv_digest_text(&s.digest, actual);
    if (!fetched || !stored) return vv_update_fail(u, "The download stopped early");
    if (asset->bytes && s.done != asset->bytes)
        return vv_update_fail(u, "The download is incomplete, with %llu of %llu bytes",
            (unsigned long long)s.done, (unsigned long long)asset->bytes);
    vv_update_stage(u, VV_UPDATE_VERIFYING);
    return genuine(u, asset, actual);
}
#else
typedef int VvNoDownload;
#endif
