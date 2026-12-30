#include "../kit.h"
#include <vivid/kit/feedback.h>
#include <vivid/kit/update.h>

typedef struct { VvWire wire; VividUpdater *updater; bool own; } Offer;

static bool working(VividUpdateStage s) { return s >= VV_UPDATE_DOWNLOADING && s <= VV_UPDATE_INSTALLING; }

static bool dismiss(Vivid *ui, const VvWire *wire) {
    return vv_send(ui, wire, (VividEvent){.kind = VV_DISMISS});
}

static bool later(Vivid *ui, const VividEvent *e, void *context) {
    return e->kind == VV_PRESS && dismiss(ui, &((const Offer *)context)->wire);
}

static bool notes(Vivid *ui, const VividEvent *e, void *context) {
    return e->kind == VV_PRESS &&
        vivid_open_url(ui, vivid_update_status(((const Offer *)context)->updater).page);
}

static bool accept(Vivid *ui, const VividEvent *e, void *context) {
    const Offer *o = context;
    if (e->kind != VV_PRESS) return false;
    const VividUpdateStatus s = vivid_update_status(o->updater);
    if (s.stage == VV_UPDATE_INSTALLED) return vivid_update_restart(ui, o->updater);
    if (o->own) return vv_send(ui, &o->wire, (VividEvent){.kind = VV_SUBMIT});
    if (s.installable) return vivid_update_install(ui, o->updater, o->wire.action);
    vivid_open_url(ui, s.page);
    dismiss(ui, &o->wire);
    return true;
}

static bool escape(Vivid *ui, const VividEvent *e, void *context) {
    const Offer *o = context;
    return e->kind == VV_DISMISS && !working(vivid_update_status(o->updater).stage) && dismiss(ui, &o->wire);
}

static float percent(const VividUpdateStatus *s) {
    switch (s->stage) {
        case VV_UPDATE_DOWNLOADING:
            return s->total ? 85 * vv_clamp((float)((double)s->done / (double)s->total), 0, 1) : 0;
        case VV_UPDATE_VERIFYING: return 87;
        case VV_UPDATE_PREPARING: return 90;
        case VV_UPDATE_INSTALLING: return 95;
        default: return 100;
    }
}

static const char *step(VividUpdateStage s) {
    return s == VV_UPDATE_DOWNLOADING ? "Downloading" : s == VV_UPDATE_VERIFYING ? "Verifying" :
           s == VV_UPDATE_PREPARING ? "Unpacking" : "Installing";
}

static void status(Vivid *ui, VividId parent, const VividTheme *t, const VividUpdater *u,
                   const VividUpdateStatus *s) {
    const float small = vv_letters(t, VV_XS, VV_XS);
    const double mega = 1e6;
    const VividId box = vivid_node(ui, parent, (VividNode){.width = VV_FILL, .min_height = 48,
        .gap = 8, .align = VV_STRETCH});
    if (s->stage == VV_UPDATE_FAILED) {
        vivid_alert(ui, box, (VividAlert){.title = "The update failed",
            .message = vivid_format(ui, "%s", s->error), .color = VV_DANGER});
        return;
    }
    if (working(s->stage)) {
        vivid_progress(ui, box, (VividProgress){.value = percent(s), .size = VV_SM, .label = step(s->stage)});
        const VividId row = vivid_node(ui, box, (VividNode){.flow = VV_ROW, .justify = VV_BETWEEN});
        vivid_node(ui, row, vv_line(t, step(s->stage), small, t->dimmed));
        if (s->stage == VV_UPDATE_DOWNLOADING && s->total)
            vivid_node(ui, row,
                vv_line(t, vivid_format(ui, "%.1f of %.1f MB", (double)s->done / mega,
                (double)s->total / mega), small, t->dimmed));
        return;
    }
    VividNode n = vv_line(t,
        s->stage == VV_UPDATE_INSTALLED ?
        "The new version is ready. It runs the next time the application starts." :
        s->installable ? vivid_format(ui, "%s downloads the update, installs it and restarts.",
        vivid_update_app(u)) : "Get the new version from its download page.",
        vv_letters(t, VV_SM, VV_SM), t->text);
    n.wrap = true;
    vivid_node(ui, box, n);
}

VividId vivid_updateprompt(Vivid *ui, VividId parent, VividUpdatePrompt p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, "updateprompt");
    VividUpdateStatus s = vivid_update_status(p.updater);
    s.installable |= p.own;
    const Offer offer = {VV_WIRE(key, p), p.updater, p.own};
    Offer *o = vivid_copy(ui, &offer, sizeof(offer));
    const bool busy = working(s.stage);
    VividNode n = {.id = key, .role = VV_GROUP, .label = "Software update", .width = VV_FILL, .gap = 8,
        .align = VV_STRETCH, .handler = escape, .context = o};
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    if (!o || !p.updater) return box;
    VividNode title = vv_line(t, vivid_format(ui, "%s %s is available", vivid_update_app(p.updater),
        s.version), vv_letters(t, VV_MD, VV_MD), t->text);
    title.weight = 600;
    title.wrap = true;
    vivid_node(ui, box, title);
    vivid_node(ui, box, vv_line(t, vivid_format(ui, "You have %s.", vivid_update_version(p.updater)),
        vv_letters(t, VV_XS, VV_XS), t->dimmed));
    status(ui, box, t, p.updater, &s);
    const VividId row = vivid_node(ui, box, (VividNode){.flow = VV_ROW, .gap = 8, .justify = VV_ALIGN_END,
        .wrap = true, .margin = {8, 0, 0, 0}});
    vivid_pushbutton(ui, row, (VividPushButton){.label = "Release notes", .id = vivid_subkey(key, "notes"),
        .variant = VV_SUBTLE, .disabled = busy || !*s.page, .on = notes, .context = o});
    vivid_pushbutton(ui, row, (VividPushButton){.label = "Later", .id = vivid_subkey(key, "later"),
        .variant = VV_NEUTRAL, .disabled = busy, .on = later, .context = o});
    vivid_pushbutton(ui, row, (VividPushButton){.id = vivid_subkey(key, "accept"), .loading = busy,
        .on = accept, .context = o, .autofocus = true,
        .label = busy ? "Updating" : s.stage == VV_UPDATE_FAILED ? "Try again" :
        s.stage == VV_UPDATE_INSTALLED ? "Restart now" : s.installable ? "Update and restart" :
        "Open download page"});
    return box;
}

VividId vivid_updatenotice(Vivid *ui, VividId parent, VividUpdateNotice p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, "updatenotice");
    const VividUpdateStatus s = vivid_update_status(p.updater);
    const Offer offer = {.wire = VV_WIRE(key, p), .updater = p.updater};
    Offer *o = vivid_copy(ui, &offer, sizeof(offer));
    VividNode n = {.id = key, .role = VV_GROUP, .label = "Software update", .width = VV_FILL, .gap = 8,
        .align = VV_STRETCH, .handler = escape, .context = o};
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    if (!o || !p.updater) return box;
    const char *app = vivid_update_app(p.updater);
    const bool failed = s.stage == VV_UPDATE_UNREACHABLE, pending = s.stage == VV_UPDATE_PENDING,
        checking = s.stage == VV_UPDATE_CHECKING;
    VividNode title = vv_line(t, checking ? "Checking for updates" : failed ? "Couldn't check for updates" :
        pending ? vivid_format(ui, "%s %s is on its way", app, s.version) : "You're up to date",
        vv_letters(t, VV_MD, VV_MD), t->text);
    title.weight = 600;
    title.wrap = true;
    vivid_node(ui, box, title);
    VividNode detail = vv_line(t, checking ? "This takes a few seconds." : failed ? vivid_format(ui,
        "%s. Try again later.", s.error) : pending ? "It isn't ready for this system yet. Check again soon." :
        vivid_format(ui, "%s %s is the latest version.", app, vivid_update_version(p.updater)),
        vv_letters(t, VV_SM, VV_SM), t->dimmed);
    detail.wrap = true;
    vivid_node(ui, box, detail);
    const VividId row = vivid_node(ui, box, (VividNode){.flow = VV_ROW, .justify = VV_ALIGN_END,
        .margin = {8, 0, 0, 0}});
    vivid_pushbutton(ui, row, (VividPushButton){.label = "OK", .id = vivid_subkey(key, "ok"), .on = later,
        .context = o, .autofocus = true});
    return box;
}
