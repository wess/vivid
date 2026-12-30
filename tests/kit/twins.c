#include "../check.h"
#include <vivid/kit.h>

/* Two components with one key share state, and the window still has to come to rest. */
typedef struct {
    const char *name;
    void (*build)(Vivid *ui, VividId parent, bool second);
} Pair;

static VividEditor *editors[2];
static VividPanes *panes[2];
static const double many[400] = {1, 5, 2, 8, 3}, few[] = {3, 1, 2};
static const VividOption options[] = {{.label = "One"}, {.label = "Two"}, {.label = "Three"}};
static const VividTab tabs[] = {{.label = "First tab"}, {.label = "Second tab"}, {.label = "Third tab"},
    {.label = "Fourth tab"}, {.label = "Fifth tab"}};
static const VividColumn columns[] = {{.title = "Name"}, {.title = "Size", .sortable = true}};
static const char *const cells[] = {"a", "1", "b", "2"};
static const VividMenuItem items[] = {{"Open", .action = 1}, {"Close", .action = 2}};
static const char drawing[] =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 20 10'><rect width='20' height='10' fill='#123456'/></svg>";
static const char table[] = "| A | B |\n|---|---|\n| one | two |\n\n- a\n- b\n\n```c\nint a;\n```\n";

static void row(Vivid *ui, VividId parent, size_t i, void *data) {
    vivid_label(ui, parent, (VividLabel){.text = data &&
        i % 2 ? "A longer row that wraps when the list is narrow, and is higher then" : "Row"});
}

static const char *cell(Vivid *ui, size_t r, size_t c, void *data) {
    (void)data;
    return vivid_format(ui, "%zu %zu", r, c);
}

static bool child(Vivid *ui, VividKey from, size_t i, VividTreeNode *node, void *data) {
    (void)ui; (void)data;
    if (from || i > 5) return false;
    *node = (VividTreeNode){.id = i + 1, .label = "Node", .branch = i == 1};
    return true;
}

static void bars(Vivid *ui, VividId parent, bool second) {
    BarChart("C", .key = "same", .data = many, .count = second ? 300 : 400);
}

static void lines(Vivid *ui, VividId parent, bool second) {
    LineChart("C", .key = "same", .data = many, .count = second ? 300 : 400);
}

static void areas(Vivid *ui, VividId parent, bool second) {
    AreaChart("C", .key = "same", .data = second ? few : many, .count = second ? 3 : 400);
}

static void dots(Vivid *ui, VividId parent, bool second) {
    static const VividDot at[] = {{1, 2}, {3, 4}, {5, 6}};
    const VividDots all = {.name = "S", .dots = at, .count = second ? 2 : 3};
    ScatterChart("C", .key = "same", .series = &all, .series_count = 1);
}

static void pies(Vivid *ui, VividId parent, bool second) {
    static const VividSlice all[] = {{.label = "A", .value = 1}, {.label = "B", .value = 2},
        {.label = "C", .value = 3}};
    PieChart("C", .key = "same", .slices = all, .count = second ? 2 : 3);
}

static void splits(Vivid *ui, VividId parent, bool second) {
    SplitPanel(.key = "same", .height = 100, .vertical = second, .ratio = second ? 0.3f : 0.6f) {
        SplitPane() Text("A");
        SplitPane() Text("B");
    }
}

static void strips(Vivid *ui, VividId parent, bool second) {
    Tabs(.key = "same", .tabs = tabs, .count = second ? 5 : 2, .active = second ? 4 : 0) Text("Body");
}

static void tabbars(Vivid *ui, VividId parent, bool second) {
    TabBar(.key = "same", .tabs = tabs, .count = second ? 5 : 2, .active = second ? 4 : 0);
}

static void lists(Vivid *ui, VividId parent, bool second) {
    VirtualList(.key = "same", .height = second ? 80 : 120, .count = second ? 50 : 1000, .row = row,
        .varied = second, .data = second ? "x" : NULL);
}

static void fitting(Vivid *ui, VividId parent, bool second) {
    VirtualList(.key = "same", .max_height = 90, .count = second ? 2 : 50, .row = row,
        .varied = true, .data = "x");
}

static void views(Vivid *ui, VividId parent, bool second) {
    DataView(.key = "same", .height = 100, .count = second ? 3 : 90, .item = row, .columns = second ? 2 : 1);
}

static void tableviews(Vivid *ui, VividId parent, bool second) {
    TableView(.key = "same", .height = second ? 90 : 130, .columns = columns, .column_count = 2,
        .rows = second ? 3 : 200, .text = cell, .sort = second ? 2 : 0);
}

static void tables(Vivid *ui, VividId parent, bool second) {
    Table(.key = "same", .columns = columns, .column_count = 2, .cells = cells, .rows = second ? 1 : 2);
}

static void trees(Vivid *ui, VividId parent, bool second) {
    TreeView(.key = "same", .height = 100, .child = child, .selected = second ? 2 : 1);
}

static void sorts(Vivid *ui, VividId parent, bool second) {
    SortableList(.key = "same", .count = second ? 2 : 4, .row = row);
}

static void sections(Vivid *ui, VividId parent, bool second) {
    Accordion(.key = "same") AccordionItem("Part", .open = second) Text("Inside");
}

static void drawings(Vivid *ui, VividId parent, bool second) {
    Picture(.key = "same", .svg = drawing, .width = second ? VV_FILL : 60);
}

static void fills(Vivid *ui, VividId parent, bool second) {
    (void)second;
    Picture(.key = "same", .svg = drawing, .width = VV_FILL);
}

static void spoilers(Vivid *ui, VividId parent, bool second) {
    Spoiler(.key = "same", .limit = 30, .expanded = second) VV_NODE(ui, parent, .height = second ? 20 : 200);
}

static void panels(Vivid *ui, VividId parent, bool second) {
    Panel("P", .key = "same", .collapsible = true, .collapsed = second) Text("Inside");
}

static void scrolls(Vivid *ui, VividId parent, bool second) {
    ScrollArea(.key = "same", .height = 60, .bars = VV_BARS_ACTIVE) VV_NODE(ui, parent,
        .height = second ? 20 : 400, .rigid = true);
}

static void slides(Vivid *ui, VividId parent, bool second) {
    Carousel(.key = "same", .height = 60, .count = second ? 2 : 3) Text("Slide");
}

static void documents(Vivid *ui, VividId parent, bool second) {
    MarkdownView(table, .key = "same", .size = second ? VV_XL : VV_XS);
}

static void covers(Vivid *ui, VividId parent, bool second) {
    static const char *const inner[] = {"left", "right"};
    LoadingOverlay(.visible = second) PushButton("Inside", .key = inner[second]);
}

static void folds(Vivid *ui, VividId parent, bool second) {
    Collapse(.key = "same", .open = second) Text("Inside");
}

static void presences(Vivid *ui, VividId parent, bool second) {
    Presence(.key = "same", .open = second) Text("Inside");
}

static void transitions(Vivid *ui, VividId parent, bool second) {
    Transition(.key = "same", .distance = second ? 5 : 9) Text("Inside");
}

static void switches(Vivid *ui, VividId parent, bool second) { ToggleSwitch("Same", .checked = second); }
static void checks(Vivid *ui, VividId parent, bool second) { Checkbox("Same", .checked = second); }
static void chips(Vivid *ui, VividId parent, bool second) { Chip("Same", .checked = second); }

static void segments(Vivid *ui, VividId parent, bool second) {
    SegmentedControl(options, .count = 3, .label = "Same", .selected = second ? 2 : 0);
}

static void entries(Vivid *ui, VividId parent, bool second) {
    TextInput("Same", .value = second ? "two" : "one");
}

static void areas_of_text(Vivid *ui, VividId parent, bool second) {
    TextArea("Same", .value = second ? "two\nlines\nmore" : "one", .autosize = true);
}

static void numbers(Vivid *ui, VividId parent, bool second) { NumberInput("Same", .value = second ? 2 : 1); }

static void pins(Vivid *ui, VividId parent, bool second) {
    PinInput("Same", .value = second ? "12" : "3", .length = second ? 4 : 6);
}

static void selects(Vivid *ui, VividId parent, bool second) {
    Select("Same", .options = options, .count = 3, .selected = second);
}

static void combos(Vivid *ui, VividId parent, bool second) {
    Combobox("Same", .options = options, .count = 3, .selected = second);
}

static void bar_values(Vivid *ui, VividId parent, bool second) {
    Progress(.key = "same", .value = second ? 80 : 20);
}

static void rings(Vivid *ui, VividId parent, bool second) {
    RingProgress(.key = "same", .value = second ? 80 : 20);
}

static void links(Vivid *ui, VividId parent, bool second) {
    NavLink("Same", .nested = true, .open = second, .active = second) NavLink("Child");
}

static void steps(Vivid *ui, VividId parent, bool second) {
    Stepper(.key = "same", .steps = options, .count = 3, .active = second);
}

static void pages(Vivid *ui, VividId parent, bool second) {
    Pagination(.key = "same", .page = second ? 5 : 1, .total = 9);
}

static void menus(Vivid *ui, VividId parent, bool second) {
    MenuBar(.key = "same", .items = items, .count = second ? 1 : 2);
}

static void popovers(Vivid *ui, VividId parent, bool second) {
    Popover("Same", .controlled = true, .open = second) Text("Inside");
}

static void modals(Vivid *ui, VividId parent, bool second) { Modal("Same", .open = second) Text("Inside"); }
static void drawers(Vivid *ui, VividId parent, bool second) { Drawer("Same", .open = second) Text("Inside"); }
static void tours(Vivid *ui, VividId parent, bool second) {
    static const VividTourStep all[] = {{.title = "A", .text = "a"}, {.title = "B", .text = "b"}};
    Tour(.steps = all, .count = 2, .open = true, .step = second);
}

static void codes(Vivid *ui, VividId parent, bool second) {
    Code(second ? "int a;\nint b;" : "x", .key = "same", .block = true, .copy = true);
}

static void badges(Vivid *ui, VividId parent, bool second) {
    Avatar(second ? "A B" : "C D", .key = "same");
    Badge("Same", .dot = second);
}

static void marked(Vivid *ui, VividId parent, bool second) {
    MarkdownEditor(editors[second], .key = "same", .height = second ? 40 : 90);
}

static void edited(Vivid *ui, VividId parent, bool second) {
    CodeEditor(editors[second], .key = "same", .height = second ? 40 : 90);
}

static void body(Vivid *ui, VividId parent, uint64_t item, void *data) {
    (void)data;
    Text(vivid_format(ui, "Item %u", (unsigned)item));
}

static void groups(Vivid *ui, VividId parent, bool second) {
    PaneGroup(.panes = panes[second], .key = "same", .height = second ? 90 : 160, .content = body);
}

static VividTurn turn(Vivid *ui, size_t i, void *data) {
    (void)ui;
    (void)data;
    return (VividTurn){.role = i % 2 ? VV_CHAT_ASSISTANT : VV_CHAT_USER, .text = table};
}

static void chats(Vivid *ui, VividId parent, bool second) {
    ChatView(.key = "same", .height = second ? 90 : 160, .count = second ? 3 : 30, .turn = turn);
}

static void thoughts(Vivid *ui, VividId parent, bool second) {
    Reasoning("A thought", .key = "same", .open = second);
}

static void tools(Vivid *ui, VividId parent, bool second) {
    ToolCall("read", .key = "same", .open = second, .result = "text", .status = VV_TOOL_DONE);
}

static void meters(Vivid *ui, VividId parent, bool second) {
    TokenMeter("Same", .used = second ? 90 : 10, .limit = 100);
}

static void days(Vivid *ui, VividId parent, bool second) {
    DatePicker("Same", .value = {2026, second ? 3 : 7, 4}, .today = {2026, 7, 4});
}

static void ranges(Vivid *ui, VividId parent, bool second) {
    RangeSlider("Same", .low = second ? 40 : 10, .high = second ? 90 : 30);
}

static void ratings(Vivid *ui, VividId parent, bool second) { Rating("Same", .value = second ? 4 : 1); }
static void tags(Vivid *ui, VividId parent, bool second) {
    static const char *const all[] = {"one", "two", "three"};
    TagsInput("Same", .tags = all, .count = second ? 3 : 1);
}

static void colors(Vivid *ui, VividId parent, bool second) {
    ColorInput("Same", .value = second ? VV_COLOR(0x123456) : VV_COLOR(0xabcdef));
}

static void transfers(Vivid *ui, VividId parent, bool second) {
    Transfer("Same", .options = options, .count = second ? 1 : 3);
}

static void spotlights(Vivid *ui, VividId parent, bool second) {
    static const VividSpotlightItem all[] = {{.label = "A"}, {.label = "B"}, {.label = "C"}};
    Spotlight("Search", .items = all, .count = second ? 3 : 1, .open = true);
}

static void autos(Vivid *ui, VividId parent, bool second) {
    Autocomplete("Same", .options = options, .count = 3, .value = second ? "Two" : "One");
}

static void secrets(Vivid *ui, VividId parent, bool second) {
    PasswordInput("Same", .value = second ? "two" : "one", .visible = second);
}

#define PAIR(name) {#name, name}
static const Pair pairs[] = {
    PAIR(bars), PAIR(lines), PAIR(areas), PAIR(dots), PAIR(pies), PAIR(splits), PAIR(strips), PAIR(tabbars),
    PAIR(lists), PAIR(fitting), PAIR(views), PAIR(tableviews), PAIR(tables), PAIR(trees), PAIR(sorts),
    PAIR(sections), PAIR(drawings), PAIR(spoilers), PAIR(panels), PAIR(scrolls), PAIR(slides),
    PAIR(documents), PAIR(covers), PAIR(folds), PAIR(presences), PAIR(transitions), PAIR(switches),
    PAIR(checks), PAIR(chips), PAIR(segments), PAIR(entries), PAIR(areas_of_text), PAIR(numbers), PAIR(pins),
    PAIR(selects), PAIR(combos), PAIR(bar_values), PAIR(rings), PAIR(links), PAIR(steps), PAIR(pages),
    PAIR(menus), PAIR(popovers), PAIR(modals), PAIR(drawers), PAIR(tours), PAIR(codes), PAIR(badges),
    PAIR(marked), PAIR(edited), PAIR(groups), PAIR(chats), PAIR(thoughts), PAIR(tools), PAIR(meters),
    PAIR(days), PAIR(ranges), PAIR(ratings), PAIR(tags), PAIR(colors), PAIR(transfers), PAIR(spotlights),
    PAIR(autos), PAIR(secrets),
};

static void view(Vivid *ui, const void *data) {
    const Pair *p = *(const Pair *const *)data;
    Row(.gap = 10, .align = VV_START) for (int second = 0; second < 2; ++second)
        Column(.width = second ? 420 : 200, .align = VV_STRETCH) p->build(ui, parent, second);
}

static void alone(Vivid *ui, const void *data) {
    const Pair *p = *(const Pair *const *)data;
    Column(.align = VV_STRETCH) p->build(ui, parent, false);
}

static double now;
static void frame(Vivid *ui, float width) { vivid_frame(ui, width, 600, 1, now); }

static bool rests(Vivid *ui, float width) {
    for (int i = 0; i < 12; ++i) { now += 0.5; frame(ui, width); }
    return !vivid_changed(ui) && vivid_deadline(ui) > now;
}

static void pair(const Pair *p) {
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &p);
    const bool first = rests(ui, 700), resized = rests(ui, 500);
    vivid_pointer(ui, 100, 40, false);
    const bool left = rests(ui, 500);
    vivid_pointer(ui, 400, 40, false);
    const bool right = rests(ui, 500);
    vivid_keyboard(ui, VV_TAB, 0);
    const bool focused = rests(ui, 700);
    if (!first || !resized || !left || !right || !focused)
        fprintf(stderr, "%s: a pair with one key never rests (%d %d %d %d %d)\n", p->name, first,
            resized, left, right, focused);
    CHECK(first && resized && left && right && focused);
    vivid_destroy(ui);
}

static void once(const Pair *p) {
    Vivid *ui = vivid_create(&(VividApp){.view = alone}, &p);
    CHECK(rests(ui, 700));
    for (int i = 0; i < 4; ++i) {
        now += 0.5;
        frame(ui, i % 2 ? 700 : 500);
        CHECK(vivid_changed(ui));
        now += 0.5;
        frame(ui, i % 2 ? 700 : 500);
        CHECK(!vivid_changed(ui));
    }
    vivid_destroy(ui);
}

int main(void) {
    const uint64_t shown[] = {1, 2, 3, 4};
    for (int i = 0; i < 2; ++i) {
        editors[i] = vivid_editor((VividEditorOptions){0});
        vivid_editor_set(editors[i], i ? "one" : "int a;\n# Two\n- three\n\n\n\n\nend");
        panes[i] = vivid_panes(shown, i ? 4 : 2);
        if (i) vivid_panes_split(panes[i], 1, VV_PANE_RIGHT, 9);
    }
    for (size_t i = 0; i < sizeof(pairs) / sizeof(*pairs); ++i) pair(&pairs[i]);
    const Pair sized[] = {PAIR(bars), PAIR(splits), PAIR(strips), PAIR(lists),
        PAIR(documents), {"filling", fills}};
    for (size_t i = 0; i < sizeof(sized) / sizeof(*sized); ++i) once(&sized[i]);
    for (int i = 0; i < 2; ++i) { vivid_editor_free(editors[i]); vivid_panes_free(panes[i]); }
    return REPORT("Twins");
}
