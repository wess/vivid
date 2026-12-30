#include "../page.h"

enum { CLOSED = 1, RESTORE, SAVED, FAILED, UNDO, UNDONE, SYNC, PLACE, CLEAR, MORE, LESS, OFFER, STEP };
static struct { bool closed; float value; VividToastPlace place; uint64_t sync; } state = {.value = 64};

static const VividProgressPart parts[] = {{38, VV_ACCENT, "Photos"}, {22, VV_GRAPE, "Apps"},
    {14, VV_ORANGE, "Mail"}};

static void alerts(Vivid *ui, VividId parent) {
    Section("Alert") Column(.gap = 12, .align = VV_STRETCH, .max_width = 620) {
        Alert("Version 2.4 fixes the crash when a file has no name.",
            .title = "Update available", .icon = "info");
        if (!state.closed)
            Alert("Your trial ends in three days. Files stay readable after that.", .title = "Trial",
                .icon = "triangle-alert", .color = VV_CAUTION, .variant = VV_OUTLINE,
                .closable = true, .action = CLOSED);
        else
            PushButton("Show the warning again", .size = VV_XS, .variant = VV_SUBTLE,
                .self = VV_SELF_START, .action = RESTORE);
        Alert("The disk is full, so the last change wasn't saved.", .icon = "circle-alert",
                .color = VV_DANGER, .variant = VV_FILLED) {
            PushButton("Free up space", .size = VV_XS, .variant = VV_WHITE, .color = VV_DANGER,
                .self = VV_SELF_START, .margin = {8, 0, 2, 0});
        }
    }
}

static void notes(Vivid *ui, VividId parent) {
    static const VividOption places[] = {{.label = "Top right"}, {.label = "Top"}, {.label = "Top left"},
        {.label = "Bottom right"}, {.label = "Bottom"}, {.label = "Bottom left"}};
    Section("Notification") Row(.gap = 12, .align = VV_START, .wrap = true) {
        Notification("Backup finished. 1,204 files copied.", .title = "Backup",
            .icon = "hard-drive", .color = VV_SUCCESS);
        Notification("Ada mentioned you in a comment.", .closable = true, .action = CLOSED);
    }
    Section("ToastStack") Column(.gap = 12, .align = VV_START) {
        Select(NULL, .key = "place", .options = places, .count = 6, .selected = state.place,
            .action = PLACE, .width = 180);
        Examples() {
            PushButton("Saved", .variant = VV_NEUTRAL, .action = SAVED);
            PushButton("Delete a file", .variant = VV_NEUTRAL, .action = UNDO);
            PushButton("Fail", .variant = VV_NEUTRAL, .action = FAILED);
            PushButton("Sync", .variant = VV_NEUTRAL, .action = SYNC);
            PushButton("Clear all", .variant = VV_SUBTLE, .action = CLEAR);
        }
    }
}

/* An update that never leaves this page. vivid_update_present sets what the panels show. */
static VividUpdater *offer, *answer;
static VividUpdateStatus stage = {.stage = VV_UPDATE_READY, .version = "2.4.0", .total = 48000000};

static void updates(Vivid *ui, VividId parent) {
    if (!offer) {
        const VividUpdaterOptions o = {.app = "Fieldnotes", .version = "2.3.1",
            .url = "https://example.com/fieldnotes"};
        offer = vivid_updater(&o);
        answer = vivid_updater(&o);
        vivid_update_present(ui, offer, stage);
        vivid_update_present(ui, answer, (VividUpdateStatus){.stage = VV_UPDATE_CURRENT, .version = "2.3.1"});
    }
    Section("UpdatePrompt and UpdateNotice") Row(.gap = 16, .align = VV_START, .wrap = true) {
        Paper(.border = true, .width = 420) UpdatePrompt(offer, .own = true, .action = OFFER);
        Paper(.border = true, .width = 280) UpdateNotice(answer);
    }
}

static bool download(Vivid *ui) {
    stage.done += 4000000;
    const bool more = stage.done < stage.total;
    stage.stage = more ? VV_UPDATE_DOWNLOADING : VV_UPDATE_READY;
    if (!more) stage.done = 0;
    if (more) vivid_timer(ui, STEP, 0.2, false);
    return vivid_update_present(ui, offer, stage);
}

static void view(Vivid *ui, VividId parent) {
    alerts(ui, parent);
    Section("Loader") Row(.gap = 32, .align = VV_CENTER, .wrap = true) {
        Loader();
        Loader(.kind = VV_LOADER_BARS, .color = VV_GRAPE);
        Loader(.kind = VV_LOADER_RING, .color = VV_TEAL);
        for (VividScale s = VV_XS; s <= VV_XL; ++s) Loader(.size = s, .color = VV_DIMMED);
    }
    Section("Progress") Column(.gap = 14, .align = VV_STRETCH, .max_width = 620) {
        Progress(.value = state.value, .label = "Upload");
        Progress(.value = state.value, .size = VV_XL, .striped = true, .color = VV_TEAL,
            .label = vivid_format(ui, "%.0f%%", (double)state.value));
        Progress(.value = state.value, .size = VV_LG, .animated = true,
            .color = VV_GRAPE, .label = "Rendering");
        Progress(.parts = parts, .part_count = 3, .height = 20, .radius = VV_SM, .label = "Storage");
        Examples() {
            PushButton("Less", .size = VV_XS, .variant = VV_NEUTRAL, .action = LESS);
            PushButton("More", .size = VV_XS, .variant = VV_NEUTRAL, .action = MORE);
        }
    }
    Section("RingProgress") Row(.gap = 24, .align = VV_CENTER, .wrap = true) {
        RingProgress(.value = state.value);
        RingProgress(.value = state.value, .round = true, .thickness = 12, .size = 110,
            .color = VV_TEAL, .label = "Good");
        RingProgress(.parts = parts, .part_count = 3, .size = 110, .thickness = 14);
        RingProgress(.value = 100, .size = 64, .color = VV_SUCCESS, .label = "") Icon("check",
            .size = 24, .color = VV_SUCCESS);
    }
    notes(ui, parent);
    updates(ui, parent);
    ToastStack(.place = state.place);
}

static bool update(VividEvent e) {
    switch (e.action) {
        case CLOSED: state.closed = true; return true;
        case RESTORE: state.closed = false; return true;
        case MORE: state.value = state.value > 90 ? 100 : state.value + 9; return true;
        case LESS: state.value = state.value < 9 ? 0 : state.value - 9; return true;
        case PLACE: state.place = (VividToastPlace)e.index; return true;
        case SAVED:
            vivid_toast(e.ui, (VividToast){.message = "Your changes are on the server.", .title = "Saved",
                .icon = "check", .color = VV_SUCCESS});
        return true;
        case FAILED:
            vivid_toast(e.ui,
                (VividToast){.message = "The server didn't answer. This stays until you close it.",
                .title = "Can't save", .icon = "circle-alert", .color = VV_DANGER, .seconds = VV_TOAST_STAY});
            return true;
        case UNDO:
            vivid_toast(e.ui, (VividToast){"Moved report.pdf to the trash.", .icon = "trash-2",
                .button = "Undo", .action = UNDONE});
            return true;
        case UNDONE: vivid_toast(e.ui, (VividToast){"Restored report.pdf.", .color = VV_GRAY}); return true;
        case SYNC:
            state.sync = vivid_toast(e.ui,
                (VividToast){vivid_format(e.ui, "%.0f%% of your files are up to date.", (double)state.value),
                .title = "Sync", .icon = "refresh-cw", .replace = state.sync});
            return true;
        case CLEAR: vivid_toast_clear(e.ui); return true;
        case OFFER: return e.kind == VV_SUBMIT && download(e.ui);
        case STEP: return e.kind == VV_TIMER && download(e.ui);
        default: return false;
    }
}

const Page page_feedback = {"Feedback", "bell", view, update};
