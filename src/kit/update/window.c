#include "../kit.h"
#include "../../update/update.h"
#include <vivid/kit/update.h>
#include <vivid/window.h>

enum { UPDATE = 1 };

static bool offers(VividUpdateStage s) { return s == VV_UPDATE_READY || s >= VV_UPDATE_DOWNLOADING; }

static void view(Vivid *ui, const void *state) {
    VividUpdater *u = (VividUpdater *)(uintptr_t)state;
    const VividTheme *t = vivid_theme(ui);
    const VividId page = vivid_node(ui, VV_ROOT, (VividNode){.id = vivid_key("page"), .role = VV_SCROLL,
        .keep_scroll = true, .width = VV_FILL, .height = VV_FILL, .padding = 20,
        .fill = t->body, .align = VV_STRETCH});
    if (offers(vivid_update_status(u).stage))
        vivid_updateprompt(ui, page, (VividUpdatePrompt){.updater = u, .action = UPDATE});
    else vivid_updatenotice(ui, page, (VividUpdateNotice){.updater = u, .action = UPDATE});
}

static bool update(void *state, VividEvent e) {
    VividUpdater *u = state;
    if (e.kind == VV_CLOSE) { u->window = NULL; return false; }
    if (e.kind == VV_DISMISS && e.action == UPDATE) return vivid_window(e.ui, VV_WINDOW_CLOSE);
    return vivid_update_event(u, e);
}

bool vivid_update_show(Vivid *ui, VividUpdater *u) {
    if (!ui || !u) return false;
    if (u->window) {
        vivid_wake(u->window);
        return vivid_window(u->window, VV_WINDOW_RAISE);
    }
    u->window = vivid_open(ui, &(VividApp){.title = u->title, .width = 440, .height = 230, .min_width = 440,
        .min_height = 230, .no_minimize = true, .view = view, .update = update}, u);
    return u->window != NULL;
}

bool vivid_update_wanted(VividUpdater *u) {
    const VividUpdateStatus s = vivid_update_status(u);
    return s.stage == VV_UPDATE_READY ||
        (s.asked && (s.stage == VV_UPDATE_CURRENT || s.stage == VV_UPDATE_PENDING ||
        s.stage == VV_UPDATE_UNREACHABLE));
}
