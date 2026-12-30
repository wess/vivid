#if defined(__linux__)
#include "bus.h"

static void finish(LinuxApp *app, BusPick *pick, const char *paths) {
    for (BusPick **at = &app->bus->picks; *at; at = &(*at)->next) if (*at == pick) {
        *at = pick->next;
        break;
    }
    const LinuxWindow *w = linux_find(app, pick->ui);
    if (w && !w->closed)
        vv_app_event(w->ui, (VividEvent){.kind = VV_FILES, .action = pick->action, .text = paths});
    free(pick->path);
    free(pick);
}

static char *uris(BusIter *results) {
    char *out = NULL;
    size_t used = 0;
    for (; bus.kind(results) == BUS_ENTRY; bus.next(results)) {
        BusIter entry, variant, list;
        const char *key, *uri;
        bus.enter(results, &entry);
        if (!bus_take(&entry, BUS_STRING, &key) || strcmp(key, "uris") || bus.kind(&entry) != BUS_VARIANT)
            continue;
        bus.enter(&entry, &variant);
        if (bus.kind(&variant) != BUS_ARRAY) continue;
        for (bus.enter(&variant, &list); bus_take(&list, BUS_STRING, &uri);) {
            const size_t n = strlen(uri);
            char *grown = realloc(out, used + n + 2);
            if (!grown) break;
            out = grown;
            memcpy(out + used, uri, n);
            used += n;
            out[used++] = '\n';
            out[used] = 0;
        }
    }
    return out;
}

void bus_answered(LinuxApp *app, BusMessage *signal) {
    const char *path = bus.path(signal);
    BusPick *pick = app->bus->picks;
    while (pick && (!path || strcmp(pick->path, path))) pick = pick->next;
    if (!pick) return;
    BusIter args, results;
    uint32_t code = 1;
    char *list = NULL;
    if (bus.first(signal, &args) && bus_take(&args, BUS_UINT, &code) && !code &&
            bus.kind(&args) == BUS_ARRAY) {
        bus.enter(&args, &results);
        list = uris(&results);
    }
    char *paths = list ? linux_paths(list) : NULL;
    free(list);
    finish(app, pick, paths);
    free(paths);
}

static void started(LinuxApp *app, BusMessage *reply, void *data) {
    BusPick *pick = app->bus->picks;
    BusIter args;
    const char *path;
    while (pick && pick != data) pick = pick->next;
    if (!pick) return;
    if (!reply || !bus.first(reply, &args) || !bus_take(&args, BUS_PATH, &path)) {
        finish(app, pick, NULL);
        return;
    }
    char *copy = strcmp(path, pick->path) ? vv_strdup(path) : NULL;
    if (copy) { free(pick->path); pick->path = copy; }
}

static BusIter value(BusIter *options, const char *key, const char *signature, BusIter *entry) {
    BusIter variant;
    bus.begin(options, BUS_ENTRY, NULL, entry);
    bus.basic(entry, BUS_STRING, &key);
    bus.begin(entry, BUS_VARIANT, signature, &variant);
    return variant;
}

static void folder(BusIter *options, const char *path) {
    BusIter entry, variant = value(options, "current_folder", "ay", &entry), bytes;
    bus.begin(&variant, BUS_ARRAY, "y", &bytes);
    for (const char *p = path;; ++p) { bus.basic(&bytes, BUS_BYTE, p); if (!*p) break; }
    bus.end(&variant, &bytes);
    bus.end(&entry, &variant);
    bus.end(options, &entry);
}

static void pattern(const char *type, char *out, size_t size) {
    size_t used = (size_t)snprintf(out, size, "*.");
    for (; *type && used + 5 < size; ++type) {
        const char low = (char)(*type | 32);
        if (low < 'a' || low > 'z') { out[used++] = *type; continue; }
        const char pair[4] = {'[', low, (char)(low - 32), ']'};
        memcpy(out + used, pair, 4);
        used += 4;
    }
    out[used] = 0;
}

static void filter(BusIter *options, const char *const *types) {
    BusIter entry, variant = value(options, "filters", "a(sa(us))", &entry), list, one, patterns;
    char label[256] = "", text[256];
    for (size_t i = 0, used = 0; types[i] && used < sizeof(label) - 1; ++i)
        used += (size_t)snprintf(label + used, sizeof(label) - used, "%s*.%s", i ? ", " : "", types[i]);
    bus.begin(&variant, BUS_ARRAY, "(sa(us))", &list);
    bus.begin(&list, BUS_STRUCT, NULL, &one);
    bus_text(&one, BUS_STRING, label);
    bus.begin(&one, BUS_ARRAY, "(us)", &patterns);
    for (size_t i = 0; types[i]; ++i) {
        const uint32_t glob = 0;
        BusIter item;
        pattern(types[i], text, sizeof(text));
        bus.begin(&patterns, BUS_STRUCT, NULL, &item);
        bus.basic(&item, BUS_UINT, &glob);
        bus_text(&item, BUS_STRING, text);
        bus.end(&patterns, &item);
    }
    bus.end(&one, &patterns);
    bus.end(&list, &one);
    bus.end(&variant, &list);
    bus.end(&entry, &variant);
    bus.end(options, &entry);
}

bool linux_pick(void *data, Vivid *ui, const VividPicker *p, unsigned action) {
    LinuxApp *app = data;
    LinuxWindow *w = linux_find(app, ui);
    if (!w || w->closed || !bus_has(app->bus, BUS_PORTAL)) return false;
    char token[32], sender[128], path[256];
    snprintf(token, sizeof(token), "vivid%u", ++app->bus->tokens);
    snprintf(sender, sizeof(sender), "%s", bus.name(app->bus->link) + 1);
    for (char *c = sender; *c; ++c) if (*c == '.') *c = '_';
    snprintf(path, sizeof(path), BUS_PORTAL_PATH "/request/%s/%s", sender, token);
    BusPick *pick = calloc(1, sizeof(*pick));
    BusMessage *m = bus.call(BUS_PORTAL, BUS_PORTAL_PATH, "org.freedesktop.portal.FileChooser",
        p->save ? "SaveFile" : "OpenFile");
    if (!pick || !m || !(pick->path = vv_strdup(path))) {
        if (m) bus.drop(m);
        free(pick);
        return false;
    }
    pick->ui = ui;
    pick->action = action;
    char *parent = app->back->handle(w);
    const uint32_t yes = 1;
    BusIter args, options;
    bus.append(m, &args);
    bus_text(&args, BUS_STRING, parent ? parent : "");
    bus_text(&args, BUS_STRING, p->title ? p->title : p->save ? "Save" : "Open");
    bus.begin(&args, BUS_ARRAY, "{sv}", &options);
    bus_option(&options, "handle_token", BUS_STRING, token);
    if (p->button) bus_option(&options, "accept_label", BUS_STRING, p->button);
    if (p->multiple && !p->save) bus_option(&options, "multiple", BUS_BOOL, &yes);
    if (p->folders && !p->save) bus_option(&options, "directory", BUS_BOOL, &yes);
    if (p->name && p->save) bus_option(&options, "current_name", BUS_STRING, p->name);
    if (p->directory) folder(&options, p->directory);
    if (p->types && p->types[0] && !p->folders) filter(&options, p->types);
    bus.end(&args, &options);
    free(parent);
    pick->next = app->bus->picks;
    app->bus->picks = pick;
    if (bus_later(app, m, started, pick)) return true;
    app->bus->picks = pick->next;
    free(pick->path);
    free(pick);
    return false;
}

bool linux_reveal(LinuxApp *app, const char *path) {
    static const char name[] = "org.freedesktop.FileManager1";
    char *uri = bus_has(app->bus, name) ? linux_uri(path) : NULL;
    BusMessage *m = uri ? bus.call(name, "/org/freedesktop/FileManager1", name, "ShowItems") : NULL;
    if (m) {
        BusIter args, list;
        bus.append(m, &args);
        bus.begin(&args, BUS_ARRAY, "s", &list);
        bus_text(&list, BUS_STRING, uri);
        bus.end(&args, &list);
        bus_text(&args, BUS_STRING, "");
        bus.send(app->bus->link, m, NULL);
        bus.flush(app->bus->link);
        bus.drop(m);
    }
    free(uri);
    return m != NULL;
}
#else
typedef int vivid_portal_linux_unused;
#endif
