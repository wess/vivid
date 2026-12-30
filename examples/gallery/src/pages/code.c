#include "../page.h"

#include <string.h>

enum { EDIT = 1, RUN, LANGUAGE, WRAP, LOCK, NUMBERS, COMMENT, SEARCH, SWAP, QUERY };

static const char server[] =
    "import { serve } from \"bun\";\n"
    "import { connect, type Row } from \"./db\";\n"
    "\n"
    "interface Order extends Row {\n"
    "  id: number;\n"
    "  total: number;\n"
    "  paid: boolean;\n"
    "}\n"
    "\n"
    "const db = connect(process.env.DATABASE_URL);\n"
    "const port = Number(process.env.PORT ?? 8080);\n"
    "\n"
    "// Unpaid orders, the largest first.\n"
    "export const unpaid = async (limit = 20) => {\n"
    "  const rows = await db.query<Order>(`select * from orders\n"
    "    where not paid order by total desc limit ${limit}`);\n"
    "  return rows.map((row) => ({ ...row, total: row.total / 100 }));\n"
    "};\n"
    "\n"
    "serve({\n"
    "  port,\n"
    "  async fetch(request) {\n"
    "    const url = new URL(request.url);\n"
    "    if (url.pathname !== \"/orders\") {\n"
    "      return new Response(\"Not found\", { status: 404 });\n"
    "    }\n"
    "    const limt = Number(url.searchParams.get(\"limit\"));\n"
    "    return Response.json(await unpaid(limit));\n"
    "  },\n"
    "});\n";

typedef struct { VividLanguage language; const char *text; } Sample;
static const Sample samples[] = {
    {VV_LANGUAGE_RUST, "use std::collections::HashMap;\n\n/// Counts how often each word appears.\npub fn count<'a>(text: &'a str) -> HashMap<&'a str, usize> {\n    let mut words = HashMap::new();\n    for word in text.split_whitespace() {\n        *words.entry(word).or_insert(0) += 1;\n    }\n    words\n}\n\nfn main() {\n    println!(\"{:?}\", count(r#\"a \"b\" a\"#));\n}\n"},
    {VV_LANGUAGE_PYTHON, "from dataclasses import dataclass\n\n@dataclass\nclass Reading:\n    \"\"\"One value from a sensor.\"\"\"\n    name: str\n    value: float = 0.0\n\ndef average(readings: list[Reading]) -> float:\n    if not readings:\n        return 0.0  # Nothing to divide by.\n    return sum(r.value for r in readings) / len(readings)\n\nprint(f\"{average([Reading('hall', 21.5)]):.1f} degrees\")\n"},
    {VV_LANGUAGE_GO, "package main\n\nimport (\n\t\"fmt\"\n\t\"sync\"\n)\n\n// Each worker squares one number.\nfunc main() {\n\tvar group sync.WaitGroup\n\tresults := make([]int, 8)\n\tfor i := range results {\n\t\tgroup.Add(1)\n\t\tgo func() {\n\t\t\tdefer group.Done()\n\t\t\tresults[i] = i * i\n\t\t}()\n\t}\n\tgroup.Wait()\n\tfmt.Println(results)\n}\n"},
    {VV_LANGUAGE_C, "#include <stdio.h>\n#include <stdlib.h>\n\n#define ROWS 4\n\n/* Prints a triangle\n   of stars. */\nstatic void triangle(unsigned rows) {\n    for (unsigned i = 1; i <= rows; ++i)\n        printf(\"%*s\\n\", (int)(rows + i), \"*\");\n}\n\nint main(void) {\n    triangle(ROWS);\n    return EXIT_SUCCESS;\n}\n"},
    {VV_LANGUAGE_SQL, "-- Customers who spent the most this year.\nSELECT c.name, count(*) AS orders, sum(o.total) AS spent\nFROM customers c\nJOIN orders o ON o.customer = c.id\nWHERE o.placed >= date '2026-01-01' AND o.status <> 'cancelled'\nGROUP BY c.name\nHAVING sum(o.total) > 1000\nORDER BY spent DESC\nLIMIT 10;\n"},
    {VV_LANGUAGE_JSON, "{\n  \"name\": \"orders\",\n  \"version\": \"2.4.1\",\n  \"private\": true,\n  \"scripts\": { \"dev\": \"bun --watch src/index.ts\" },\n  \"limits\": { \"rows\": 500, \"timeout\": 2.5e3, \"proxy\": null }\n}\n"},
    {VV_LANGUAGE_TOML, "[package]\nname = \"orders\"\nedition = 2024\nreleased = 2026-03-14T09:30:00Z\n\n[dependencies]\nserde = { version = \"1\", features = [\"derive\"] }\n\n[profile.release]\nlto = true # Slower builds, faster program.\n"},
    {VV_LANGUAGE_YAML, "name: Release\non:\n  push:\n    tags: [\"v*\"]\njobs:\n  build:\n    runs-on: ubuntu-24.04\n    timeout-minutes: 15\n    steps:\n      - uses: actions/checkout@v4\n      - name: Test\n        run: |\n          bun install\n          bun test\n"},
    {VV_LANGUAGE_SHELL, "#!/bin/sh\nset -eu\n\nroot=\"$(git rev-parse --show-toplevel)\"\nfor file in \"$root\"/src/*.c; do\n    if grep -q 'TODO' \"$file\"; then\n        echo \"$file still has work in it\"\n    fi\ndone\n\ncat <<DONE\nLooked through $root\nDONE\n"},
    {VV_LANGUAGE_MARKDOWN, "# Release notes\n\n- [x] Faster start\n- [ ] A **new** icon, see [the draft](https://example.com)\n\n> Ship it on `Friday`.\n\n```js\nconst answer = 6 * 7; // Highlighted too.\n```\n"},
};
enum { SAMPLES = sizeof(samples) / sizeof(*samples) };
static const VividOption languages[SAMPLES] = {
    {.label = "Rust"}, {.label = "Python"}, {.label = "Go"}, {.label = "C"},
    {.label = "SQL"}, {.label = "JSON"},
    {.label = "TOML"}, {.label = "YAML"}, {.label = "Shell"}, {.label = "Markdown"}
};

static struct {
    VividEditor *main, *sample, *log, *query;
    int64_t language;
    unsigned runs;
    bool wrap, locked, plain;
} page;

static VividEditor *open(const char *text) {
    VividEditor *e = vivid_editor((VividEditorOptions){.multiline = true});
    vivid_editor_set(e, text);
    vivid_editor_select(e, 0, 0);
    return e;
}

static VividDiagnostic at(const char *word, VividSeverity severity, const char *message) {
    const size_t found = vivid_editor_find(page.main, word, 0, false, true);
    if (found == SIZE_MAX) return (VividDiagnostic){.line = SIZE_MAX};
    const size_t line = vivid_editor_line_at(page.main, found),
        start = found - vivid_editor_line_start(page.main, line);
    return (VividDiagnostic){line, start, start + strlen(word), severity, message};
}

static void view(Vivid *ui, VividId parent) {
    if (!page.main) {
        page.main = open(server);
        page.sample = open(samples[0].text);
        page.log =
            open("12:04:01 Listening on port 8080\n12:04:07 GET /orders 200 in 14 ms\n12:04:09 GET /order 404 in 1 ms\n12:05:30 GET /orders 500 in 2 ms\n12:05:30 limit is not defined\n");
        page.query = open("");
    }
    Section("CodeEditor") {
        const VividDiagnostic found[] = {
            at("limt", VV_SEVERITY_WARNING, "limt is declared, but nothing reads it. Did you mean limit?"),
            at("limit)", VV_SEVERITY_ERROR, "Cannot find the name limit."),
            at("Number(process.env.PORT ?? 8080)", VV_SEVERITY_HINT,
            "This can be written as +(process.env.PORT ?? 8080)."),
        };
        Examples() {
            PushButton("Find", .key = "find", .size = VV_XS, .variant = VV_NEUTRAL,
                .icon = "search", .action = SEARCH);
            PushButton("Toggle comment", .size = VV_XS, .variant = VV_NEUTRAL, .icon = "message-square-code",
                .action = COMMENT, .disabled = page.locked);
            ToggleSwitch("Wrap lines", .checked = page.wrap, .action = WRAP);
            ToggleSwitch("Read only", .checked = page.locked, .action = LOCK);
            ToggleSwitch("Hide numbers", .checked = page.plain, .action = NUMBERS);
        }
        CodeEditor(page.main, .key = "main", .label = "server.ts", .language = VV_LANGUAGE_TYPESCRIPT,
            .height = 420, .tab = 2, .action = EDIT, .diagnostics = found, .diagnostic_count = 3,
            .wrap = page.wrap, .readonly = page.locked, .no_numbers = page.plain);
        Label(vivid_format(ui, "Line %zu of %zu",
            vivid_editor_line_at(page.main, vivid_editor_selection(page.main).head) + 1,
            vivid_editor_lines(page.main)), .size = VV_SM, .dimmed = true);
    }
    Section("Languages") {
        Select("Language", .options = languages, .count = SAMPLES, .selected = page.language,
            .action = LANGUAGE, .width = 220);
        CodeEditor(page.sample, .key = "sample", .language = samples[page.language].language, .rows = 14,
            .action = EDIT, .hard_tabs = samples[page.language].language == VV_LANGUAGE_GO);
    }
    Section("A log with marks") {
        const size_t bad = vivid_editor_find(page.log, "500", 0, false, true),
            missing = vivid_editor_find(page.log, "404", 0, false, true);
        const VividMark marks[] = {{bad, bad + 3, vivid_alpha(vivid_tone(ui, VV_RED), 0.35f)},
            {missing, missing + 3, vivid_alpha(vivid_tone(ui, VV_ORANGE), 0.35f)}};
        CodeEditor(page.log, .key = "log", .label = "Server log", .readonly = true, .marks = marks,
            .mark_count = 2, .size = 12);
    }
    Section("Without a frame") {
        CodeEditor(page.query, .key = "query", .label = "Query", .language = VV_LANGUAGE_SQL,
            .placeholder = "select * from orders", .rows = 3, .bare = true, .no_numbers = true, .action = RUN,
            .background = vivid_theme(ui)->hover);
        Label(page.runs ? vivid_format(ui, "Ran %u time%s", page.runs, page.runs == 1 ? "" : "s") :
            "Command+Enter or Ctrl+Enter runs it.", .size = VV_SM, .dimmed = true);
    }
}

static bool update(VividEvent e) {
    switch (e.action) {
        case RUN: page.runs += e.kind == VV_SUBMIT; return true;
        case LANGUAGE:
            page.language = e.index;
            vivid_editor_set(page.sample, samples[page.language].text);
            vivid_editor_select(page.sample, 0, 0);
            return true;
        case WRAP: page.wrap = e.value > 0; return true;
        case LOCK: page.locked = e.value > 0; return true;
        case NUMBERS: page.plain = e.value > 0; return true;
        case COMMENT: return vivid_code_comment(page.main, VV_LANGUAGE_TYPESCRIPT);
        case SEARCH: vivid_code_find(e.ui, vivid_key("main"), true); return true;
        default: return e.action == EDIT;
    }
}

const Page page_code = {"Code", "code", view, update};
