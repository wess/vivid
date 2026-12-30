#include "highlight.h"
#include "../markdown/line.h"
#include "store.h"

_Static_assert(sizeof(VividCodeState) == sizeof(VvScan), "A state holds a scan");

VvScan vv_scan_open(const VividCodeState *state) {
    VvScan scan = {0};
    if (state) memcpy(&scan, state, sizeof(scan));
    const bool good = scan.code.mode <= VV_IN_DIRECTIVE && scan.mark.language < VV_LANGUAGES &&
        scan.mark.quotes <= VV_QUOTES;
    return good ? scan : (VvScan){0};
}

void vv_scan_close(VividCodeState *state, const VvScan *scan) {
    if (state) memcpy(state, scan, sizeof(*state));
}

static VividLanguage known(VividLanguage language) {
    return (unsigned)language < VV_LANGUAGES ? language : VV_LANGUAGE_NONE;
}

size_t vivid_code_scan(VividLanguage language, const char *line, size_t bytes, VividCodeState *state,
                       VividCodeToken *tokens, size_t capacity) {
    if (!line || known(language) == VV_LANGUAGE_NONE) return 0;
    VvScan scan = vv_scan_open(state);
    VvSource source = {.text = line, .bytes = bytes, .tokens = tokens,
        .room = !tokens ? 0 : capacity < VV_LONG_LINE ? (unsigned)capacity : VV_LONG_LINE};
    vv_scan_line(language, &source, &scan);
    vv_scan_close(state, &scan);
    return source.count;
}

const VividSpan *vivid_code_spans(Vivid *ui, VividLanguage language, const char *text,
                                  size_t bytes, size_t *count) {
    return vv_code_spans(ui, known(language), text, bytes, count);
}

VividCodeLines *vivid_code_lines(void) {
    VividCodeLines *l = calloc(1, sizeof(*l));
    if (l) l->lines = calloc(1, sizeof(*l->lines));
    if (!l || !l->lines) { free(l); return NULL; }
    l->count = 1;
    return l;
}

void vivid_code_lines_free(VividCodeLines *l) {
    if (!l) return;
    free(l->text);
    free(l->lines);
    free(l);
}

static size_t newlines(const char *text, size_t bytes) {
    size_t count = 0;
    for (const char *at = text, *end = text + bytes; bytes && (at = memchr(at, '\n', (size_t)(end - at)));
            ++at) {
        count++;
        if (at + 1 == end) break;
    }
    return count;
}

static size_t line_end(const VividCodeLines *l, size_t line) {
    return line + 1 < l->count ? l->lines[line + 1].start - 1 : l->bytes;
}

static void compare(const VividCodeLines *a, const VividCodeLines *b, size_t *start, size_t *end) {
    const size_t least = a->bytes < b->bytes ? a->bytes : b->bytes;
    *start = *end = 0;
    while (*start < least && a->text[*start] == b->text[*start]) ++*start;
    while (*end < least - *start && a->text[a->bytes - 1 - *end] == b->text[b->bytes - 1 - *end]) ++*end;
}

static void scan(VividCodeLines *l, size_t line, size_t settled) {
    for (; line < l->count; ++line) {
        const size_t start = l->lines[line].start;
        VvSource source = {.text = l->text + start, .bytes = line_end(l, line) - start};
        VvScan state = l->lines[line].state;
        vv_scan_line(l->language, &source, &state);
        l->scanned++;
        if (line + 1 == l->count || (line + 1 >= settled && vv_same_scan(&l->lines[line + 1].state, &state)))
            return;
        l->lines[line + 1].state = state;
    }
}

bool vivid_code_lines_set(VividCodeLines *l, VividLanguage language, const char *text, size_t bytes) {
    if (!l || bytes > VV_STORE_MOST || (bytes && !text)) return false;
    language = known(language);
    if (language == l->language && bytes == l->bytes && (!bytes || !memcmp(text, l->text, bytes))) {
        l->scanned = 0;
        return true;
    }
    VividCodeLines next = {.language = language, .bytes = bytes, .count = newlines(text, bytes) + 1};
    next.text = malloc(bytes + 1);
    next.lines = calloc(next.count, sizeof(*next.lines));
    if (!next.text || !next.lines) { free(next.text); free(next.lines); return false; }
    if (bytes) memcpy(next.text, text, bytes);
    next.text[bytes] = 0;
    for (size_t i = 1, at = 0; i < next.count; ++i)
        next.lines[i].start = at = (size_t)((const char *)memchr(next.text + at, '\n', bytes - at) -
            next.text) + 1;
    size_t same = 0, tail = 0, from = 0, settled = next.count;
    if (language == l->language) {
        compare(l, &next, &same, &tail);
        from = newlines(next.text, same);
        for (size_t i = 0; i <= from; ++i) next.lines[i].state = l->lines[i].state;
        const size_t after = newlines(next.text + bytes - tail, tail);
        for (size_t i = 1; i <= after; ++i) next.lines[next.count - i].state = l->lines[l->count - i].state;
        settled = next.count - after;
    }
    if (language != VV_LANGUAGE_NONE) scan(&next, from, settled);
    free(l->text);
    free(l->lines);
    *l = next;
    return true;
}

size_t vivid_code_lines_count(const VividCodeLines *l) { return l ? l->count : 0; }

const char *vivid_code_lines_at(const VividCodeLines *l, size_t line, size_t *bytes) {
    if (bytes) *bytes = 0;
    if (!l || line >= l->count) return NULL;
    const size_t start = l->lines[line].start;
    size_t end = line_end(l, line);
    if (end > start && l->text[end - 1] == '\r') end--;
    if (bytes) *bytes = end - start;
    return l->text ? l->text + start : "";
}

VividCodeState vivid_code_lines_state(const VividCodeLines *l, size_t line) {
    VividCodeState state = {{0}};
    if (l && line < l->count) vv_scan_close(&state, &l->lines[line].state);
    return state;
}

size_t vivid_code_lines_tokens(const VividCodeLines *l, size_t line,
                               VividCodeToken *tokens, size_t capacity) {
    size_t bytes;
    const char *text = vivid_code_lines_at(l, line, &bytes);
    VividCodeState state = vivid_code_lines_state(l, line);
    if (!text) return 0;
    return vivid_code_scan(l->language, text, bytes, &state, tokens, capacity);
}

const VividSpan *vivid_code_lines_spans(Vivid *ui, const VividCodeLines *l, size_t line, size_t *count) {
    enum { USUAL = 256 };
    VividCodeToken few[USUAL], *tokens = few;
    size_t bytes, used = vivid_code_lines_tokens(l, line, few, USUAL);
    const char *text = vivid_code_lines_at(l, line, &bytes);
    *count = 0;
    if (!text || !used) return NULL;
    if (used == USUAL && bytes > USUAL) {
        const size_t room = bytes < VV_LONG_LINE ? bytes : VV_LONG_LINE;
        if (!(tokens = vv_alloc(&ui->arena, room * sizeof(*tokens)))) return NULL;
        used = vivid_code_lines_tokens(l, line, tokens, room);
    }
    return vv_code_part(ui, (VvTokens){tokens, (unsigned)used}, 0, bytes, NULL, count);
}
