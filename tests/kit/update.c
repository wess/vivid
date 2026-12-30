#include "../check.h"
#include "../../src/update/update.h"
#include <vivid/kit.h>

typedef struct { VividUpdater *updater; bool notice, own; unsigned dismissed, submitted; } State;

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.width = 480, .padding = 20, .align = VV_STRETCH, .fill = vivid_theme(ui)->body) {
        if (s->notice) UpdateNotice(s->updater, .key = "panel", .action = 1);
        else UpdatePrompt(s->updater, .key = "panel", .action = 1, .own = s->own);
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.kind == VV_DISMISS && e.action == 1) s->dismissed++;
    if (e.kind == VV_SUBMIT && e.action == 1) s->submitted++;
    return true;
}

static void stage(State *s, Vivid *ui, VividUpdateStage stage) {
    s->updater->status.stage = stage;
    vivid_frame(ui, 520, 300, 1, 1);
}

static bool shows(Vivid *ui, const char *text) {
    static char tree[65536];
    FILE *file = tmpfile();
    if (!file || !vivid_tree(ui, file)) return false;
    rewind(file);
    tree[fread(tree, 1, sizeof(tree) - 1, file)] = 0;
    fclose(file);
    return strstr(tree, text) != NULL;
}

static void own(void) {
    State s = {.updater = vivid_updater(&(VividUpdaterOptions){.app = "Synapse", .version = "1.4.0",
        .url = "https://example.com"}), .own = true};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    VividUpdateStatus u = {.stage = VV_UPDATE_READY, .version = "2.0.0"};
    CHECK(vivid_update_present(ui, s.updater, u) && vivid_frame(ui, 520, 300, 1, 1) &&
        shows(ui, "Synapse 2.0.0 is available"));
    CHECK(vivid_activate(ui, "Update and restart") && s.submitted == 1 && !vivid_update_busy(s.updater));
    u.stage = VV_UPDATE_DOWNLOADING;
    u.done = 5000000;
    u.total = 20000000;
    CHECK(vivid_update_present(ui, s.updater, u) && vivid_changed(ui) && vivid_frame(ui, 520, 300, 1, 1) &&
        shows(ui, "5.0 of 20.0 MB"));
    CHECK(!vivid_update_check(ui, s.updater, 1, false) && !vivid_update_check(ui, s.updater, 1, true));
    CHECK(vivid_update_status(s.updater).stage == VV_UPDATE_DOWNLOADING);
    u.stage = VV_UPDATE_FAILED;
    memset(u.error, 'x', sizeof(u.error));
    CHECK(vivid_update_present(ui, s.updater, u) && strlen(vivid_update_status(s.updater).error) ==
        sizeof(u.error) - 1);
    CHECK(vivid_frame(ui, 520, 300, 1, 1) && vivid_activate(ui, "Try again") && s.submitted == 2);
    u.installable = true;
    CHECK(vivid_update_present(ui, s.updater, u) && !vivid_update_install(ui, s.updater, 1));
    u.stage = (VividUpdateStage)99;
    CHECK(!vivid_update_present(ui, s.updater, u) && !vivid_update_present(ui, NULL, u) &&
        !vivid_update_present(NULL, s.updater, u));
    vivid_destroy(ui);
    vivid_updater_free(s.updater);
}

int main(void) {
    own();
    State s = {.updater = vivid_updater(&(VividUpdaterOptions){.app = "Synapse", .version = "1.4.0",
        .url = "https://example.com"})};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    VividUpdateStatus *u = &s.updater->status;
    snprintf(u->version, sizeof(u->version), "1.5.0");
    stage(&s, ui, VV_UPDATE_READY);
    CHECK(shows(ui, "Synapse 1.5.0 is available") && shows(ui, "You have 1.4.0.") &&
        shows(ui, "Open download page"));
    CHECK(vivid_activate(ui, "Later") && s.dismissed == 1);
    u->installable = true;
    stage(&s, ui, VV_UPDATE_READY);
    CHECK(shows(ui, "Update and restart"));
    const float buttons = rect_of(ui, "panel").h;
    u->done = 12400000;
    u->total = 50000000;
    stage(&s, ui, VV_UPDATE_DOWNLOADING);
    CHECK(shows(ui, "12.4 of 50.0 MB") && !vivid_activate(ui, "Later") && s.dismissed == 1);
    NEAR(rect_of(ui, "panel").h, buttons);
    stage(&s, ui, VV_UPDATE_INSTALLING);
    CHECK(shows(ui, "Installing"));
    snprintf(u->error, sizeof(u->error), "The download stopped early");
    stage(&s, ui, VV_UPDATE_FAILED);
    CHECK(shows(ui, "The download stopped early") && shows(ui, "Try again"));
    stage(&s, ui, VV_UPDATE_INSTALLED);
    CHECK(shows(ui, "Restart now"));

    s.notice = true;
    stage(&s, ui, VV_UPDATE_CURRENT);
    CHECK(shows(ui, "Synapse 1.4.0 is the latest version."));
    CHECK(vivid_activate(ui, "OK") && s.dismissed == 2);
    stage(&s, ui, VV_UPDATE_PENDING);
    CHECK(shows(ui, "on its way"));
    stage(&s, ui, VV_UPDATE_UNREACHABLE);
    CHECK(shows(ui, "Try again later"));

    CHECK(!vivid_update_wanted(s.updater));
    u->asked = true;
    CHECK(vivid_update_wanted(s.updater));
    u->asked = false;
    u->stage = VV_UPDATE_READY;
    CHECK(vivid_update_wanted(s.updater) && !vivid_update_wanted(NULL));
    vivid_updater_free(s.updater);
    s.updater = NULL;
    vivid_frame(ui, 520, 300, 1, 1);
    vivid_destroy(ui);
    return REPORT("Update kit");
}
