#if defined(__linux__)
#include "bus.h"
#include "library.h"

#include <unistd.h>

BusApi bus;

static bool load(void) {
    static bool tried, found;
    const LinuxSymbol symbols[] = {
        {"dbus_threads_init_default", &bus.threads}, {"dbus_bus_get_private", &bus.open},
        {"dbus_connection_set_exit_on_disconnect", &bus.exits}, {"dbus_connection_close", &bus.close},
        {"dbus_connection_unref", &bus.unref}, {"dbus_bus_get_unique_name", &bus.name},
        {"dbus_connection_get_unix_fd", &bus.descriptor}, {"dbus_connection_read_write", &bus.read},
        {"dbus_connection_read_write_dispatch", &bus.wait}, {"dbus_connection_dispatch", &bus.dispatch},
        {"dbus_connection_flush", &bus.flush}, {"dbus_connection_add_filter", &bus.filter},
        {"dbus_bus_add_match", &bus.match}, {"dbus_connection_send", &bus.send},
        {"dbus_connection_send_with_reply", &bus.later}, {"dbus_connection_send_with_reply_and_block",
        &bus.ask}, {"dbus_pending_call_set_notify", &bus.notify}, {"dbus_pending_call_steal_reply",
        &bus.steal}, {"dbus_pending_call_unref", &bus.forget}, {"dbus_message_new_method_call", &bus.call},
        {"dbus_message_unref", &bus.drop}, {"dbus_message_get_type", &bus.type}, {"dbus_message_get_path",
        &bus.path}, {"dbus_message_is_signal", &bus.signal}, {"dbus_message_iter_init", &bus.first},
        {"dbus_message_iter_get_arg_type", &bus.kind}, {"dbus_message_iter_get_basic", &bus.get},
        {"dbus_message_iter_recurse", &bus.enter}, {"dbus_message_iter_next", &bus.next},
        {"dbus_message_iter_init_append", &bus.append}, {"dbus_message_iter_append_basic", &bus.basic},
        {"dbus_message_iter_open_container", &bus.begin}, {"dbus_message_iter_close_container", &bus.end},
    };
    if (!tried)
        found = linux_library("libdbus-1.so.3", symbols, sizeof(symbols) / sizeof(*symbols)) && bus.threads();
    tried = true;
    return found;
}

/* Without an address, libdbus would start a bus of its own. */
bool linux_bus_present(void) {
    const char *address = getenv("DBUS_SESSION_BUS_ADDRESS"), *directory = getenv("XDG_RUNTIME_DIR");
    char path[512];
    if (address && *address) return true;
    const int n = directory ? snprintf(path, sizeof(path), "%s/bus", directory) : -1;
    return n > 0 && (size_t)n < sizeof(path) && !access(path, F_OK);
}

static int heard(BusLink *link, BusMessage *m, void *data) {
    enum { HANDLED, NOT_YET };
    (void)link;
    if (bus.signal(m, "org.freedesktop.portal.Request", "Response")) bus_answered(data, m);
    else if (bus.signal(m, "org.freedesktop.portal.Settings", "SettingChanged")) bus_setting(data, m);
    else return NOT_YET;
    return HANDLED;
}

void linux_bus_poll(LinuxApp *app) {
    enum { REMAINS = 0 };
    LinuxBus *b = app->bus;
    if (!b || !b->link) return;
    const bool alive = bus.read(b->link, 0);
    while (bus.dispatch(b->link) == REMAINS) {}
    if (alive) return;
    linux_unwatch(app, b->fd);
    bus.close(b->link);
    bus.unref(b->link);
    b->link = NULL;
}

static void ready(void *data, short events) { (void)events; linux_bus_poll(data); }

void linux_bus_open(LinuxApp *app) {
    LinuxBus *b = linux_bus_present() && load() ? calloc(1, sizeof(*b)) : NULL;
    if (!b) return;
    b->link = bus.open(0, NULL);
    if (b->link) bus.exits(b->link, false);
    if (!b->link || !bus.descriptor(b->link, &b->fd) || !linux_watch(app, b->fd, POLLIN, ready, app) ||
        !bus.filter(b->link, heard, app, NULL)) {
        if (b->link) { linux_unwatch(app, b->fd); bus.close(b->link); bus.unref(b->link); }
        free(b);
        return;
    }
    app->bus = b;
    bus.match(b->link, "type='signal',interface='org.freedesktop.portal.Request',member='Response'", NULL);
    bus.match(b->link, "type='signal',interface='org.freedesktop.portal.Settings',member='SettingChanged'",
        NULL);
}

void linux_bus_close(LinuxApp *app) {
    LinuxBus *b = app->bus;
    if (!b) return;
    if (b->link) {
        linux_unwatch(app, b->fd);
        bus.flush(b->link);
        bus.close(b->link);
        while (!bus.dispatch(b->link)) {}
        bus.unref(b->link);
    }
    while (b->picks) {
        BusPick *next = b->picks->next;
        free(b->picks->path);
        free(b->picks);
        b->picks = next;
    }
    free(b);
    app->bus = NULL;
}

static bool listed(LinuxBus *b, const char *method, const char *name) {
    BusMessage *m = bus.call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", method);
    BusMessage *reply = m ? bus.ask(b->link, m, 1000, NULL) : NULL;
    BusIter args, names;
    bool found = false;
    if (m) bus.drop(m);
    if (!reply) return false;
    if (bus.first(reply, &args) && bus.kind(&args) == BUS_ARRAY) {
        bus.enter(&args, &names);
        for (const char *text; !found && bus_take(&names, BUS_STRING, &text);) found = !strcmp(text, name);
    }
    bus.drop(reply);
    return found;
}

bool bus_has(LinuxBus *b, const char *name) {
    return b && b->link && (listed(b, "ListNames", name) || listed(b, "ListActivatableNames", name));
}

typedef struct { LinuxApp *app; BusReply reply; void *data; } Later;

static void replied(BusPending *pending, void *data) {
    enum { RETURN = 2 };
    const Later *l = data;
    BusMessage *m = bus.steal(pending);
    l->reply(l->app, m && bus.type(m) == RETURN ? m : NULL, l->data);
    if (m) bus.drop(m);
}

bool bus_later(LinuxApp *app, BusMessage *m, BusReply reply, void *data) {
    BusPending *pending = NULL;
    Later *l = malloc(sizeof(*l));
    bool ok = l && bus.later(app->bus->link, m, &pending, INT32_MAX) && pending;
    if (ok) {
        *l = (Later){app, reply, data};
        ok = bus.notify(pending, replied, l, free);
        bus.flush(app->bus->link);
    }
    if (pending) bus.forget(pending);
    if (!ok) free(l);
    bus.drop(m);
    return ok;
}

void bus_text(BusIter *to, int type, const char *text) {
    char *clean = linux_clean(text);
    const char *value = clean ? clean : "";
    bus.basic(to, type, &value);
    free(clean);
}

void bus_option(BusIter *options, const char *key, int type, const void *value) {
    const char signature[2] = {(char)type, 0};
    BusIter entry, variant;
    bus.begin(options, BUS_ENTRY, NULL, &entry);
    bus.basic(&entry, BUS_STRING, &key);
    bus.begin(&entry, BUS_VARIANT, signature, &variant);
    if (type == BUS_STRING) bus_text(&variant, type, value);
    else bus.basic(&variant, type, value);
    bus.end(&entry, &variant);
    bus.end(options, &entry);
}

bool bus_take(BusIter *from, int type, void *value) {
    if (bus.kind(from) != type) return false;
    bus.get(from, value);
    bus.next(from);
    return true;
}
#else
typedef int vivid_bus_linux_unused;
#endif
