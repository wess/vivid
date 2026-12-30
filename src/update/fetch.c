#include "update.h"

#if defined(__APPLE__)
const char *vv_curl = "/usr/bin/curl";
#else
const char *vv_curl = "curl";
#endif

typedef struct { VvSink sink; void *context; uint64_t left; } Limit;

static bool limited(void *context, const uint8_t *data, size_t bytes) {
    Limit *l = context;
    if (bytes > l->left) return false;
    l->left -= bytes;
    return l->sink(l->context, data, bytes);
}

bool vv_fetch(const char *url, const char *agent, const char *accept, uint64_t most, VvSink sink,
              void *context, const atomic_bool *cancel) {
    if (!url || strncmp(url, "https://", 8)) return false;
    /* No total time, since a large file on a slow line is fine. */
    const char *const arguments[] = {
        vv_curl, "-q", "-sLg", "--fail", "--proto", "=https", "--proto-redir", "=https", "--max-redirs", "10",
        "--connect-timeout", "30", "--speed-limit", "1024", "--speed-time", "60", "-H", accept,
        "-A", agent, "--", url, NULL};
    Limit limit = {sink, context, most};
    return vv_process(arguments, limited, &limit, cancel) == 0;
}

typedef struct { char *text; size_t bytes, room; } Text;

static bool gather(void *context, const uint8_t *data, size_t bytes) {
    Text *t = context;
    if (bytes >= t->room - t->bytes) {
        size_t room = t->room ? t->room : 16384;
        while (bytes >= room - t->bytes) room *= 2; /* The limit keeps this far from overflow. */
        char *more = realloc(t->text, room);
        if (!more) return false;
        t->text = more;
        t->room = room;
    }
    memcpy(t->text + t->bytes, data, bytes);
    t->bytes += bytes;
    t->text[t->bytes] = 0;
    return true;
}

void *vivid_fetch(const char *url, size_t *bytes, void *context) {
    Text t = {0};
    if (!bytes) return NULL;
    *bytes = 0;
    if (!vv_fetch(url, context ? context : "Vivid", "Accept: */*", 64 << 20, gather, &t, vv_asset_cancel()) || !t.text) {
        free(t.text);
        return NULL;
    }
    *bytes = t.bytes;
    return t.text;
}

char *vv_fetch_text(const char *url, const char *agent, size_t *bytes, const atomic_bool *cancel) {
    Text t = {0};
    if (!vv_fetch(url, agent, VV_ACCEPT, 8 << 20, gather, &t, cancel) || !t.text) {
        free(t.text);
        return NULL;
    }
    if (bytes) *bytes = t.bytes;
    return t.text;
}
