#include "../page.h"

static const char *const sample =
    "Vivid draws native desktop interfaces in C. This paragraph wraps to the width of its parent.";
static const char *const program =
    "static void view(Vivid *ui, const void *data) {\n"
    "    const State *state = data;\n"
    "    Column(.padding = 20, .gap = 12) {\n"
    "        Label(vivid_format(ui, \"Count: %d\", state->count), .size = VV_LG);\n"
    "        PushButton(\"Add one\", .icon = \"plus\", .action = ADD);\n"
    "    }\n"
    "}";

static void headings(Vivid *ui, VividId parent) {
    Section("Title")
        for (unsigned order = 1; order <= 6; ++order) Title("The quick brown fox", .order = order);
    Section("Label") {
        for (VividScale size = VV_XS; size <= VV_XL; ++size) Label("Five sizes of text", .size = size);
        Label(sample, .max_width = 360);
        Label(sample, .max_width = 360, .lines = 1, .dimmed = true);
        Examples() {
            Label("Bold", .bold = true);
            Label("Italic", .italic = true);
            Label("Underline", .underline = true);
            Label("Strike", .strike = true);
            Label("Mono", .mono = true);
            Label("Accent", .color = VV_ACCENT);
            Label("Danger", .color = VV_DANGER);
            Label("Dimmed", .dimmed = true);
        }
    }
}

static void inlines(Vivid *ui, VividId parent) {
    Section("Anchor") Examples() {
        Anchor("Release notes", .url = "https://example.com/notes");
        Anchor("Documentation", .url = "https://example.com/docs", .external = true);
        Anchor("Quiet link", .plain = true, .action = 1);
        Anchor("Delete this account", .color = VV_DANGER, .action = 1);
        Anchor("Small", .size = VV_XS, .action = 1);
        Anchor("Disabled", .disabled = true, .action = 1);
    }
    Section("Badge") {
        static const char *const names[] = {"Filled", "Light", "Outline", "Subtle", "Neutral",
            "Transparent", "White"};
        Examples() for (unsigned i = 0; i < 7; ++i) Badge(names[i], .variant = VV_FILLED + i);
        Examples() for (VividScale size = VV_XS; size <= VV_XL; ++size) Badge("Beta",
            .size = size, .color = VV_GRAPE);
        Examples() {
            Badge("Live", .dot = true, .color = VV_SUCCESS);
            Badge("Verified", .icon = "badge-check", .color = VV_BLUE, .size = VV_LG);
            Badge("Overdue", .color = VV_DANGER, .variant = VV_FILLED);
            Badge("Square", .radius = VV_XS, .color = VV_TEAL);
            Badge("7", .color = VV_ORANGE);
            Badge("A long label that ends early", .max_width = 120);
        }
    }
    Section("Kbd") Examples() {
        Kbd("Ctrl + K");
        Kbd("Shift + Ctrl + P", .size = VV_SM);
        Kbd("Esc");
        Kbd("Ctrl + +", .size = VV_MD);
    }
    Section("Mark") Examples() {
        Label("Search results show the");
        Mark("matching words");
        Mark("in any color", .color = VV_TEAL);
        Mark("or size", .color = VV_PINK, .size = VV_XS);
    }
}

static void blocks(Vivid *ui, VividId parent) {
    Section("Blockquote") {
        Blockquote("Simplicity is prerequisite for reliability.",
            .cite = "Edsger Dijkstra", .max_width = 460);
        Blockquote("Back up the library before you upgrade.", .icon = "triangle-alert",
            .color = VV_ORANGE, .max_width = 460)
            Label("The new version changes the file format, and older versions can't read it.",
                .size = VV_SM);
    }
    Section("Code") {
        Examples() {
            Label("Run");
            Code("goose build --release");
            Label("and then");
            Code("./build/release/Gallery", .color = VV_BLUE);
        }
        Code(program, .block = true, .copy = true, .max_width = 460, .key = "program");
        Code("curl --fail --location https://example.com/a/rather/long/address/that/does/not/fit --output archive.tar.gz",
            .block = true, .wrap = true, .color = VV_VIOLET, .max_width = 460, .key = "wrapped");
    }
    Section("Icon") Examples() {
        static const char *const names[] = {"house", "search", "settings", "user", "bell", "folder",
            "file-text", "trash-2"};
        for (unsigned i = 0; i < 8; ++i) Icon(names[i], .size = 20 + (float)i * 2);
    }
}

static void view(Vivid *ui, VividId parent) {
    headings(ui, parent);
    inlines(ui, parent);
    blocks(ui, parent);
}

const Page page_text = {"Text", "type", view, NULL};
