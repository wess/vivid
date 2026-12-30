#include "../page.h"

enum {
    OPEN = 1, SHUT, CONFIRM, CONFIRMED, DRAWER, SIDE, LOAD, SEARCH, SEARCH_SHUT, TOUR, STEP, TOUR_SHUT, POP,
    FILTER, ASK, ASKED, NEW, FOLDER, SAVE, EXPORT, CUT, COPY, PASTE, FIND, WRAP, ZOOM, HELP, ABOUT, DUPLICATE,
    RENAME, SHARE_MAIL, SHARE_LINK, REMOVE, README, LAYOUT, SHOW,
};
static struct {
    bool open, confirm, drawer, loading, search, touring, filter, unread, wrap;
    VividDrawerSide side;
    int64_t step;
    char last[96];
} page = {.unread = true, .wrap = true};

static const VividMenuItem share[] = {{"Email", .action = SHARE_MAIL, .icon = "mail"}, {"Copy link",
    .action = SHARE_LINK, .icon = "link"}};
static const VividMenuItem items[] = {
    {"Duplicate", .action = DUPLICATE, .icon = "copy", .shortcut = "cmd-d"}, {"Rename", .action = RENAME,
    .icon = "pencil"}, {"Share", .items = share, .count = 2, .icon = "share"}, {0}, {.label = "Danger zone"},
    {"Archive", .disabled = true, .icon = "archive"}, {"Delete", .action = REMOVE,
    .danger = true, .icon = "trash-2"},
};
static const VividMenuItem recent[] = {{"readme.md", .action = README}, {"layout.c", .action = LAYOUT}};
static const VividMenuItem file[] = {
    {"New file", .action = NEW, .shortcut = "cmd-n"}, {"New folder", .action = FOLDER}, {"Open recent",
    .items = recent, .count = 2}, {0}, {"Save", .action = SAVE, .shortcut = "cmd-s"}, {"Export as PDF",
    .action = EXPORT, .shortcut = "cmd-shift-e"},
};
static const VividMenuItem edit[] = {
    {"Cut", .system = VV_MENU_CUT}, {"Copy", .system = VV_MENU_COPY}, {"Paste", .system = VV_MENU_PASTE}, {0},
    {"Find", .action = FIND, .shortcut = "cmd-f"},
};
static const VividMenuItem help[] = {{"Keyboard shortcuts", .action = HELP}, {"About", .action = ABOUT}};
static const VividSpotlightItem commands[] = {
    {"New file", .icon = "file-plus", .group = "File", .shortcut = "cmd-n", .action = NEW}, {"New folder",
    .icon = "folder-plus", .group = "File", .action = FOLDER}, {"Save", .icon = "save", .group = "File",
    .shortcut = "cmd-s", .action = SAVE}, {"Export as PDF", .detail = "Writes the open document to a file",
    .icon = "file-down", .group = "File", .keywords = "print", .action = EXPORT}, {"Find in files",
    .icon = "search", .group = "Edit", .shortcut = "cmd-shift-f", .action = FIND}, {"Paste as plain text",
    .icon = "clipboard", .group = "Edit", .action = PASTE, .disabled = true}, {"Wrap long lines",
    .icon = "wrap-text", .group = "View", .action = WRAP}, {"Zoom in", .icon = "zoom-in", .group = "View",
    .shortcut = "cmd-plus", .action = ZOOM},
};
static const VividTourStep steps[] = {
    {"Your files live here", "The menu holds everything that you can do with the open file.",
    .target = "bar"}, {"Work on a selection", "A secondary click opens the same commands at the pointer.",
    .target = "canvas", .placement = VV_ABOVE}, {"That's all",
    .text = "You can start this tour again from the help menu."},
};

static void menus(Vivid *ui, VividId parent) {
    const VividTheme *t = vivid_theme(ui);
    const VividMenuItem bar[] = {
        {"File", .items = file, .count = 6}, {"Edit", .items = edit, .count = 5},
        {"View", .items = (const VividMenuItem[]){{"Wrap long lines", .action = WRAP, .checked = page.wrap},
        {"Zoom in", .action = ZOOM}}, .count = 2},
        {"Help", .items = help, .count = 2},
    };
    Section("MenuBar") Paper(.key = "bar", .border = true, .padding = VV_SCALE_NONE,
        .self = VV_SELF_START, .width = 420)
        MenuBar(.key = "menubar", .items = bar, .count = 4, .margin = {3, 3, 3, 3});
    Section("Menu") Examples() {
        Menu("Actions", .items = items, .count = 7);
        Menu("Small", .items = items, .count = 7, .size = VV_XS, .variant = VV_LIGHT);
        Menu("Disabled", .items = items, .count = 7, .disabled = true);
        if (*page.last) Label(page.last, .size = VV_SM, .dimmed = true);
    }
    Section("ContextMenu") ContextMenu(.key = "canvas", .items = items, .count = 7,
        .focusable = true, .menu_width = 220)
        Column(.height = 90, .align = VV_CENTER, .justify = VV_CENTER, .border = 1, .dashed = true,
            .outline = t->border, .radius = 8)
            PushButton("Secondary click here, or press this", .size = VV_XS,
                .variant = VV_SUBTLE, .action = SHOW);
}

static void panels(Vivid *ui, VividId parent) {
    Section("Popover") Examples() {
        Popover("Notifications", .icon = "bell", .width = 260) {
            Label("Email me about", .size = VV_SM, .bold = true);
            Checkbox("Unread mentions", .checked = page.unread, .action = POP);
            Label("You can change this for each project in its settings.", .size = VV_XS, .dimmed = true);
        }
        Popover(NULL, .icon = "funnel", .tooltip = "Filter", .placement = VV_BELOW, .controlled = true,
            .open = page.filter, .action = FILTER)
            PushButton("Clear all filters", .size = VV_XS, .variant = VV_LIGHT, .action = FILTER);
        Popover("Above", .placement = VV_ABOVE_START) Label("It opens above when there is room.",
            .size = VV_SM);
        Popover("Disabled", .key = "popoveroff", .disabled = true) Label("Never shown");
    }
    Section("HoverCard and Tooltip") Row(.gap = 24, .align = VV_CENTER, .wrap = true) {
        PushButton("Ada Lovelace", .key = "ada", .variant = VV_SUBTLE, .icon = "user");
        HoverCard(.from = "ada", .width = 260, .padding = VV_MD) {
            Label("Ada Lovelace", .bold = true);
            Label("Wrote the first program for the Analytical Engine.", .size = VV_SM, .dimmed = true);
            PushButton("Follow", .size = VV_XS, .margin = {10, 0, 0, 0}, .self = VV_SELF_START);
        }
        ActionIcon("save", .key = "save", .variant = VV_NEUTRAL, .size = VV_LG);
        Tooltip("Save the document", .from = "save", .shortcut = "cmd-s");
        ActionIcon("trash-2", .key = "trash", .variant = VV_NEUTRAL, .size = VV_LG);
        Tooltip("Move to the trash. You can restore it for 30 days.", .from = "trash",
            .placement = VV_AFTER, .width = 190);
    }
}

static void details(Vivid *ui, VividId parent, void *context) {
    (void)context;
    Label(vivid_format(ui, "There are %zu dialogs open.", vivid_dialog_count(ui)), .size = VV_SM);
    PushButton("Open another", .action = ASK, .variant = VV_LIGHT, .self = VV_SELF_START);
}

static void dialogs(Vivid *ui, VividId parent) {
    static const char *const sides[] = {"Right drawer", "Left drawer", "Top drawer", "Bottom drawer"};
    Section("Modal, ConfirmModal and OverlayHost") Examples() {
        PushButton("Open dialog", .action = OPEN);
        PushButton("Delete project", .color = VV_DANGER, .variant = VV_LIGHT, .action = CONFIRM);
        PushButton("Dialog from code", .variant = VV_NEUTRAL, .action = ASK);
    }
    Section("Drawer") Examples()
        for (int i = 0; i < 4; ++i) PushButton(sides[i], .variant = VV_NEUTRAL, .action = DRAWER, .index = i);
    Section("LoadingOverlay") Examples() {
        LoadingOverlay(.key = "loading", .visible = page.loading, .width = 340,
            .radius = VV_SM, .align = VV_STRETCH)
            Paper(.border = true, .gap = VV_XS) {
                Title("Storage", .order = 5);
                Label("12.4 GB of 50 GB used", .size = VV_SM, .dimmed = true);
                PushButton("Free up space", .size = VV_XS, .variant = VV_LIGHT, .self = VV_SELF_START);
            }
        PushButton(page.loading ? "Stop loading" : "Load", .key = "load",
            .variant = VV_NEUTRAL, .action = LOAD);
    }
    Section("Spotlight and Tour") Examples() {
        PushButton("Search commands", .icon = "search", .variant = VV_NEUTRAL, .action = SEARCH);
        PushButton("Start the tour", .icon = "map", .variant = VV_NEUTRAL, .action = TOUR);
    }
}

static void view(Vivid *ui, VividId parent) {
    menus(ui, parent);
    panels(ui, parent);
    dialogs(ui, parent);
    Modal("Share this folder", .open = page.open, .action = SHUT) {
        Label("Everyone with the link can read the files in it.", .size = VV_SM, .dimmed = true);
        Select("Access", .options = (const VividOption[]){{.label = "Can read"}, {.label = "Can edit"}},
            .count = 2);
        Row(.gap = 12, .justify = VV_ALIGN_END, .margin = {8, 0, 0, 0}) {
            PushButton("Cancel", .variant = VV_NEUTRAL, .action = SHUT);
            PushButton("Copy link", .icon = "link", .action = SHUT);
        }
    }
    ConfirmModal("Delete this project?",
        .message = "This removes 214 files. You can restore them for 30 days.", .confirm = "Delete",
        .open = page.confirm, .danger = true, .action = CONFIRMED);
    Drawer("Settings", .open = page.drawer, .side = page.side, .action = SHUT) {
        ToggleSwitch("Wrap long lines", .checked = page.wrap, .action = WRAP);
        Label("Changes apply to every open file.", .size = VV_SM, .dimmed = true);
    }
    Spotlight("Type a command", .open = page.search, .items = commands, .count = 8, .action = SEARCH_SHUT);
    Tour(.key = "tour", .steps = steps, .count = 3, .step = page.step, .open = page.touring, .action = STEP);
    OverlayHost();
}

static void note(const char *text, unsigned action) {
    snprintf(page.last, sizeof(page.last), "%s (action %u)", text, action);
}

static bool update(VividEvent e) {
    if (vivid_menubar_key(e.ui, &e)) return true;
    if (e.kind == VV_INVOKE) {
        if (e.action == WRAP) page.wrap = !page.wrap;
        note(e.text ? e.text : "Command", e.action);
        return true;
    }
    switch (e.action) {
        case OPEN: page.open = true; return true;
        case SHOW: {
            VividRect r = {0};
            vivid_rect(e.ui, vivid_key("canvas"), &r);
            return vivid_contextmenu_show(e.ui, "canvas", (VividPoint){r.x + 12, r.y + 12});
        }
        case SHUT: page.open = page.drawer = false; return true;
        case CONFIRM: page.confirm = true; return true;
        case CONFIRMED: page.confirm = false;
        note(e.kind == VV_SUBMIT ? "Deleted" : "Kept", e.action);
        return true;
        case DRAWER: page.side = (VividDrawerSide)e.index; page.drawer = true; return true;
        case LOAD: page.loading = !page.loading; return true;
        case SEARCH: page.search = true; return true;
        case SEARCH_SHUT: page.search = false; return true;
        case TOUR: page.touring = true; page.step = 0; return true;
        case STEP: if (e.kind == VV_CHANGE) page.step = e.index; else page.touring = false; return true;
        case POP: page.unread = e.value > 0; return true;
        case FILTER: page.filter = e.kind == VV_CHANGE && e.value > 0; return true;
        case WRAP: page.wrap = e.value > 0; return true;
        case ASK:
            return vivid_dialog(e.ui, (VividDialog){.title = "Opened from update", .body = details,
                .action = ASKED}) != 0;
        case ASKED: note("Dialog closed", e.action); return true;
        default: return false;
    }
}

const Page page_overlays = {"Overlays", "layers", view, update};
