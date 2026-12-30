#include <vivid/kit/code.h>

#include "../../src/kit/code/highlight.h"
#include "../../src/kit/code/lines.h"
#include "../../src/kit/code/states.h"
#include "../../src/kit/code/store.h"

#define NEED(condition) \
    do { if (!(condition)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); abort(); } } while (0)

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static VividEditor *shown;
static VividLanguage tongue;
static double now;

static Vivid *ui;
static void finish(void) { vivid_destroy(ui); }

static void view(Vivid *ui, const void *state) {
    (void)state;
    vivid_codeeditor(ui, VV_ROOT, (VividCodeEditor){.editor = shown, .key = "code", .language = tongue,
        .wrap = tongue & 1, .height = 200});
}

static void frame(Vivid *ui) { vivid_frame(ui, 400, 300, 1, now += 0.016); }

static void tokens(VividLanguage language, const char *text, size_t bytes) {
    unsigned count = 0;
    VvToken *all = vv_code_scan(language, text, bytes, &count);
    uint32_t last = 0;
    for (unsigned i = 0; i < count; ++i) {
        NEED(all[i].start >= last && all[i].end > all[i].start && all[i].end <= bytes &&
            all[i].kind < VV_TOKENS);
        NEED(!memchr(text + all[i].start, '\n', all[i].end - all[i].start));
        last = all[i].end;
    }
    free(all);
}

static void follow(VvStates *kept, const VividEditor *e, VividLanguage language) {
    while (vv_states_run(kept, e, language, 256)) {}
    VvStates fresh = {0};
    vv_states_run(&fresh, e, language, SIZE_MAX);
    NEED(fresh.lines == vivid_editor_lines(e) && kept->lines == fresh.lines);
    for (size_t i = 0; language != VV_LANGUAGE_NONE && i < fresh.lines; ++i) {
        const VvScan a = vv_states_at(kept, i), b = vv_states_at(&fresh, i);
        NEED(vv_same_scan(&a, &b));
    }
    vv_states_free(&fresh);
}

static void edit(VividEditor *e, VividLanguage language, unsigned kind, unsigned at) {
    static const char *const pieces[] = {"\"", "/*", "*/", "\n", "`", "'''", "```\n", "{", "}", "#", "<<A\n", "|\n  ", "\\", "\xe6\x97\xa5", "r#\"", "---\n"};
    const size_t bytes = vivid_editor_length(e), from = bytes ? at * 2654435761u % (bytes + 1) : 0,
        to = from + kind % 9 < bytes ? from + kind % 9 : bytes;
    vivid_editor_select(e, from, kind & 16 ? to : from);
    switch (kind % 12) {
        case 0: vivid_code_comment(e, language); break;
        case 1: vivid_code_indent(e, kind % 5, kind & 64); break;
        case 2: vivid_code_outdent(e, kind % 5); break;
        case 3: vivid_code_move(e, kind & 32); break;
        case 4: vivid_code_duplicate(e, kind & 32); break;
        case 5: vivid_code_delete(e); break;
        case 6: vivid_editor_undo(e); break;
        case 7: vivid_editor_redo(e); break;
        default: vivid_editor_replace(e, from, to, pieces[at % (sizeof(pieces) / sizeof(*pieces))]); break;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2) return 0;
    const VividLanguage language = (VividLanguage)(data[0] % VV_LANGUAGES);
    const unsigned edits = data[1];
    data += 2;
    size -= 2;
    tokens(language, (const char *)data, size);
    char *text = malloc(size + 1);
    if (!text) return 0;
    memcpy(text, data, size);
    text[size] = 0;
    VividEditor *e = vivid_editor((VividEditorOptions){.multiline = true});
    VvStates kept = {0};
    vivid_editor_set(e, text);
    follow(&kept, e, language);
    for (unsigned i = 0; i < edits % 8 && i < size; ++i) {
        edit(e, language, data[i], data[size - 1 - i]);
        follow(&kept, e, language);
    }
    vv_states_free(&kept);
    VividCodeLines *a = vivid_code_lines(), *b = vivid_code_lines();
    const size_t cut = size ? edits % size : 0;
    NEED(a && b && vivid_code_lines_set(a, language, text, size) &&
        vivid_code_lines_set(a, language, text + cut, size - cut));
    NEED(vivid_code_lines_set(a, language, text, size) && vivid_code_lines_set(b, language, text, size) &&
        a->count == b->count);
    for (size_t i = 0; i < a->count; ++i)
        NEED(a->lines[i].start == b->lines[i].start && vv_same_scan(&a->lines[i].state, &b->lines[i].state));
    vivid_code_lines_free(a);
    vivid_code_lines_free(b);
    /* Drawing is slow, so only some of the texts go through it. */
    if (edits >= 192) {
        if (!ui) { ui = vivid_create(&(VividApp){.title = "Fuzz", .view = view}, NULL); atexit(finish); }
        shown = e;
        tongue = language;
        frame(ui);
        vivid_focus(ui, "code");
        static const int keys[] = {VV_ENTER, VV_TAB, VV_BACKSPACE, VV_DOWN, VV_UP, VV_END, VV_HOME, VV_RIGHT};
        for (size_t i = 0; i < 4 && i < size; ++i) {
            if (data[i] & 8) vivid_text(ui, (char[]){"([{\"'`)}"[data[i] & 7], 0});
            else vivid_keyboard(ui, (VividKeyboardKey)keys[data[i] & 7], data[i] & 16 ? VV_SHIFT : 0);
            frame(ui);
        }
        shown = NULL;
        frame(ui);
    }
    vivid_editor_free(e);
    free(text);
    return 0;
}
