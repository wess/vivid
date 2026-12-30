#include "../page.h"

#include <string.h>

enum { NOTES = 1, AGAIN, DRAFT, BOLD, ITALIC, CODE, LINK, READING };

static const char notes[] =
    "# Moving the orders service\n"
    "The service moves to the new cluster on **Tuesday at 07:00**. Nothing changes for customers, and "
    "*read-only mode* lasts about ten minutes. The full plan is in [the runbook](https://example.com/runbook).\n"
    "\n"
    "## Before the move\n"
    "- [x] Copy the database, and check it with `pg_verifybackup`\n"
    "- [x] Lower the time to live of `orders.example.com` to 60 seconds\n"
    "- [ ] Tell support, who answer questions in [[Channel/orders|the orders channel]]\n"
    "- [ ] Turn off the nightly export\n"
    "\n"
    "## Steps\n"
    "1. Turn on read-only mode.\n"
    "2. Wait until the replica has caught up:\n"
    "   ```sql\n"
    "   -- Zero rows means that it is done.\n"
    "   select client_addr, replay_lag\n"
    "   from pg_stat_replication\n"
    "   where replay_lag > interval '1 second';\n"
    "   ```\n"
    "3. Point the name at the new cluster.\n"
    "   - Use the *weighted* record.\n"
    "   - Keep the ~~old address~~ previous record for a day.\n"
    "\n"
    "> The old cluster stays up until Friday.\n"
    "> > If something looks wrong, go back first and ask questions later.\n"
    "\n"
    "### Capacity\n"
    "| Cluster | Nodes | Orders per second | Note |\n"
    "|:--------|:-----:|------------------:|------|\n"
    "| Current | 3 | 1,850 | Runs at ==82%== on Mondays |\n"
    "| New | 5 | 4,200 | Has room for the winter |\n"
    "\n"
    "---\n"
    "Questions go to <ops@example.com>, or to https://example.com/status.\n";

static const char answer[] =
    "You can read the file one line at a time, so its size doesn't matter:\n"
    "\n"
    "```python\n"
    "def longest(path: str) -> str:\n"
    "    best = \"\"\n"
    "    with open(path, encoding=\"utf-8\") as lines:\n"
    "        for line in lines:\n"
    "            if len(line) > len(best):\n"
    "                best = line\n"
    "    return best.rstrip(\"\\n\")\n"
    "```\n"
    "\n"
    "A few things to know:\n"
    "\n"
    "1. **Memory** stays flat, because only two lines are held at once.\n"
    "2. When two lines are equally long, the *first* one wins.\n"
    "3. An empty file gives `\"\"`, not an error.\n"
    "\n"
    "Would you like a version that returns the line number too?";

static const char draft[] =
    "# Release notes for 2.4\n"
    "Write in plain text. The line with the caret shows its marks, and *every other line* is "
    "**formatted**, with `code` and [links](https://example.com/releases).\n"
    "\n"
    "## To do\n"
    "- [x] Collect the merged changes\n"
    "- [ ] Write a line about the new importer\n"
    "- [ ] Ask Priya to check the upgrade steps\n"
    "\n"
    "## Upgrading\n"
    "1. Stop the workers.\n"
    "2. Install the new package, then run:\n"
    "```sh\n"
    "orders migrate --check && orders migrate # Takes about a minute.\n"
    "```\n"
    "3. Start the workers again.\n"
    "   - Watch the queue for ten minutes.\n"
    "\n"
    "> Version 2.2 and older have to go through 2.3 first.\n"
    "\n"
    "| Version | Supported until |\n"
    "|---------|-----------------|\n"
    "| 2.4     | March 2028      |\n"
    "\n"
    "---\n"
    "The importer reads ==CSV and JSON==, and ~~XML~~ is gone.\n";

static struct {
    VividEditor *draft;
    bool reading;
    char notes[sizeof(notes) + 16];
    char reply[sizeof(answer)];
    char opened[256];
    double since;
    bool started;
} s;

static const char *stream(Vivid *ui) {
    const double now = vivid_time(ui);
    if (!s.since) s.since = now;
    const size_t whole = sizeof(answer) - 1, letters = (size_t)((now - s.since) * 220);
    const size_t shown = letters < whole ? letters : whole;
    memcpy(s.reply, answer, shown);
    s.reply[shown] = 0;
    if (shown < whole) vivid_animate(ui);
    return s.reply;
}

static void tool(Vivid *ui, VividId parent, const char *icon, const char *label, unsigned action) {
    ActionIcon(icon, .label = label, .action = action, .disabled = s.reading,
        .variant = VV_SUBTLE, .color = VV_GRAY);
}

static void writing(Vivid *ui, VividId parent) {
    Examples() {
        tool(ui, parent, "bold", "Bold", BOLD);
        tool(ui, parent, "italic", "Italic", ITALIC);
        tool(ui, parent, "code", "Code", CODE);
        tool(ui, parent, "link", "Link", LINK);
        ToggleSwitch("Read only", .checked = s.reading, .action = READING);
    }
    MarkdownEditor(s.draft, .key = "draft", .label = "Release notes", .placeholder = "Write something",
        .rows = 8, .readonly = s.reading, .max_width = 720, .action = DRAFT);
}

static void view(Vivid *ui, VividId parent) {
    if (!s.started) {
        s.started = true;
        memcpy(s.notes, notes, sizeof(notes));
        s.draft = vivid_editor((VividEditorOptions){.multiline = true});
        vivid_editor_set(s.draft, draft);
    }
    Section("MarkdownView") {
        Paper(.border = true, .padding = VV_XL, .max_width = 720, .align = VV_STRETCH)
            MarkdownView(s.notes, .key = "notes", .label = "Notes about the move", .action = NOTES);
        Label(*s.opened ? s.opened : "Links send their address, and the boxes change the text.",
            .size = VV_SM, .dimmed = true);
    }
    Section("MarkdownEditor") writing(ui, parent);
    Section("A reply that is still being written") {
        Examples() PushButton("Write it again", .action = AGAIN);
        Paper(.border = true, .padding = VV_LG, .max_width = 720, .min_height = 380, .align = VV_STRETCH)
            MarkdownView(stream(ui), .key = "reply", .label = "Reply");
    }
}

static bool update(VividEvent e) {
    switch (e.action) {
        case NOTES:
            if (e.kind == VV_CHANGE) snprintf(s.notes, sizeof(s.notes), "%s", e.text);
            else if (e.kind == VV_URL) snprintf(s.opened, sizeof(s.opened), "Pressed %s", e.text);
            return true;
        case DRAFT:
            if (e.kind == VV_URL) snprintf(s.opened, sizeof(s.opened), "Pressed %s", e.text);
            return true;
        case BOLD: vivid_markdown_mark(s.draft, "**"); return true;
        case ITALIC: vivid_markdown_mark(s.draft, "*"); return true;
        case CODE: vivid_markdown_mark(s.draft, "`"); return true;
        case LINK: vivid_markdown_link(s.draft); return true;
        case READING: s.reading = e.value > 0; return true;
        case AGAIN: s.since = 0; return true;
        default: return false;
    }
}

const Page page_markdown = {"Markdown", "file-text", view, update};
