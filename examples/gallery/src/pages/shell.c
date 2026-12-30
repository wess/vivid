#include "../page.h"

enum { SIDE = 1, DETAILS, OPEN };
static struct { bool no_side, details; int64_t mail; } state = {.details = true};

static VividId tile(Vivid *ui, VividId parent, const char *text) {
    const VividTheme *t = vivid_theme(ui);
    const VividId id = VV_NODE(ui, parent, .fill = t->hover, .radius = 6, .padding = 10, .align = VV_CENTER);
    vivid_label(ui, id, (VividLabel){.text = text, .size = VV_SM});
    return id;
}
#define Tile(text) VV_INSIDE(tile(ui, parent, text))

static void shell(Vivid *ui, VividId parent) {
    static const char *const names[] = {"Inbox", "Starred", "Sent", "Archive"};
    static const char *const icons[] = {"inbox", "star", "send", "archive"};
    static const char *const letters[][2] = {
        {"Mira Okafor", "The harbor drawings are ready for review."}, {"Tomas Lind",
        "Can we move Thursday to the morning?"}, {"Print shop", "Your proofs shipped today."}, {"Ines Duarte",
        "Notes from the site visit, with photos."}, {"Jonas Weber", "Two questions about the south wall."},
        {"Library", "The atlas you asked for has arrived."},
    };
    Section("AppShell") {
        Group(.gap = VV_LG) {
            ToggleSwitch("Navbar", .checked = !state.no_side, .action = SIDE);
            ToggleSwitch("Aside", .checked = state.details, .action = DETAILS);
        }
        Column(.height = 340, .border = 1, .padding = 1,
            .outline = vivid_theme(ui)->border, .align = VV_STRETCH)
            AppShell(.label = "Mail") {
                ShellHeader(.padding = VV_MD, .gap = VV_SM) {
                    Icon("mail", .color = VV_ACCENT);
                    Label("Post", .weight = 600);
                    Space();
                    ActionIcon("search", .label = "Search");
                    ActionIcon("square-pen", .label = "Write");
                }
                ShellNavbar(.width = 170, .padding = VV_XS, .closed = state.no_side)
                    for (int64_t i = 0; i < 4; ++i)
                        NavLink(names[i], .icon = icons[i], .active = i == state.mail,
                            .action = OPEN, .index = i);
                ShellAside(.width = 180, .padding = VV_MD, .gap = VV_XS, .closed = !state.details) {
                    Label("Details", .weight = 600, .size = VV_SM);
                    Label("6 letters, 2 unread", .size = VV_SM, .dimmed = true);
                }
                ShellFooter(.padding = VV_MD) Label("Synced a minute ago", .size = VV_XS, .dimmed = true);
                for (unsigned i = 0; i < 6; ++i) Stack(.gap = VV_SCALE_NONE) {
                    Column(.padding = 14, .gap = 4) {
                        Label(letters[i][0], .weight = 600, .size = VV_SM);
                        Label(letters[i][1], .size = VV_SM, .dimmed = true);
                    }
                    Divider();
                }
            }
    }
}

static void boxes(Vivid *ui, VividId parent) {
    const VividTheme *t = vivid_theme(ui);
    static const char *const widths[] = {"extra small", "small", "medium", "large", "extra large"};
    Section("SimpleGrid") {
        Label(vivid_format(ui, "This window is %.0f points wide, which is %s.", (double)vivid_width(ui),
                           widths[vivid_breakpoint(ui) - VV_XS]), .size = VV_SM, .dimmed = true);
        SimpleGrid(.columns = 1, .sm = 2, .lg = 4, .gap = VV_SM) for (int i = 1; i <= 8;
            ++i) Tile(vivid_format(ui, "%d", i));
    }
    Section("Group") {
        Group(.gap = VV_SM) { Tile("As wide"); Tile("as the words that"); Tile("they hold"); }
        Group(.gap = VV_SM, .equal = true) { Tile("Equal"); Tile("shares of the width"); Tile("for all"); }
        Group(.gap = VV_SM) {
            Tile("Start");
            Space();
            Tile("After free space");
            Space(.size = VV_XL);
            Tile("After a fixed space");
        }
    }
    Section("Stack") Stack(.gap = VV_XS, .width = 240) { Tile("One"); Tile("Two"); Tile("Three"); }
    Section("Container") Column(.fill = t->hover, .radius = 6, .align = VV_STRETCH)
        Container(.size = VV_XS) Column(.fill = t->surface,
            .padding = 14) Label("At most 540 points wide, in the middle.", .size = VV_SM);
    Section("Center") Center(.height = 90, .gap = VV_XS) {
        Icon("cloud-off", .size = 28, .color = VV_DIMMED);
        Label("Nothing here yet", .size = VV_SM, .dimmed = true);
    }
}

static void view(Vivid *ui, VividId parent) {
    shell(ui, parent);
    boxes(ui, parent);
    Section("TitleBar") Column(.border = 1, .padding = 1,
            .outline = vivid_theme(ui)->border, .align = VV_STRETCH) {
        TitleBar(.title = "Harbor plan.vv") {
            Badge("Draft", .size = VV_SM);
            Space();
            PushButton("Share", .size = VV_XS, .variant = VV_LIGHT);
            WindowControls(.height = VV_FILL);
        }
        Column(.padding = 16) Label("The bar and its buttons act on this window.",
            .size = VV_SM, .dimmed = true);
    }
}

static bool update(VividEvent e) {
    switch (e.action) {
        case SIDE: state.no_side = e.value <= 0; return true;
        case DETAILS: state.details = e.value > 0; return true;
        case OPEN: state.mail = e.index; return true;
        default: return false;
    }
}

const Page page_shell = {"Layout", "layout-dashboard", view, update};
