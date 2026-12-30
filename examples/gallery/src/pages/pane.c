#include "../page.h"

#include <string.h>

enum { GROUP = 1, SPLIT_RIGHT, SPLIT_DOWN, ZOOM, EVEN, SAVE, RESTORE, SIDE };
enum { FILES = 6 };

static const struct { const char *name, *icon, *text; bool changed; } files[FILES] = {
    {"main.c", "file-code", "#include <vivid.h>\n\nint main(void) {\n    return vivid_run(&app, &state);\n}",
    true}, {"layout.c", "file-code",
    "static float share(float room, float weight) {\n    return room * weight;\n}", false}, {"theme.json",
    "file-json", "{\n  \"primary\": \"#228be6\",\n  \"radius\": 4\n}", false}, {"readme.md", "file-text",
    "# Notes\n\nDrag a tab to the edge of a pane to split it.", false}, {"notes.txt", "file-text",
    "Ship the panes page.\nAsk about the icons.", false}, {"build.log", "file-text",
    "[1/3] layout.c\n[2/3] main.c\n[3/3] app\nBuilt in 0.8 s", false},
};
static const char start[] = "h0.6(p0@0,1,2|v0.55(p0@3,4|p1@5,6))";
static VividPanes *panes;
static uint64_t next = FILES + 1;
static char saved[1024];
static char said[96] = "Drag a tab, or move it with Alt and the arrow keys.";
static float share = 0.3f;

static void content(Vivid *ui, VividId parent, uint64_t item, void *data) {
    (void)data;
    Column(.width = VV_FILL, .height = VV_FILL, .pad = {12, 12, 12, 12}) {
        if (item < FILES) Label(files[item].text, .mono = true, .size = VV_SM);
        else
            Label(vivid_format(ui, "Terminal %u\n$ _", (unsigned)(item - FILES + 1)), .mono = true,
                .size = VV_SM, .dimmed = true);
    }
}

static void tab(Vivid *ui, uint64_t item, VividTab *t, void *data) {
    (void)data;
    if (item >= FILES) {
        t->label = vivid_format(ui, "Terminal %u", (unsigned)(item - FILES + 1));
        t->icon = "terminal";
        t->dot = VV_TONE(VV_HUE_GREEN);
        return;
    }
    t->label = files[item].name;
    t->icon = files[item].icon;
    t->modified = files[item].changed;
}

static void empty(Vivid *ui, VividId parent, void *data) {
    (void)data;
    Column(.width = VV_FILL, .height = VV_FILL, .align = VV_CENTER, .justify = VV_CENTER, .gap = 8) {
        Label("Every tab is closed", .bold = true);
        PushButton("Restore the layout", .variant = VV_LIGHT, .size = VV_XS, .action = RESTORE);
    }
}

static void filled(Vivid *ui, VividId parent, const char *title, const char *text) {
    Column(.width = VV_FILL, .height = VV_FILL, .pad = {14, 14, 14, 14}, .gap = 6) {
        Label(title, .bold = true, .size = VV_SM);
        Label(text, .dimmed = true, .size = VV_SM);
    }
}

static void view(Vivid *ui, VividId parent) {
    const VividTheme *t = vivid_theme(ui);
    if (!panes) {
        panes = vivid_panes(NULL, 0);
        vivid_panes_load(panes, start, strlen(start), NULL, 0);
    }
    Section("PaneGroup") {
        Row(.gap = 8, .wrap = true, .align = VV_CENTER) {
            PushButton("Split right", .size = VV_XS, .variant = VV_LIGHT, .icon = "square-split-horizontal",
                .action = SPLIT_RIGHT);
            PushButton("Split down", .size = VV_XS, .variant = VV_LIGHT,
                .icon = "square-split-vertical", .action = SPLIT_DOWN);
            PushButton(vivid_panes_zoomed(panes) ? "Show all" : "Zoom", .size = VV_XS,
                .variant = VV_NEUTRAL, .action = ZOOM);
            PushButton("Even out", .size = VV_XS, .variant = VV_NEUTRAL, .action = EVEN);
            PushButton("Save", .size = VV_XS, .variant = VV_NEUTRAL, .action = SAVE);
            PushButton("Restore", .size = VV_XS, .variant = VV_NEUTRAL, .action = RESTORE);
        }
        Column(.width = VV_FILL, .height = 382, .pad = {1, 1, 1, 1}, .border = 1,
            .outline = t->border, .clip = true)
            PaneGroup(.key = "panes", .panes = panes, .content = content, .tab = tab,
                .empty = empty, .action = GROUP);
        char now[1024];
        vivid_panes_save(panes, now, sizeof(now));
        Label(said, .size = VV_SM);
        Label(vivid_format(ui, "%s", now), .mono = true, .size = VV_XS, .dimmed = true);
    }
    Section("SplitPanel") {
        Column(.width = VV_FILL, .height = 220, .border = 1, .outline = t->border, .radius = 6, .clip = true)
            SplitPanel(.key = "sides", .label = "Resize the sidebar", .ratio = 0.3f, .min_first = 120,
                    .min_second = 200, .collapse = VV_SPLIT_FIRST, .action = SIDE) {
                SplitPane() filled(ui, parent, "Sidebar",
                    "Drag it small to close it. A double click puts it back.");
                SplitPane() SplitPanel(.key = "stack", .label = "Resize the output",
                        .vertical = true, .ratio = 0.6f) {
                    SplitPane() filled(ui, parent, "Editor",
                        "The line between two parts takes the arrow keys as well.");
                    SplitPane() filled(ui, parent, "Output", "Each part keeps at least 40 points.");
                }
            }
        Label(share > 0 ? vivid_format(ui, "The sidebar has %d%% of the width.", (int)(share * 100 + 0.5f)) :
            "The sidebar is closed.", .size = VV_SM, .dimmed = true);
    }
}

static void split(VividPaneSide side) { if (vivid_panes_split(panes, 0, side, next)) next++; }

static const char *name(uint64_t item) { return item < FILES ? files[item].name : "a terminal"; }

static bool changed(VividEvent e) {
    const uint64_t item = (uint64_t)e.index;
    switch (e.kind) {
        case VV_CHANGE: snprintf(said, sizeof(said), "Showing %s.", name(item)); break;
        case VV_DISMISS: vivid_panes_close(panes, item);
        snprintf(said, sizeof(said), "Closed %s.", name(item));
        break;
        case VV_PRESS: if (vivid_panes_open(panes, next, (VividPane)e.index)) next++; break;
        case VV_MENU: snprintf(said, sizeof(said), "A menu for %s would open here.", name(item)); break;
        case VV_DRAG: snprintf(said, sizeof(said), "%s", e.value > 0 ? "Moved a divider." : "Moved a tab.");
        break;
        default: break;
    }
    return true;
}

static bool update(VividEvent e) {
    switch (e.action) {
        case GROUP: return changed(e);
        case SPLIT_RIGHT: split(VV_PANE_RIGHT); return true;
        case SPLIT_DOWN: split(VV_PANE_DOWN); return true;
        case ZOOM: vivid_panes_zoom(panes, !vivid_panes_zoomed(panes)); return true;
        case EVEN: vivid_panes_equalize(panes); return true;
        case SAVE:
            if (vivid_panes_save(panes, saved, sizeof(saved)) >= sizeof(saved)) *saved = 0;
            snprintf(said, sizeof(said), "%s",
                *saved ? "Saved the layout." : "The layout is too large to save here.");
            return true;
        case RESTORE: {
            const char *text = *saved ? saved : start;
            if (vivid_panes_load(panes, text, strlen(text), NULL, 0))
                snprintf(said, sizeof(said), "Restored the layout.");
            return true;
        }
        case SIDE: share = e.value; return true;
        default: return false;
    }
}

const Page page_pane = {"Panes", "panels-top-left", view, update};
