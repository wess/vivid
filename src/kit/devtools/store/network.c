#include "store.h"

enum { URL = 8 * 1024, BODY = 64 * 1024, WORD = 256 };

static double total(const VividDevRequest *r) {
    double sum = 0;
    for (unsigned i = 0; i < VV_DEV_PHASES; ++i) sum += r->phases[i];
    return sum;
}

/* Times come from outside, and NaN would spoil every sum. */
static double sane(double value) { return isfinite(value) && value > 0 ? value : 0; }

static void fill(VvPack *p, const void *input, double now) {
    VividDevRequest r = *(const VividDevRequest *)input;
    VvRequestRecord *out = vv_dev_pack_room(p, sizeof(*out));
    r.method = vv_dev_pack_text(p, r.method && *r.method ? r.method : "GET", 32);
    r.url = vv_dev_pack_text(p, r.url ? r.url : "", URL);
    r.status_text = vv_dev_pack_text(p, r.status_text, WORD);
    r.protocol = vv_dev_pack_text(p, r.protocol, WORD);
    r.address = vv_dev_pack_text(p, r.address, WORD);
    r.priority = vv_dev_pack_text(p, r.priority, WORD);
    r.sent = vv_dev_pack_pairs(p, r.sent, &r.sent_count);
    r.received = vv_dev_pack_pairs(p, r.received, &r.received_count);
    r.body = vv_dev_pack_text(p, r.body, BODY);
    r.reply = vv_dev_pack_text(p, r.reply, BODY);
    r.error = vv_dev_pack_text(p, r.error, 1024);
    r.source.file = vv_dev_pack_text(p, r.source.file, 1024);
    if ((unsigned)r.kind >= VV_DEV_KINDS) r.kind = VV_DEV_OTHER;
    if ((unsigned)r.state > VV_DEV_CANCELED) r.state = VV_DEV_PENDING;
    for (unsigned i = 0; i < VV_DEV_PHASES; ++i) r.phases[i] = sane(r.phases[i]);
    r.started = isfinite(r.started) && r.started > 0 ? r.started : now;
    r.duration = sane(r.duration);
    if (r.duration <= 0) r.duration = total(&r);
    if (r.duration <= 0 && r.state != VV_DEV_PENDING) r.duration = sane(now - r.started);
    if (out) *out = (VvRequestRecord){.request = r};
}

static void event(VvDev *dev, const VividDevRequest *r) {
    char name[96];
    const char *cut = strpbrk(r->url, "?#");
    const int bytes = (int)(cut ? cut - r->url : (ptrdiff_t)strlen(r->url));
    const int skip = bytes > 72 ? bytes - 72 : 0;
    snprintf(name, sizeof(name), "%.12s %s%.*s", r->method, skip ? "\xe2\x80\xa6" : "",
        bytes - skip, r->url + skip);
    vv_dev_event_push(dev, &(VividDevEvent){VV_DEV_NETWORK, name, r->started, r->duration, r->source});
}

uint64_t vivid_dev_begin(Vivid *ui, VividDevRequest request) {
    VvDev *dev = vv_dev(ui);
    VvRequestRecord *record = dev ? (VvRequestRecord *)(void *)vv_dev_pack_record(fill, &request,
        vv_dev_now(dev)) : NULL;
    if (!record) return 0;
    vv_dev_lock(dev);
    uint64_t id = record->head.id = ++dev->next;
    if (vv_dev_ring_push(&dev->requests, &record->head)) {
        if (record->request.state != VV_DEV_PENDING) event(dev, &record->request);
        vv_dev_tell(dev);
    } else {
        id = 0;
    }
    vv_dev_unlock(dev);
    return id;
}

static void merge(VividDevRequest *r, const VividDevRequest *more, double now) {
#define TAKE(member) if (more->member) r->member = more->member
    TAKE(method); TAKE(url); TAKE(kind); TAKE(status); TAKE(status_text); TAKE(protocol); TAKE(address);
    TAKE(priority); TAKE(transferred); TAKE(size); TAKE(cached); TAKE(body); TAKE(reply); TAKE(error);
#undef TAKE
    if (more->sent && more->sent_count) { r->sent = more->sent; r->sent_count = more->sent_count; }
    if (more->received && more->received_count) {
        r->received = more->received;
        r->received_count = more->received_count;
    }
    if (more->source.file) r->source = more->source;
    if (more->started > 0) r->started = more->started;
    if (total(more) > 0) memcpy(r->phases, more->phases, sizeof(r->phases));
    r->state = more->state ? more->state : VV_DEV_FINISHED;
    r->duration = more->duration > 0 ? more->duration : total(r) > 0 ? total(r) : sane(now - r->started);
}

void vivid_dev_finish(Vivid *ui, uint64_t request, VividDevRequest result) {
    VvDev *dev = vv_dev(ui);
    unsigned at;
    if (!dev || !request) return;
    for (unsigned i = 0; i < VV_DEV_PHASES; ++i) result.phases[i] = sane(result.phases[i]);
    const double now = vv_dev_now(dev);
    vv_dev_lock(dev);
    const VvRequestRecord *old = (const VvRequestRecord *)(void *)vv_dev_ring_find(&dev->requests, request,
        &at);
    if (old) {
        VividDevRequest next = old->request;
        merge(&next, &result, now);
        /* The copy comes first, because it takes strings from the old record. */
        VvRequestRecord *record = (VvRequestRecord *)(void *)vv_dev_pack_record(fill, &next, now);
        if (record) record->head.id = request;
        if (vv_dev_ring_replace(&dev->requests, at, record ? &record->head : NULL))
            event(dev, &record->request);
        vv_dev_tell(dev);
    }
    vv_dev_unlock(dev);
}

size_t vivid_dev_requests(Vivid *ui, VividDevRequested *requests, size_t capacity) {
    VvDev *dev = vv_dev(ui);
    if (!dev) return 0;
    vv_dev_lock(dev);
    const size_t total = dev->requests.count;
    for (size_t i = 0; requests && i < total && i < capacity; ++i) {
        const VvRequestRecord *r = (const VvRequestRecord *)(void *)vv_dev_ring_at(&dev->requests,
            (unsigned)(total - 1 - i));
        const VvRequestRecord *copy = vv_dev_pack_frame(ui, fill, &r->request, r->request.started);
        requests[i] = (VividDevRequested){r->head.id, copy ? copy->request : (VividDevRequest){.method = "",
            .url = "", .state = r->request.state}};
    }
    vv_dev_unlock(dev);
    return total;
}

bool vv_dev_request_scheme(const char *url, size_t *bytes) {
    const char *end = strstr(url, "://");
    *bytes = end ? (size_t)(end - url) : 0;
    return end != NULL;
}

static const char *host(const char *url, size_t *bytes) {
    size_t scheme;
    if (vv_dev_request_scheme(url, &scheme)) url += scheme + 3;
    *bytes = strcspn(url, "/?#");
    return url;
}

static const char *part(Vivid *ui, const char *text, size_t bytes) {
    char *out = vivid_copy(ui, text, bytes + 1);
    if (out) out[bytes] = 0;
    return out ? out : "";
}

const char *vv_dev_request_domain(Vivid *ui, const char *url) {
    size_t scheme, bytes;
    if (!vv_dev_request_scheme(url, &scheme)) return "";
    const char *from = host(url, &bytes);
    const char *user = memchr(from, '@', bytes); /* A name and password stay out of the table. */
    if (user) { bytes -= (size_t)(user + 1 - from); from = user + 1; }
    return part(ui, from, bytes);
}

const char *vv_dev_request_name(Vivid *ui, const char *url) {
    size_t scheme, bytes;
    const char *path = url;
    if (vv_dev_request_scheme(url, &scheme)) { path = host(url, &bytes); path += bytes; }
    size_t end = strcspn(path, "?#");
    while (end && path[end - 1] == '/') end--;
    size_t start = end;
    while (start && path[start - 1] != '/') start--;
    if (end > start) return part(ui, path + start, end - start);
    const char *domain = vv_dev_request_domain(ui, url);
    return *domain ? domain : *url ? url : "/";
}
