#if defined(__linux__)
#include "bus.h"

static void apply(LinuxApp *app, const char *space, const char *key, BusIter *value) {
    BusIter inner = *value;
    uint32_t number = 0, yes = 1;
    while (bus.kind(&inner) == BUS_VARIANT) { BusIter deeper; bus.enter(&inner, &deeper); inner = deeper; }
    if (!strcmp(space, "org.gnome.desktop.interface")) {
        if (strcmp(key, "enable-animations") || !bus_take(&inner, BUS_BOOL, &yes)) return;
        app->hub->reduced_motion = !yes;
        vv_dirty_all(app->hub);
        return;
    }
    if (strcmp(space, "org.freedesktop.appearance") || !bus_take(&inner, BUS_UINT, &number)) return;
    if (!strcmp(key, "color-scheme")) {
        if (app->count) vv_appearance(app->hub, number == 1);
        else app->hub->dark = number == 1;
    } else if (!strcmp(key, "reduced-motion")) {
        app->hub->reduced_motion = number == 1;
        vv_dirty_all(app->hub);
    }
}

void bus_setting(LinuxApp *app, BusMessage *signal) {
    BusIter args;
    const char *space, *key;
    if (bus.first(signal, &args) && bus_take(&args, BUS_STRING, &space) && bus_take(&args, BUS_STRING, &key))
        apply(app, space, key, &args);
}

static void all(LinuxApp *app, BusMessage *reply, void *data) {
    BusIter args, spaces;
    (void)data;
    app->bus->settled = true;
    if (!reply || !bus.first(reply, &args) || bus.kind(&args) != BUS_ARRAY) return;
    for (bus.enter(&args, &spaces); bus.kind(&spaces) == BUS_ENTRY; bus.next(&spaces)) {
        BusIter space, keys;
        const char *name, *key;
        bus.enter(&spaces, &space);
        if (!bus_take(&space, BUS_STRING, &name) || bus.kind(&space) != BUS_ARRAY) continue;
        for (bus.enter(&space, &keys); bus.kind(&keys) == BUS_ENTRY; bus.next(&keys)) {
            BusIter entry;
            bus.enter(&keys, &entry);
            if (bus_take(&entry, BUS_STRING, &key)) apply(app, name, key, &entry);
        }
    }
}

void linux_settings(LinuxApp *app) {
    if (!bus_has(app->bus, BUS_PORTAL)) return;
    BusMessage *m = bus.call(BUS_PORTAL, BUS_PORTAL_PATH, "org.freedesktop.portal.Settings", "ReadAll");
    if (!m) return;
    BusIter args, names;
    bus.append(m, &args);
    bus.begin(&args, BUS_ARRAY, "s", &names);
    bus_text(&names, BUS_STRING, "org.freedesktop.appearance");
    bus_text(&names, BUS_STRING, "org.gnome.desktop.interface");
    bus.end(&args, &names);
    if (!bus_later(app, m, all, NULL)) return;
    for (const double until = vv_now() + 0.3; !app->bus->settled && vv_now() < until;)
        if (!bus.wait(app->bus->link, 20)) return;
}
#else
typedef int vivid_settings_linux_unused;
#endif
