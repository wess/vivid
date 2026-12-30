#include "../../src/kit/markdown/row.h"
#include "../../src/kit/markdown/writer.h"

#define NEED(condition) \
    do { if (!(condition)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); abort(); } } while (0)

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static VividEditor *written;
static const char *read;
static double now;

static bool taken(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    (void)e;
    (void)context;
    return true;
}

static Vivid *ui;
static void finish(void) { vivid_destroy(ui); }

static void view(Vivid *ui, const void *state) {
    (void)state;
    if (read) vivid_markdownview(ui, VV_ROOT, (VividMarkdownView){.text = read, .key = "read", .on = taken});
    else if (written)
        vivid_markdowneditor(ui, VV_ROOT, (VividMarkdownEditor){.editor = written,
            .key = "write", .on = NULL});
}

static void frame(Vivid *ui) { vivid_frame(ui, 400, 300, 1, now += 0.016); }

static void check_line(const VvInline *in, const char *text, size_t bytes) {
    uint32_t end = 0;
    VvArena arena = {0};
    for (unsigned i = 0; i < in->run_count; ++i) {
        NEED(in->runs[i].start == end && in->runs[i].end > end && in->runs[i].link <= in->link_count);
        end = in->runs[i].end;
    }
    NEED(end == bytes);
    uint32_t last = 0;
    for (unsigned i = 0; i < in->link_count; ++i) {
        const VvLink *l = &in->links[i];
        NEED(l->start >= last && l->end > l->start && l->end <= bytes);
        NEED(l->words >= l->start && l->words <= l->words_end && l->words_end <= l->end);
        NEED(l->target >= l->start && l->target <= l->target_end && l->target_end <= l->end);
        NEED(vv_mark_target(&arena, text, l));
        last = l->end;
    }
    vv_arena_free(&arena);
}

static void check_row(const char *text, size_t bytes, VividCodeState *state, bool marks) {
    const VividCodeState before = *state;
    VvScan scan = vv_scan_open(state);
    VvArena arena = {0};
    const VvMarkLine is = vv_mark_line(text, bytes, &scan.mark);
    VividMarkdownRow row;
    NEED(vv_mark_show(&arena, text, (uint32_t)bytes, &is, marks, &row) && row.bytes <= bytes &&
        row.source_bytes == bytes);
    uint32_t shown = 0, source = 0;
    for (unsigned i = 0; i < row.part_count; ++i) {
        const VividMarkdownPart *p = &row.parts[i];
        NEED(p->shown == shown && p->source >= source && p->source_bytes == p->shown_bytes &&
            p->shown_bytes && p->source + p->source_bytes <= bytes);
        NEED(!memcmp(row.text + p->shown, text + p->source, p->shown_bytes));
        shown += p->shown_bytes;
        source = p->source + p->source_bytes;
    }
    NEED(shown == row.bytes);
    shown = 0;
    for (unsigned i = 0; i < row.run_count; ++i) {
        NEED(row.runs[i].start == shown && row.runs[i].end > shown && row.runs[i].link <= row.link_count);
        shown = row.runs[i].end;
    }
    NEED(shown == row.bytes);
    for (unsigned i = 0; i < row.link_count; ++i)
        NEED(row.links[i].end <= bytes && vv_mark_target(&arena, text, &row.links[i]));
    for (size_t at = 0; at < row.bytes; ++at)
        NEED(vivid_markdown_shown(&row, vivid_markdown_source(&row, at)) == at);
    NEED(vivid_markdown_source(&row, row.bytes) == bytes);
    vv_arena_free(&arena);
    VividCodeState other = before;
    vivid_markdown_line(text, bytes, state);
    vivid_code_scan(VV_LANGUAGE_MARKDOWN, text, bytes, &other, NULL, 0);
    NEED(!memcmp(state, &other, sizeof(other)));
}

static void check_rows(const char *text, size_t bytes, bool marks) {
    VividCodeState state = {{0}};
    for (size_t at = 0; at <= bytes;) {
        const char *next = memchr(text + at, '\n', bytes - at);
        const size_t end = next ? (size_t)(next - text) : bytes;
        check_row(text + at, end - at, &state, marks);
        at = end + 1;
    }
}

static void check_prose(const VvProse *p) { if (p->bytes) check_line(&p->line, p->text, p->bytes); }

static void check_doc(const VvMarkDoc *d) {
    for (unsigned i = 0; i < d->count; ++i) {
        const VvBlock *b = &d->blocks[i];
        NEED(b->depth <= VV_NEST && b->shared <= b->depth && b->start <= d->bytes &&
            (!b->task || b->box < d->bytes));
        NEED(!b->task || strchr(" xX", d->source[b->box]));
        if (b->kind == VV_BLOCK_TABLE)
            for (unsigned c = 0; c < b->rows * b->columns; ++c) check_prose(&b->cells[c]);
        else if (b->kind != VV_BLOCK_CODE) check_prose(&b->prose);
    }
}

static bool same_prose(const VvProse *a, const VvProse *b) {
    return a->bytes == b->bytes && a->line.run_count == b->line.run_count &&
        (!a->bytes || !memcmp(a->text, b->text, a->bytes));
}

static void check_same(const VvMarkDoc *a, const VvMarkDoc *b) {
    NEED(a->count == b->count && a->cells == b->cells);
    for (unsigned i = 0; i < a->count; ++i) {
        const VvBlock *x = &a->blocks[i], *y = &b->blocks[i];
        NEED(x->kind == y->kind && x->level == y->level && x->language == y->language &&
            x->depth == y->depth && x->shared == y->shared);
        NEED(x->spaced == y->spaced && x->task == y->task && x->start == y->start && x->box == y->box &&
            x->rows == y->rows && x->columns == y->columns);
        NEED(same_prose(&x->prose, &y->prose));
        for (unsigned c = 0; x->kind == VV_BLOCK_TABLE && c < x->rows * x->columns; ++c)
            NEED(same_prose(&x->cells[c], &y->cells[c]));
    }
}

static void pieces(const char *text, size_t bytes, bool breaks, size_t step) {
    VvMarkDoc part = {0}, whole = {0};
    for (size_t n = 0; n < bytes; n += step) vv_mark_doc(&part, text, n, breaks);
    vv_mark_doc(&part, text, bytes, breaks);
    vv_mark_doc(&whole, text, bytes, breaks);
    check_doc(&whole);
    check_same(&part, &whole);
    char *less = malloc(bytes + 1);
    if (less) {
        const size_t cut = bytes / 3, rest = bytes - cut * 2;
        memcpy(less, text, cut);
        memcpy(less + cut, text + bytes - rest, rest);
        less[cut + rest] = 0;
        VvMarkDoc fresh = {0};
        vv_mark_doc(&part, less, cut + rest, breaks);
        vv_mark_doc(&fresh, less, cut + rest, breaks);
        check_same(&part, &fresh);
        vv_mark_doc_free(&fresh);
        free(less);
    }
    vv_mark_doc_free(&part);
    vv_mark_doc_free(&whole);
}

static Vivid *window(void) {
    if (!ui) { ui = vivid_create(&(VividApp){.title = "Fuzz", .view = view}, NULL); atexit(finish); }
    return ui;
}

static void write(const char *text, const uint8_t *data, size_t size) {
    static const int keys[] = {VV_ENTER, VV_TAB, VV_BACKSPACE, VV_DOWN, VV_UP, VV_LEFT, VV_RIGHT, VV_END,
        VV_HOME, VV_DELETE, 'b', 'i', 'e', 'k', 'z', VV_ENTER};
    Vivid *ui = window();
    written = vivid_editor((VividEditorOptions){.multiline = true});
    vivid_editor_set(written, text);
    char *before = strdup(vivid_editor_text(written));
    vivid_editor_select(written, size ? data[0] % (size + 1) : 0, size ? data[size - 1] % (size + 1) : 0);
    frame(ui);
    vivid_focus(ui, "write");
    for (size_t i = 0; i < 6 && i < size; ++i) {
        const unsigned key = data[i] & 15, shift = data[i] & 16 ? VV_SHIFT : 0;
        if (data[i] & 128) {
            vivid_pointer(ui, 20 + (float)key * 8, (float)(data[i] & 127) * 2, 1);
            vivid_pointer(ui, 20 + (float)key * 8, (float)(data[i] & 127) * 2, 0);
        }
        else vivid_keyboard(ui, (VividKeyboardKey)keys[key], shift | (key >= 10 ? VV_COMMAND : 0));
        frame(ui);
        const VividRange r = vivid_editor_selection(written);
        NEED(r.anchor <= vivid_editor_length(written) && r.head <= vivid_editor_length(written));
    }
    while (vivid_editor_undo(written)) {}
    NEED(before && !strcmp(vivid_editor_text(written), before));
    free(before);
    VividEditor *done = written;
    written = NULL;
    frame(ui);
    vivid_editor_free(done);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!size) return 0;
    const unsigned way = *data++;
    size--;
    VvArena arena = {0};
    const VvInline in = vv_mark_inline(&arena, (const char *)data, size);
    check_line(&in, (const char *)data, size);
    vv_arena_free(&arena);
    char *text = malloc(size + 1);
    if (!text) return 0;
    memcpy(text, data, size);
    text[size] = 0;
    check_rows(text, size, way & 2);
    pieces(text, size, way & 1, 1 + way % 32 + size / 32);
    /* Drawing is slow, so only some of the texts go through it. */
    if ((way & 0xe0) == 0xe0) write(text, data, size);
    else if ((way & 0xe0) == 0xc0) {
        read = text;
        frame(window());
        frame(window());
        read = NULL;
        frame(window());
    }
    free(text);
    return 0;
}
