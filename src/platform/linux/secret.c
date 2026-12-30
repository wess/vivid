#if defined(__linux__)
#include "host.h"
#include "library.h"

typedef struct Value Value;
typedef struct {
    const char *name;
    int flags;
    struct { const char *name; int type; } attributes[32];
    int reserved;
    void *more[7];
} Schema;

static const Schema schema = {.name = "org.freedesktop.Secret.Generic", .flags = 2,
                              .attributes = {{"service", 0}, {"account", 0}}};
static struct {
    Value *(*value)(const char *, long, const char *);
    const char *(*bytes)(Value *, size_t *);
    void (*drop)(void *);
    int (*store)(const Schema *, const char *, const char *, Value *, void *, void **, ...);
    Value *(*find)(const Schema *, void *, void **, ...);
    int (*clear)(const Schema *, void *, void **, ...);
} api;

static bool ready(void) {
    static bool tried, found;
    const LinuxSymbol symbols[] = {
        {"secret_value_new", &api.value}, {"secret_value_get", &api.bytes}, {"secret_value_unref", &api.drop},
        {"secret_password_store_binary_sync", &api.store}, {"secret_password_lookup_binary_sync", &api.find},
        {"secret_password_clear_sync", &api.clear},
    };
    if (!linux_bus_present()) return false;
    if (!tried) found = linux_library("libsecret-1.so.0", symbols, sizeof(symbols) / sizeof(*symbols));
    tried = true;
    return found;
}

bool linux_secret_set(void *data, const char *service, const char *account, const void *bytes, size_t n) {
    (void)data;
    char label[256];
    Value *v = ready() && n < INT32_MAX ? api.value(n ? bytes : "", (long)n, "application/octet-stream") :
        NULL;
    if (!v) return false;
    snprintf(label, sizeof(label), "%s: %s", service, account);
    char *clean = linux_clean(label);
    const bool ok = clean && api.store(&schema, "default", clean, v, NULL, NULL, "service", service,
        "account", account, (char *)NULL);
    free(clean);
    api.drop(v);
    return ok;
}

void *linux_secret(void *data, const char *service, const char *account, size_t *n) {
    (void)data;
    Value *v = ready() ? api.find(&schema, NULL, NULL, "service", service, "account", account, (char *)NULL) :
        NULL;
    if (!v) return NULL;
    size_t size = 0;
    const char *bytes = api.bytes(v, &size);
    void *out = malloc(size + 1);
    if (out) { if (size) memcpy(out, bytes, size); *n = size; }
    api.drop(v);
    return out;
}

bool linux_secret_delete(void *data, const char *service, const char *account) {
    (void)data;
    return ready() && api.clear(&schema, NULL, NULL, "service", service, "account", account, (char *)NULL);
}
#else
typedef int vivid_secret_linux_unused;
#endif
