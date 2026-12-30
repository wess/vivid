#include "../page.h"

enum { CRUMB = 1, LINK, PAGE, SHORT, STEP, BRANCH, PROBLEMS, HOME, DOCS, API, GUIDES, CHANGES, PRICING };
static struct { int64_t link, page, small, step; unsigned at; } state = {.page = 7,
    .small = 2, .step = 1, .at = API};

static const VividOption path[] = {{"Home", .icon = "house"}, {.label = "Projects"}, {"Archived",
    .disabled = true}, {.label = "Vivid"}};
static const VividMenuItem docs[] = {
    {"Guides", .action = GUIDES, .icon = "book-open"}, {"Reference", .action = API, .icon = "code"}, {0},
    {"What's new", .action = CHANGES, .icon = "sparkles"},
};
static const VividMenuItem site[] = {{"Overview", .action = HOME}, {"Docs", .items = docs, .count = 4},
    {"Pricing", .action = PRICING}, {"Support", .disabled = true}};
static const VividOption steps[] = {
    {"Account", .detail = "Name and email"}, {"Workspace", .detail = "Invite your team"},
    {"Billing", .icon = "credit-card", .detail = "Choose a plan"}, {.label = "Done"},
};

static void sidebar(Vivid *ui, VividId parent) {
    static const struct { const char *label, *icon, *badge; } links[] = {{"Inbox", "inbox", "12"},
        {"Drafts", "file-pen", NULL}, {"Sent", "send", NULL}};
    Section("NavLink") Row(.gap = 24, .align = VV_START, .wrap = true) {
        Paper(.border = true, .padding = VV_XS, .width = 250, .align = VV_STRETCH) {
            for (int i = 0; i < 3; ++i)
                NavLink(links[i].label, .icon = links[i].icon, .badge = links[i].badge,
                    .active = state.link == i, .action = LINK, .index = i);
            NavLink("Projects", .icon = "folder", .nested = true, .open = true) {
                NavLink("Vivid", .active = state.link == 10, .action = LINK, .index = 10);
                NavLink("Goose", .active = state.link == 11, .action = LINK, .index = 11);
                NavLink("Older", .nested = true) NavLink("Attic", .active = state.link == 12,
                    .action = LINK, .index = 12);
            }
            NavLink("Trash", .icon = "trash-2", .disabled = true);
        }
        Paper(.border = true, .padding = VV_XS, .width = 280, .align = VV_STRETCH) {
            NavLink("Billing", .note = "Plans and invoices", .icon = "credit-card",
                .active = true, .color = VV_GRAPE);
            NavLink("Security", .note = "Two devices are signed in", .icon = "shield", .badge = "New");
        }
    }
}

static void view(Vivid *ui, VividId parent) {
    Section("Breadcrumbs") Column(.gap = 10) {
        Breadcrumbs(.key = "path", .items = path, .count = 4, .action = CRUMB);
        Breadcrumbs(.key = "chevrons", .items = path, .count = 4, .separator = "chevron-right",
            .action = CRUMB, .size = VV_XS);
    }
    Section("NavigationMenu") NavigationMenu(.key = "site", .items = site, .count = 4,
        .active = state.at, .action = HOME);
    sidebar(ui, parent);
    Section("Pagination") Column(.gap = 12) {
        Pagination(.key = "pagination", .page = state.page, .total = 20, .action = PAGE);
        Pagination(.key = "wide", .page = state.page, .total = 20, .siblings = 2, .boundaries = 2,
            .edges = true, .color = VV_TEAL, .action = PAGE);
        Pagination(.key = "short", .page = state.small, .total = 5, .size = VV_XS,
            .radius = VV_SCALE_FULL, .action = SHORT);
    }
    Section("Stepper") Column(.gap = 16, .align = VV_STRETCH) {
        Stepper(.steps = steps, .count = 4, .active = state.step);
        Examples() {
            PushButton("Back", .variant = VV_NEUTRAL, .size = VV_XS, .action = STEP, .index = -1,
                .disabled = state.step == 0);
            PushButton("Next step", .size = VV_XS, .action = STEP, .index = 1, .disabled = state.step == 4);
        }
    }
    Section("StatusBar") StatusBar(.key = "status") {
        StatusGroup(.side = VV_STATUS_LEFT) {
            StatusItem("main", .icon = "git-branch", .action = BRANCH);
            StatusItem("2 problems", .icon = "triangle-alert", .color = VV_DANGER, .action = PROBLEMS);
        }
        StatusGroup(.side = VV_STATUS_CENTER) StatusItem("Saved a minute ago");
        StatusGroup(.side = VV_STATUS_RIGHT) {
            StatusItem("Ln 42, Col 7");
            StatusItem("UTF-8");
            StatusItem("C", .icon = "code");
        }
    }
}

static bool update(VividEvent e) {
    if (e.kind == VV_INVOKE) { state.at = e.action; return true; }
    switch (e.action) {
        case LINK: state.link = e.index; return true;
        case PAGE: state.page = e.index; return true;
        case SHORT: state.small = e.index; return true;
        case STEP: state.step += e.index; return true;
        default: return false;
    }
}

const Page page_nav = {"Navigation", "compass", view, update};
