typedef struct {
    VividMarkdownView reader;
    VividMarkdownEditor writer;
    bool reads;
    unsigned changes, submits, links, pictures;
    double value;
    char text[4096];
} State;
enum { MARK = 1 };

static VividId picture(Vivid *ui, VividId parent, const char *url, const char *words, void *context) {
    State *s = context;
    s->pictures++;
    if (strcmp(url, "map.png")) return VV_NONE;
    return VV_NODE(ui, parent, .role = VV_IMAGE, .label = words, .id = vivid_key("picture"),
        .width = 40, .height = 30);
}

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Scroll(.key = "page", .keep_scroll = true, .width = VV_FILL, .height = VV_FILL, .padding = 10,
            .gap = 10, .align = VV_STRETCH) {
        if (s->reads) vivid_markdownview(ui, parent, s->reader);
        else vivid_markdowneditor(ui, parent, s->writer);
        PushButton("Next", .key = "next", .action = 2);
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.action != MARK) return false;
    if (e.kind == VV_CHANGE) s->changes++;
    else if (e.kind == VV_SUBMIT) s->submits++;
    else if (e.kind == VV_URL) s->links++;
    else return false;
    s->value = e.value;
    snprintf(s->text, sizeof(s->text), "%s", e.text);
    return true;
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 600, 500, 1, now += 0.016); }

static void key(Vivid *ui, int code, unsigned modifiers) {
    vivid_keyboard(ui, (VividKeyboardKey)code, modifiers);
    frame(ui);
}

static void type(Vivid *ui, const char *text) {
    for (; *text; ++text) { vivid_text(ui, (char[]){*text, 0}); frame(ui); }
}

static void press(Vivid *ui, float x, float y, int button, unsigned modifiers) {
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = x, .y = y, .button = (VividButton)button,
        .clicks = 1, .modifiers = modifiers});
    frame(ui);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = x, .y = y, .button = (VividButton)button,
        .clicks = 1, .modifiers = modifiers});
    frame(ui);
}

static bool tap(Vivid *ui, VividKey id) {
    VividRect r;
    if (!vivid_rect(ui, id, &r)) return false;
    press(ui, r.x + r.w / 2, r.y + r.h / 2, VV_PRIMARY, 0);
    return true;
}

static Vivid *open(State *s) {
    Vivid *ui = vivid_create(&(VividApp){.title = "Markdown", .width = 600, .height = 500,
        .view = view, .update = update}, s);
    frame(ui);
    frame(ui);
    return ui;
}

static Vivid *open_reader(State *s, VividMarkdownView p) {
    p.key = "read";
    s->reader = p;
    s->reads = true;
    return open(s);
}

static bool tree_has(Vivid *ui, const char *text) {
    FILE *file = tmpfile();
    if (!file || !vivid_tree(ui, file)) return false;
    const long size = ftell(file);
    char *tree = calloc((size_t)size + 1, 1);
    rewind(file);
    const bool found = fread(tree, 1, (size_t)size, file) == (size_t)size && strstr(tree, text);
    free(tree);
    fclose(file);
    return found;
}

static VividKey part(const char *kind, const char *text, const char *block) {
    return vivid_indexkey(vivid_subkey(vivid_key("read"), kind), (unsigned)(strstr(text, block) - text));
}
