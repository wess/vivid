#include "../page.h"

#include <string.h>

enum { SEND = 1, CHAT, MODEL, TUNE, REASON, SEARCH, BUILD, CITE, LONG, CLEAR, RETRY };

static const VividModel models[] = {
    {"meadow-large", "Meadow Large", "For long documents and hard problems", 1000000, {12, 60, 1.2}},
    {"meadow-medium", "Meadow Medium", "For most work", 200000, {3, 15, 0.3}},
    {"meadow-small", "Meadow Small", "Quick answers at a low price", 128000, {0.4, 1.6, 0.04}},
    {"local", "On this computer", "Nothing leaves your machine", 32000, {0}},
};
enum { MODELS = sizeof(models) / sizeof(*models) };

static const VividSource sources[] = {
    {"Read replicas", "https://docs.example.com/replicas",
    "A replica that lags by more than a minute stops taking reads."},
    {"orders/config.toml", "/srv/orders/config.toml", "max_replica_lag = \"30s\""},
};

static const char answer[] =
    "The export reads from the **replica**, and that one falls behind while the nightly job runs. Two changes help:\n"
    "\n"
    "1. Start the export after the job, at 03:30.\n"
    "2. Stop it when the replica is too far behind:\n"
    "\n"
    "```sql\n"
    "select replay_lag\n"
    "from pg_stat_replication\n"
    "where replay_lag > interval '30 seconds';\n"
    "```\n"
    "\n"
    "The limit comes from [your settings](https://docs.example.com/replicas). Should I change the schedule?";
static const char thoughts[] =
    "The totals differ by about 40 orders, and all of them are from after 02:00. The export starts at 02:00, so "
    "it may read rows that the replica doesn't have yet. *I should look at the lag before I blame the query.*";

static struct {
    VividChat *chat;
    int64_t model;
    double temperature;
    uint64_t tokens;
    VividUsage usage;
    double since;
    size_t written, thought;
    bool waiting, reasoning, search, build;
    char note[160];
} s;

static void begin(void) {
    static const VividToolUse tools[] = {
        {.name = "query_database", .status = VV_TOOL_DONE, .meta = "0.4 s",
         .arguments =
         "{\n  \"database\": \"orders\",\n  \"sql\": \"select count(*) from orders where day = '2027-03-01'\"\n}",
         .result = "{\"rows\": [{\"count\": 1812}]}"},
        {.name = "read_file", .status = VV_TOOL_FAILED, .meta = "12 ms",
        .arguments = "{\"path\": \"/srv/orders/export.log\"}",
         .result = "Permission denied"},
    };
    if (!s.chat) s.chat = vivid_chat();
    vivid_chat_clear(s.chat);
    vivid_chat_add(s.chat, (VividTurn){.role = VV_CHAT_SYSTEM,
        .text = "You help the orders team. Look before you change anything."});
    vivid_chat_add(s.chat, (VividTurn){.role = VV_CHAT_USER,
        .text = "Why does last night's export have fewer orders than the shop?", .meta = "09:12"});
    vivid_chat_add(s.chat, (VividTurn){.role = VV_CHAT_ASSISTANT, .name = "Meadow Medium", .meta = "09:12",
        .reasoning = thoughts,
        .text = "The database has **1,812** orders for that day, and the export has 1,772. The missing ones are all from after 02:00.",
        .tools = tools, .tool_count = 2, .sources = sources, .source_count = 2});
    s.model = 1;
    s.temperature = 0.7;
    s.tokens = 2048;
    s.usage = (VividUsage){41200, 3100, 96000};
    s.since = 0;
    s.waiting = false;
}

static void ask(Vivid *ui, const char *text) {
    vivid_chat_add(s.chat, (VividTurn){.role = VV_CHAT_USER, .text = text});
    s.usage.input += 400 + strlen(text) / 4;
    s.since = vivid_time(ui);
    s.waiting = true;
    s.written = s.thought = 0;
}

static void more(const char *text, size_t *at, size_t to, bool (*put)(VividChat *, const char *)) {
    char part[512];
    const size_t whole = strlen(text), end = to < whole ? to : whole;
    while (*at < end) {
        const size_t n = end - *at < sizeof(part) - 1 ? end - *at : sizeof(part) - 1;
        memcpy(part, text + *at, n);
        part[n] = 0;
        put(s.chat, part);
        *at += n;
    }
}

static void receive(Vivid *ui) {
    const double passed = vivid_time(ui) - s.since;
    if (!(s.since > 0)) return;
    vivid_animate(ui);
    if (passed < 0.9) return;
    if (s.waiting) {
        s.waiting = false;
        vivid_chat_reply(s.chat);
    }
    more(thoughts, &s.thought, (size_t)((passed - 0.9) * 300), vivid_chat_think);
    if (s.thought < sizeof(thoughts) - 1) return;
    more(answer, &s.written, (size_t)((passed - 0.9) * 300) - s.thought, vivid_chat_write);
    if (s.written < sizeof(answer) - 1) return;
    s.usage.output += (sizeof(answer) + sizeof(thoughts)) / 4;
    s.since = 0;
    vivid_chat_end(s.chat, NULL);
}

static void footer(Vivid *ui, VividId parent, size_t index, void *data) {
    const VividTurn *turn = vivid_chat_turn(s.chat, index);
    (void)data;
    if (!turn || turn->role != VV_CHAT_ASSISTANT || turn->streaming) return;
    Row(.gap = 4) {
        CopyButton(turn->text, .label = "Copy the answer", .compact = true, .size = VV_XS);
        if (index + 1 == vivid_chat_count(s.chat))
            ActionIcon("refresh-cw", .label = "Answer again", .size = VV_XS, .action = RETRY);
    }
}

static void conversation(Vivid *ui, VividId parent) {
    const VividTheme *t = vivid_theme(ui);
    receive(ui);
    Row(.gap = 24, .wrap = true, .align = VV_START) {
        Column(.width = VV_FLEX(1), .min_width = 420, .gap = 10, .align = VV_STRETCH) {
            Column(.height = 520, .border = 1, .outline = t->border, .radius = 8,
                .clip = true, .align = VV_STRETCH)
                ChatView(.key = "chat", .chat = s.chat, .reading = 680,
                    .pending = s.waiting ? "Thinking" : NULL, .footer = footer,
                    .empty = "Ask anything about the orders service.", .action = CHAT);
            Composer("Ask about the orders service", .key = "prompt", .busy = s.since > 0,
                .attachments = true, .hint = "Enter sends, and Shift+Enter starts a new line.",
                .action = SEND);
            Examples() {
                PushButton("Ten thousand turns", .size = VV_XS, .variant = VV_NEUTRAL, .action = LONG);
                PushButton("Clear", .size = VV_XS, .variant = VV_NEUTRAL, .action = CLEAR);
                if (*s.note) Label(s.note, .size = VV_SM, .dimmed = true);
            }
        }
        Column(.width = 260, .gap = 18, .align = VV_STRETCH) {
            ModelPicker("Model", .models = models, .count = MODELS,
                .selected = models[s.model].id, .action = MODEL);
            TokenMeter("Context", .used = vivid_usage_total(s.usage), .limit = models[s.model].context);
            Cost("This conversation", .usage = s.usage,
                .pricing = models[s.model].pricing, .breakdown = true);
            ModelSettings(.key = "tune", .temperature = s.temperature, .max_tokens = s.tokens,
                .ceiling = 8192, .action = TUNE);
        }
    }
}

static void turns(Vivid *ui, VividId parent) {
    ChatMessage("Can you tidy up the release notes?\nKeep them *short*.", .key = "one", .meta = "10:02");
    ChatMessage("Here is a shorter version. I left out the internal tickets, since customers can't open them.",
            .key = "two", .role = VV_CHAT_ASSISTANT, .name = "Meadow Small", .meta = "10:02") {
        Row(.gap = 8) {
            PushButton("Use it", .size = VV_XS, .action = CITE);
            PushButton("Shorter", .size = VV_XS, .variant = VV_LIGHT, .action = CITE);
        }
    }
    ChatMessage("The next step is to", .key = "three", .role = VV_CHAT_ASSISTANT, .no_avatar = true,
        .error = "The connection closed before the answer was complete.");
    ChatMessage("Answers are in English from here on.", .key = "four", .role = VV_CHAT_SYSTEM);
    ChatMessage("`3 files changed`", .key = "five", .role = VV_CHAT_TOOL, .name = "git diff");
}

static void parts(Vivid *ui, VividId parent) {
    Reasoning(thoughts, .open = s.reasoning, .action = REASON, .key = "reasoning");
    ToolCall("search_docs", .status = VV_TOOL_DONE, .meta = "1.2 s", .open = s.search, .action = SEARCH,
        .arguments = "{\"query\": \"replica lag\", \"limit\": 5}",
        .result = "Two pages mention it:\n- Read replicas\n- Nightly jobs");
    ToolCall("run_tests", .status = VV_TOOL_FAILED, .meta = "38 s", .open = s.build, .action = BUILD,
        .arguments = "{\"suite\": \"export\"}",
        .result = "1 of 214 tests failed\nexport_waits_for_replica: expected 0 rows, got 40");
    ToolCall("deploy", .status = VV_TOOL_QUEUED);
}

static void view(Vivid *ui, VividId parent) {
    if (!s.chat) begin();
    Section("Conversation") conversation(ui, parent);
    Section("Turns") Column(.gap = 18, .max_width = 720, .align = VV_STRETCH) turns(ui, parent);
    Section("Reasoning and tools") Column(.gap = 10, .max_width = 720, .align = VV_STRETCH) parts(ui, parent);
    Section("Sources") Column(.gap = 10, .max_width = 720, .align = VV_STRETCH) {
        Row(.gap = 6, .align = VV_CENTER, .wrap = true) {
            Label("The lag limit is 30 seconds.", .size = VV_SM);
            Citation(.number = 1, .label = "Read replicas", .action = CITE);
            Citation(.number = 2, .action = CITE);
            Citation(.number = 3, .label = "Not a link");
        }
        Sources(.sources = sources, .count = 2, .title = "Sources", .excerpts = true, .action = CITE);
    }
    Section("Usage") Column(.gap = 14, .max_width = 320, .align = VV_STRETCH) {
        TokenMeter("Context", .used = 31000, .limit = 200000);
        TokenMeter("Context", .used = 162000, .limit = 200000);
        TokenMeter("Context", .used = 191000, .limit = 200000);
        TokenMeter("Session", .used = 31000, .limit = 200000, .no_bar = true);
        Cost("Today", .usage = {.input = 2400, .output = 600}, .pricing = models[2].pricing);
    }
    Section("Waiting") Row(.gap = 28, .align = VV_CENTER, .wrap = true) {
        Thinking(NULL);
        Thinking("Searching the web");
        Thinking("Running the tests", .color = VV_TEAL, .size = VV_MD);
        ToolCall("read_file", .status = VV_TOOL_RUNNING, .width = 260);
        StreamingText("It writes the answer one word at", .key = "stream");
    }
}

static void many(void) {
    vivid_chat_clear(s.chat);
    for (unsigned i = 0; i < 5000; ++i) {
        char text[64];
        snprintf(text, sizeof(text), "What about order %u?", 40000 + i);
        vivid_chat_add(s.chat, (VividTurn){.role = VV_CHAT_USER, .text = text});
        vivid_chat_add(s.chat, (VividTurn){.role = VV_CHAT_ASSISTANT,
            .text = i % 3 ? "It **shipped** on Tuesday, and `tracking` is on." : answer});
    }
}

static bool update(VividEvent e) {
    switch (e.action) {
        case SEND:
            if (e.kind == VV_SUBMIT) ask(e.ui, e.text);
            else if (e.kind == VV_DISMISS) {
                s.since = 0;
                s.waiting = false;
                vivid_chat_end(s.chat, "You stopped the answer.");
            } else if (e.kind == VV_PRESS)
                snprintf(s.note, sizeof(s.note), "The application opens a file picker here.");
            return true;
        case CHAT:
            if (e.kind == VV_PRESS || e.kind == VV_URL)
                snprintf(s.note, sizeof(s.note), "Pressed %s", e.text ? e.text : "a source");
            return true;
        case MODEL: s.model = e.index; return true;
        case TUNE:
            if (e.index == VV_MODEL_TEMPERATURE) s.temperature = *(const double *)e.data;
            else s.tokens = (uint64_t)*(const double *)e.data;
            return true;
        case REASON: if (e.kind == VV_CHANGE) s.reasoning = e.value > 0; return true;
        case SEARCH: s.search = e.value > 0; return true;
        case BUILD: s.build = e.value > 0; return true;
        case LONG: many(); return true;
        case CLEAR: vivid_chat_clear(s.chat);
        s.usage = (VividUsage){0};
        s.since = 0;
        s.waiting = false;
        return true;
        case RETRY: if (!(s.since > 0)) ask(e.ui, "Try that again, please."); return true;
        default: return e.action == CITE;
    }
}

const Page page_ai = {"AI", "sparkles", view, update};
