#include "../page.h"
#include <vivid/task.h>
#include <vivid/window.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { FETCH = 1, WORK, WARN, NOTIFY, PLAN, NAME, TOOLS, AGAIN, CHECK, ARRIVED = 50, FLIGHTS = 8 };

static struct {
    VividDevDock dock;
    bool closed, quiet, checked;
    int64_t plan;
    unsigned requests;
    uint64_t flights[FLIGHTS];
    char name[64];
    size_t problems;
    VividDevFinding worst;
} state;

static const VividOption plans[] = {{.label = "Free"}, {.label = "Pro"}, {.label = "Team"}};
static const VividDevPair sent[] = {{"Accept", "application/json"}, {"Cookie", "session=8f2c1a; theme=dark"}};
static const VividDevPair received[] = {{"Content-Type", "application/json"}, {"Cache-Control", "max-age=60"},
    {"Set-Cookie", "session=8f2c1a; Path=/; HttpOnly"}};
static const char *const reply =
    "{\n  \"items\": [\n    {\"id\": 41, \"title\": \"Quarterly report\"},\n    {\"id\": 42, \"title\": \"Travel budget\"}\n  ],\n  \"page\": 1\n}";

static void settings(Vivid *ui) {
    const VividDevEntry entries[] = {
        {"theme", "dark", NULL}, {"plan", plans[state.plan].label, NULL}, {"notifications",
            state.quiet ? "off" : "on", NULL}, {"window", "1280 \xc3\x97 820", NULL}};
    vivid_dev_storage(ui, (VividDevStorage){.id = "settings", .name = "Settings",
        .entries = entries, .count = 4});
}

static void seed(Vivid *ui) {
    static const struct { const char *method, *url; VividDevKind kind; int status; unsigned transferred, size;
        double wait; bool cached; } past[] = {
        {"GET", "https://api.example.com/v1/session", VV_DEV_DOCUMENT, 200, 1204, 3180, 0.046, false},
        {"GET", "https://cdn.example.com/assets/app.css", VV_DEV_STYLESHEET, 200, 8940, 41220, 0.088, false},
        {"GET", "https://cdn.example.com/assets/inter.woff2", VV_DEV_FONT, 200, 0, 31002, 0.003, true},
        {"POST", "https://api.example.com/v1/events", VV_DEV_FETCH, 202, 612, 612, 0.024, false},
        {"GET", "https://api.example.com/v1/items?page=1", VV_DEV_FETCH, 503, 344, 344, 0.214, false}};
    static const char *const columns[] = {"Domain", "Expires"};
    static const char *const mine[] = {"example.com", "Session"},
        *const theirs[] = {".example.com", "In 30 days"};
    static const VividDevEntry cookies[] = {{"session", "8f2c1a", mine}, {"theme", "dark", theirs}};
    static const VividDevEntry cache[] = {{"items?page=1", "2 items, 11.8 KB", NULL}, {"avatar/41",
        "image/webp, 4.2 KB", NULL}};
    vivid_dev_start(ui, (VividDevLimits){0});
    settings(ui);
    vivid_dev_storage(ui, (VividDevStorage){.id = "cookies", .name = "example.com", .kind = VV_DEV_COOKIES,
        .columns = columns, .column_count = 2, .entries = cookies, .count = 2});
    vivid_dev_storage(ui, (VividDevStorage){.id = "cache", .name = "Responses", .kind = VV_DEV_CACHE,
        .entries = cache, .count = 2});
    for (unsigned i = 0; i < 5; ++i) {
        const bool fresh = !past[i].cached;
        vivid_dev_begin(ui, (VividDevRequest){
            .method = past[i].method, .url = past[i].url, .kind = past[i].kind, .status = past[i].status,
                .state = past[i].status < 400 ? VV_DEV_FINISHED : VV_DEV_FAILED,
                .status_text = past[i].status == 200 ? "OK" : past[i].status == 202 ? "Accepted" :
                "Service Unavailable", .transferred = past[i].transferred, .size = past[i].size,
                .cached = past[i].cached, .protocol = "h2", .priority = "High",
                .address = "93.184.216.34:443", .sent = sent, .sent_count = 2, .received = received,
                .received_count = 3, .reply = reply, .started = 0.001 + i * 0.06, .source = VV_DEV_HERE,
                .phases = {0.001 + i * 0.001, fresh ? 0.004 : 0, fresh ? 0.009 : 0, fresh ? 0.016 : 0,
                0.002, past[i].wait}});
    }
    vivid_dev_event(ui, (VividDevEvent){VV_DEV_WORK, "Load the theme", 0.002, 0.003, VV_DEV_HERE});
    vivid_dev_event(ui, (VividDevEvent){VV_DEV_LAYOUT, "Arrange the list", 0.090, 0.012, VV_DEV_HERE});
    vivid_dev_event(ui, (VividDevEvent){VV_DEV_PAINT, "Draw the charts", 0.104, 0.007, VV_DEV_HERE});
    vivid_dev_event(ui, (VividDevEvent){VV_DEV_WORK, "Build the search index", 0.310, 0.028, VV_DEV_HERE});
    VV_DEV_NOTE(ui, VV_DEV_INFO, "The inspector is ready. Use the application, and watch what it reports.");
    vivid_dev_log(ui, (VividDevLog){.level = VV_DEV_WARNING, .message = "The theme has no color for notices",
        .source = VV_DEV_HERE, .details = (VividDevPair[]){{"scheme", "dark"}, {"uses", "cyan 8"}},
        .detail_count = 2});
}

static void fetch(Vivid *ui) {
    const unsigned n = ++state.requests, slot = n % FLIGHTS;
    char url[64];
    snprintf(url, sizeof(url), "https://api.example.com/v1/items?page=%u", n);
    state.flights[slot] = vivid_dev_begin(ui, (VividDevRequest){.url = url, .kind = VV_DEV_FETCH,
        .sent = sent, .sent_count = 2, .source = VV_DEV_HERE});
    vivid_timer(ui, ARRIVED + slot, 0.25 + (n % 5) * 0.12, false);
}

static void arrived(Vivid *ui, unsigned slot) {
    const unsigned n = state.requests;
    const bool failed = n % 4 == 0;
    VividDevRequest r = {.status = failed ? 503 : 200, .status_text = failed ? "Service Unavailable" : "OK",
        .state = failed ? VV_DEV_FAILED : VV_DEV_FINISHED, .transferred = 4200 + n * 137,
        .size = 11800 + n * 402, .protocol = "h2", .priority = "High", .address = "93.184.216.34:443",
        .received = received, .received_count = 3, .reply = failed ? NULL : reply,
        .error = failed ? "The server is busy" : NULL, .phases = {0.002, 0.004, 0.011, 0.018, 0.003,
        0.021 + (n % 6) * 0.014}};
    vivid_dev_finish(ui, state.flights[slot], r);
    if (failed) VV_DEV_NOTE(ui, VV_DEV_ERROR, "The items didn\xe2\x80\x99t load, because the server is busy");
}

static bool update(VividEvent e) {
    Vivid *ui = e.ui;
    if (e.kind == VV_TIMER && e.action >= ARRIVED && e.action < ARRIVED + FLIGHTS) {
        arrived(ui, e.action - ARRIVED);
        return true;
    }
    if (e.action == TOOLS && e.kind == VV_DISMISS) { state.closed = true; return true; }
    if (e.action == TOOLS && e.kind == VV_CHANGE && e.data) {
        const VividDevChange change = *(const VividDevChange *)e.data;
        if (change.what != VV_DEV_DOCKED) return false;
        if (change.dock != VV_DEV_WINDOW) state.dock = change.dock;
        else if (vivid_devtools_open(ui, (VividDevTools){.fixed = true})) state.closed = true;
        return true;
    }
    if (e.kind == VV_CHANGE && e.action == NOTIFY) {
        state.quiet = e.value <= 0;
        VV_DEV_NOTE(ui, VV_DEV_LOG, state.quiet ? "Notifications are off" : "Notifications are on");
        settings(ui);
        return true;
    }
    if (e.kind == VV_CHANGE && e.action == PLAN && e.index >= 0 && e.index < 3) {
        state.plan = e.index;
        settings(ui);
        return true;
    }
    if (e.kind == VV_CHANGE && e.action == NAME && e.text) {
        snprintf(state.name, sizeof(state.name), "%s", e.text);
        return true;
    }
    if (e.kind != VV_PRESS) return false;
    switch (e.action) {
        case FETCH: fetch(ui); return true;
        case WORK: {
            volatile double sum = 0;
            VV_DEV_MEASURE(ui, VV_DEV_WORK, "Build the search index") for (unsigned i = 0;
                i < 2000000; ++i) sum += sqrt(i);
            return true;
        }
        case WARN:
            vivid_dev_log(ui, (VividDevLog){.level = VV_DEV_WARNING,
                .message = "The layout took longer than a frame", .source = VV_DEV_HERE,
                .details = (VividDevPair[]){{"budget", "16.7 ms"}, {"actual", "22.4 ms"}},
                .detail_count = 2});
            return true;
        case AGAIN: state.closed = false; return true;
        case CHECK: state.checked = true; state.problems = vivid_dev_audit(ui, &state.worst, 1); return true;
        default: return false;
    }
}

static void sample(Vivid *ui, VividId parent, bool wide) {
    Column(.key = "sample", .width = wide ? VV_FILL : VV_FLEX(1), .padding = 20,
            .gap = 14, .align = VV_STRETCH) {
        Title("Reading list", .order = 3);
        Label("Everything here reports what it does. Select an element in the inspector to see its style.",
            .size = VV_SM, .dimmed = true);
        TextInput("Name of the list", .value = state.name, .placeholder = "Winter",
            .action = NAME, .key = "listname");
        Row(.gap = 8, .wrap = true) {
            PushButton("Fetch items", .action = FETCH, .size = VV_XS);
            PushButton("Slow work", .action = WORK, .variant = VV_OUTLINE, .size = VV_XS);
            PushButton("Warn", .action = WARN, .variant = VV_LIGHT, .color = VV_YELLOW, .size = VV_XS);
        }
        Card(.gap = VV_SM) {
            Checkbox("Email notifications", .checked = !state.quiet, .action = NOTIFY);
            RadioGroup("Plan", .options = plans, .count = 3, .selected = state.plan, .action = PLAN);
        }
        if (state.closed)
            PushButton("Show the inspector", .action = AGAIN, .variant = VV_OUTLINE, .size = VV_XS);
    }
}

static void view(Vivid *ui, VividId parent) {
    if (!vivid_dev_started(ui)) seed(ui);
    const VividTheme *t = vivid_theme(ui);
    const bool below = state.dock == VV_DEV_BOTTOM;
    Section("Inspector") {
        Label("It shows the elements of this window and leaves itself out. The buttons at its top left dock it to a side or open it in a window.",
            .dimmed = true);
        VV_BLOCK((VividNode){.flow = below ? VV_COLUMN : VV_ROW, .width = VV_FILL, .height = below ? 0 : 600,
                .align = VV_STRETCH, .border = 1, .padding = 1, .outline = t->border, .clip = true}) {
            sample(ui, parent, below);
            if (!state.closed) {
                Column(.width = below ? VV_FILL : 600, .height = below ? 420 : 0, .rigid = true,
                    .outline = t->border, .borders = {below, 0, 0, !below}, .align = VV_STRETCH)
                    DevTools(.key = "inspector", .action = TOOLS, .dock = state.dock, .height = VV_FLEX(1));
            }
        }
    }
    Section("One tab of an inspector") {
        Label("Without the buttons to move and close it, an inspector fits in a page. This one starts with the logs.",
            .dimmed = true);
        Column(.width = VV_FILL, .height = 240, .border = 1, .padding = 1, .outline = t->border,
            .clip = true, .align = VV_STRETCH)
            DevTools(.key = "logs", .tab = VV_DEV_LOGS, .fixed = true, .height = VV_FLEX(1));
    }
    Section("Audit in code") {
        Label("The checks of the audit tab also run without an inspector, such as in a test.",
            .dimmed = true);
        Examples() {
            PushButton("Check this window", .action = CHECK, .variant = VV_OUTLINE);
            if (state.checked)
                Label(state.problems ? vivid_format(ui, "%zu found. The worst is in %s: %s", state.problems,
                    state.worst.element, state.worst.message) : "No issues found", .size = VV_SM);
        }
    }
}

const Page page_devtools = {"Developer tools", "wrench", view, update};
