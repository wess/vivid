#include "../page.h"

#include <stdlib.h>
#include <string.h>

enum { ORDERS = 1, SELECT, FILES, GROUPING, STYLE, DOCS, STEPS, DROPPED, SEND, JUMP, PEOPLE, FILTER };
enum { ORDER_COUNT = 20000, LOG = 400, FILE_COUNT = 13 };

static const char *const customers[] = {"Ada Lovelace", "Grace Hopper", "Alan Turing", "Katherine Johnson",
    "Edsger Dijkstra", "Barbara Liskov", "Ken Thompson", "Radia Perlman", "Donald Knuth", "Frances Allen"};
static const char *const cities[] = {"London", "New York", "Lisbon", "Nairobi", "Kyoto",
    "Oslo", "Toronto", "Berlin"};
static const char *const states[] = {"Paid", "Shipped", "Refunded", "Pending"};

static VividRows chosen;
static int64_t person = 2, group, style, doc = 1, taken = -1;
static bool grid;
static VividKey file = 4;
static size_t messages = 60;
static char docs[8][24] = {"readme.md", "main.c", "layout.c", "theme.json", "notes.txt", "build.log",
    "paint.c", "window.c"};
static size_t doc_count = 5;
static char steps[5][32] = {"Collect feedback", "Write the outline", "Draft the sections",
    "Review with the team", "Publish"};

static uint32_t mixed(size_t n) { return (uint32_t)n * 2654435761u >> 7; }
static const char *customer(size_t row) { return customers[mixed(row) % 10]; }
static unsigned cents(size_t row) { return 900 + mixed(row * 3 + 1) % 250000; }

static const char *order_text(Vivid *ui, size_t row, size_t column, void *data) {
    (void)data;
    switch (column) {
        case 0: return vivid_format(ui, "#%zu", 10000 + row);
        case 1: return customer(row);
        case 2: return cities[mixed(row + 7) % 8];
        case 4: return vivid_format(ui, "$%u.%02u", cents(row) / 100, cents(row) % 100);
        default: return NULL;
    }
}

static bool order_cell(Vivid *ui, VividId parent, size_t row, size_t column, void *data) {
    static const VividColor colors[] = {VV_TONE(VV_HUE_GREEN), VV_TONE(VV_HUE_BLUE), VV_TONE(VV_HUE_RED),
        VV_TONE(VV_HUE_YELLOW)};
    (void)data;
    if (column != 3) return false;
    const unsigned state = mixed(row + 3) % 4;
    Row(.gap = 7, .align = VV_CENTER) {
        Column(.width = 7, .height = 7, .radius = 4, .rigid = true, .fill = vivid_tone(ui, colors[state])) {}
        Label(states[state], .size = VV_SM);
    }
    return true;
}

static int order_compare(size_t a, size_t b, size_t column, void *data) {
    (void)data;
    switch (column) {
        case 1: return strcmp(customer(a), customer(b));
        case 2: return strcmp(cities[mixed(a + 7) % 8], cities[mixed(b + 7) % 8]);
        case 3: return strcmp(states[mixed(a + 3) % 4], states[mixed(b + 3) % 4]);
        case 4: return (cents(a) > cents(b)) - (cents(a) < cents(b));
        default: return (a > b) - (a < b);
    }
}

static void log_row(Vivid *ui, VividId parent, size_t i, void *data) {
    static const char *const lines[] = {"Build finished in 1.8 seconds.", "Hello! Did the new icons land?",
        "Yes. They follow the theme now, and the old set is gone from the bundle.", "Great.",
        "One more thing: the chart on the overview page clips its last label on narrow windows. Could you take a look before the release?"};
    (void)data;
    Row(.gap = 10, .pad = {6, 14, 6, 10}) {
        Avatar(customers[i % 3], .size = VV_SM);
        Column(.gap = 2, .grow = 1, .align = VV_STRETCH) {
            Label(customers[i % 3], .size = VV_XS, .dimmed = true);
            Label(vivid_format(ui, "%zu. %s", i + 1, lines[mixed(i) % 5]), .size = VV_SM);
        }
    }
}

static void number_row(Vivid *ui, VividId parent, size_t i, void *data) {
    (void)data;
    Row(.pad = {0, 14, 0, 14}, .grow = 1, .align = VV_CENTER) Label(vivid_format(ui, "Row %zu", i + 1),
        .size = VV_SM);
}

typedef struct { unsigned id, from; const char *name, *icon, *detail; } File;
static const File files[FILE_COUNT] = {
    {1, 0, "src", "folder", NULL}, {2, 1, "core", "folder", NULL}, {3, 2, "frame.c", "file", "4 KB"},
        {4, 2, "node.c", "file", "3 KB"}, {5, 1, "paint", "folder", NULL}, {6, 5, "canvas.c", "file", "6 KB"},
        {7, 5, "text.c", "file", "9 KB"}, {8, 0, "docs", "folder", NULL}, {9, 8, "index.md", "file", "2 KB"},
        {10, 8, "layout.md", "file", "11 KB"}, {11, 0, "tests", "folder", NULL}, {12, 11, "core.c", "file",
        "38 KB"}, {13, 0, "readme.md", "file", "5 KB"}};

static bool file_child(Vivid *ui, VividKey from, size_t index, VividTreeNode *node, void *data) {
    (void)ui;
    (void)data;
    for (size_t i = 0; i < FILE_COUNT; ++i) {
        const File *f = &files[i];
        if (f->from != from || index--) continue;
        *node = (VividTreeNode){.id = f->id, .label = f->name, .icon = f->icon, .detail = f->detail,
            .branch = !strcmp(f->icon, "folder")};
        return true;
    }
    return false;
}

static void person_card(Vivid *ui, VividId parent, size_t i, void *data) {
    (void)data;
    Row(.gap = 10, .align = VV_CENTER) {
        Avatar(customers[i]);
        Column() {
            Label(customers[i], .size = VV_SM);
            Label(cities[i % 8], .size = VV_XS, .dimmed = true);
        }
    }
}

static bool in_group(size_t i, void *data) { (void)data; return group == 0 || (group == 1) == (i % 2 == 0); }
static int by_name(size_t a, size_t b, void *data) { (void)data; return strcmp(customers[a], customers[b]); }

static void step_row(Vivid *ui, VividId parent, size_t i, void *data) {
    (void)data;
    Paper(.padding = VV_XS, .border = true) Label(steps[i], .size = VV_SM);
}

static const char *step_name(size_t i, void *data) { (void)data; return steps[i]; }

static void people(Vivid *ui, VividId parent) {
    static const VividAvatar team[] = {{.name = "Ada Lovelace"}, {.name = "Grace Hopper"},
        {.name = "Alan Turing"}, {.name = "Barbara Liskov"}, {.name = "Ken Thompson"}};
    Section("Avatar") {
        Examples() {
            for (VividScale s = VV_XS; s <= VV_XL; ++s) Avatar("Grace Hopper", .size = s);
            Avatar(NULL, .size = VV_LG);
            Avatar("Vivid", .icon = "sparkles", .radius = VV_MD, .variant = VV_FILLED, .color = VV_VIOLET);
            Avatar("Katherine Johnson", .variant = VV_OUTLINE);
        }
        Examples(.key = "avatars") {
            AvatarGroup(.key = "all", .avatars = team, .count = 5);
            AvatarGroup(.key = "three", .avatars = team, .count = 5, .limit = 3, .total = 24, .size = VV_SM);
            AvatarGroup(.key = "four", .avatars = team, .count = 5, .limit = 4, .total = 130, .size = VV_LG);
        }
    }
}

static void lists(Vivid *ui, VividId parent) {
    static const VividOption plain[] = {{.label = "Runs on macOS, Windows and Linux"},
        {.label = "Draws with Metal, Vulkan and Direct3D"}, {.label = "One small library in C"}};
    static const VividOption marked[] = {{.label = "Tests pass", .icon = "check"},
        {.label = "Docs are up to date", .detail = "Except for the chapter about windows", .icon = "check"},
        {.label = "Release notes", .icon = "circle-dashed"}};
    static const VividMoment moments[] = {{.title = "Order placed", .note = "Paid with a card",
        .time = "Monday, 9:41"}, {.title = "Packed", .note = "Two boxes", .time = "Monday, 14:20",
        .icon = "package"}, {.title = "On its way", .note = "With the courier", .time = "Today, 8:05",
        .icon = "truck"}, {.title = "Delivered", .icon = "house"}};
    Section("List and Timeline") Row(.gap = 40, .wrap = true) {
        List(.items = plain, .count = 3, .size = VV_SM);
        List(.items = plain, .count = 3, .ordered = true, .start = 8, .size = VV_SM);
        List(.items = marked, .count = 3, .color = VV_TEAL, .size = VV_SM);
        Timeline(.items = moments, .count = 4, .active = 1);
        Timeline(.key = "plain", .items = moments, .count = 1, .color = VV_GRAPE);
    }
}

static void tabs(Vivid *ui, VividId parent) {
    static const VividTab items[] = {{.label = "Overview", .icon = "layout-dashboard"}, {.label = "Activity",
        .icon = "activity", .modified = true}, {.label = "Settings", .icon = "settings"}, {.label = "Billing",
        .icon = "credit-card", .disabled = true}};
    static const char *const names[] = {"lines", "outline", "pills"};
    Section("Tabs") {
        for (unsigned i = 0; i < 3; ++i)
            Tabs(.key = names[i], .tabs = items, .count = 4, .active = style,
                .style = (VividTabStyle)i, .action = STYLE)
                Label(vivid_format(ui, "The %s panel.", items[style].label), .size = VV_SM, .dimmed = true);
        Tabs(.key = "vertical", .tabs = items, .count = 4, .active = style, .vertical = true,
            .color = VV_TEAL, .action = STYLE)
            Label("Tabs can stand beside their panel.", .size = VV_SM, .dimmed = true);
    }
    Section("TabBar") {
        VividTab open[8];
        for (size_t i = 0; i < doc_count; ++i)
            open[i] = (VividTab){.label = docs[i], .icon = "file", .modified = i == 2, .fixed = i == 0};
        TabBar(.key = "documents", .tabs = open, .count = doc_count, .active = doc, .action = DOCS);
    }
}

static void tables(Vivid *ui, VividId parent) {
    static const VividColumn plan[] = {{"Plan", .weight = 2}, {"Seats", .align = VV_ALIGN_END},
        {"Price", .align = VV_ALIGN_END}};
    static const char *const cells[] = {"Starter", "3", "$0", "Team", "25", "$12",
        "Company", "Unlimited", "$29"};
    static const VividColumn columns[] = {{"Order", .width = 90, .sortable = true}, {"Customer", .weight = 2,
        .sortable = true}, {"City", .sortable = true}, {"State", .sortable = true},
        {"Total", .align = VV_ALIGN_END, .sortable = true}};
    Section("Table") Row(.gap = 24, .align = VV_START) {
        Table(.key = "plans", .columns = plan, .column_count = 3, .cells = cells, .rows = 3, .striped = true,
            .hover = true, .caption = "Prices per seat and month", .width = VV_FLEX(1));
        Table(.key = "lined", .columns = plan, .column_count = 3, .cells = cells, .rows = 3, .border = true,
            .column_lines = true, .width = VV_FLEX(1));
    }
    Section("TableView") {
        TableView(.key = "orders", .label = "Orders", .columns = columns, .column_count = 5,
            .rows = ORDER_COUNT, .text = order_text, .cell = order_cell, .compare = order_compare,
            .revision = 1, .select = VV_SELECT_MANY, .selection = &chosen, .height = 300, .border = true,
            .striped = true, .action = ORDERS);
        Label(vivid_format(ui, "%zu of 20,000 orders selected", vivid_rows_count(&chosen)),
            .size = VV_XS, .dimmed = true);
    }
}

static void large(Vivid *ui, VividId parent) {
    Section("VirtualList") Row(.gap = 24, .align = VV_START) {
        Paper(.padding = VV_SCALE_NONE, .border = true, .width = VV_FLEX(1)) VirtualList(.key = "million",
            .label = "Numbers", .count = 1000000, .row = number_row, .row_height = 30, .height = 260);
        Column(.width = VV_FLEX(1), .gap = 10, .align = VV_STRETCH) {
            Paper(.padding = VV_SCALE_NONE, .border = true) VirtualList(.key = "chat", .label = "Messages",
                .count = messages, .row = log_row, .varied = true, .follow = true,
                .row_height = 60, .height = 216);
            Row(.gap = 8) {
                PushButton("Add a message", .size = VV_XS, .variant = VV_LIGHT, .action = SEND);
                PushButton("Go to the first", .size = VV_XS, .variant = VV_NEUTRAL, .action = JUMP);
            }
        }
    }
    Section("DataView") {
        static const VividTab groups[] = {{.label = "Everyone"}, {.label = "Design"},
            {.label = "Engineering"}};
        Tabs(.key = "groups", .tabs = groups, .count = 3, .active = group, .style = VV_TABS_PILLS,
            .size = VV_XS, .action = FILTER)
            DataView(.key = "people", .label = "People", .count = 10, .item = person_card, .filter = in_group,
                .compare = by_name, .columns = grid ? 1 : 3, .selectable = true,
                .selected = person, .action = PEOPLE);
    }
}

static void moving(Vivid *ui, VividId parent) {
    Section("TreeView and SortableList") Row(.gap = 24, .align = VV_START) {
        Paper(.padding = VV_XS, .border = true, .width = VV_FLEX(1)) TreeView(.key = "files",
            .label = "Files", .child = file_child, .revision = 1, .selected = file, .expanded = true,
            .lines = true, .height = 230, .action = FILES);
        SortableList(.key = "steps", .label = "Steps", .count = 5, .row = step_row, .name = step_name,
            .grip = true, .width = VV_FLEX(1), .action = STEPS);
    }
    Section("Draggable and DropTarget") Row(.gap = 16, .align = VV_CENTER) {
        for (int64_t i = 0; i < 3; ++i)
            Draggable("color", .key = cities[i], .label = cities[i],
                .payload = (void *)(uintptr_t)(i + 1)) Paper(.padding = VV_XS,
                .border = true) Label(cities[i], .size = VV_SM);
        DropTarget("color", .label = "Favorite city", .width = 260, .height = 64, .action = DROPPED)
            Paper(.height = VV_FLEX(1), .border = true, .align = VV_CENTER, .justify = VV_CENTER)
                Label(taken < 0 ? "Drop a city here" : cities[taken], .size = VV_SM, .dimmed = taken < 0);
    }
}

static void view(Vivid *ui, VividId parent) {
    Section("Accordion") Accordion(.key = "faq") {
        AccordionItem("How do I install it?", .icon = "download",
            .open = true) Label("Add the package and include one header. There is nothing to configure.",
            .size = VV_SM, .dimmed = true);
        AccordionItem("Can I use my own theme?", .note = "Colors, fonts, spacing and corners",
            .icon = "palette") Label("Yes. Load one from JSON, or change the built-in ones.",
            .size = VV_SM, .dimmed = true);
        AccordionItem("Does it work offline?", .icon = "wifi-off", .disabled = true) {}
    }
    people(ui, parent);
    lists(ui, parent);
    tabs(ui, parent);
    tables(ui, parent);
    large(ui, parent);
    moving(ui, parent);
}

static bool documents(VividEvent e) {
    if (e.kind == VV_CHANGE) doc = e.index;
    if (e.kind == VV_PRESS && doc_count < 8) {
        snprintf(docs[doc_count], sizeof(docs[0]), "untitled%zu.txt", doc_count + 1);
        doc = (int64_t)doc_count++;
    }
    if (e.kind == VV_DISMISS && e.index >= 0 && (size_t)e.index < doc_count) {
        memmove(docs[e.index], docs[e.index + 1], (doc_count - (size_t)e.index - 1) * sizeof(docs[0]));
        doc = vivid_tab_removed(doc, e.index, --doc_count);
    }
    if (e.kind == VV_DROP) {
        const int64_t to = (int64_t)e.value;
        vivid_reorder(docs, doc_count, sizeof(docs[0]), (size_t)e.index, (size_t)to);
        doc = doc == e.index ? to : doc - (doc > e.index && doc <= to) + (doc < e.index && doc >= to);
    }
    return true;
}

static bool update(VividEvent e) {
    switch (e.action) {
        case ORDERS: return true;
        case FILES: if (e.kind == VV_CHANGE) file = (VividKey)e.index; return true;
        case STYLE: style = e.index; return true;
        case FILTER: group = e.index; return true;
        case DOCS: return documents(e);
        case STEPS: vivid_reorder(steps, 5, sizeof(steps[0]), (size_t)e.index, (size_t)e.value); return true;
        case DROPPED: taken = (int64_t)(uintptr_t)e.data - 1; return true;
        case SEND: if (messages < LOG) messages++; return true;
        case JUMP: vivid_virtuallist_show(e.ui, vivid_key("chat"), 0, VV_SHOW_TOP); return true;
        case PEOPLE: if (e.kind == VV_CHANGE) person = e.index; return true;
        default: return false;
    }
}

const Page page_data = {"Data", "table", view, update};
