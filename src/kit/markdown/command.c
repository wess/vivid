#include "writer.h"

static size_t run_before(const VividEditor *e, size_t at, size_t start, char c) {
    size_t n = 0;
    while (at - n > start && e->text[at - n - 1] == c) n++;
    return n;
}

static size_t run_after(const VividEditor *e, size_t at, size_t end, char c) {
    size_t n = 0;
    while (at + n < end && e->text[at + n] == c) n++;
    return n;
}

static bool marked(size_t before, size_t after, size_t size) {
    const size_t both = before < after ? before : after;
    return size == 1 ? both % 2 == 1 : both >= size;
}

static bool part_of_word(char c) { return vv_letter(c) || vv_digit(c); }

bool vivid_markdown_mark(VividEditor *e, const char *mark) {
    const size_t size = mark ? strlen(mark) : 0;
    if (!e || !size || size > 8 || vv_locked(e) || e->marking) return false;
    const VividRange was = e->selection;
    size_t low = vv_low(was), high = vv_high(was);
    const size_t line = vivid_editor_line_at(e, low), start = vivid_editor_line_start(e, line),
        end = vivid_editor_line_end(e, line);
    if (high > end) return false;
    if (low == high) {
        while (low > start && part_of_word(e->text[low - 1])) low--;
        while (high < end && part_of_word(e->text[high])) high++;
    }
    const char c = *mark;
    size_t in = run_after(e, low, high, c), out = run_before(e, high, low, c);
    if (in + out < high - low) { low += in; high -= out; }
    in = run_before(e, low, start, c);
    out = run_after(e, high, end, c);
    char text[32];
    if (low == high && !marked(in, out, size)) {
        snprintf(text, sizeof(text), "%s%s", mark, mark);
        return vv_lines_splice(e, low, high, text, size * 2, (VividRange){low + size, low + size});
    }
    const bool on = marked(in, out, size);
    const size_t from = on ? low - size : low, to = on ? high + size : high, words = high - low;
    char *made = malloc(words + size * 2 + 1);
    if (!made) return false;
    const size_t around = on ? 0 : size;
    memcpy(made, mark, around);
    memcpy(made + around, e->text + low, words);
    memcpy(made + around + words, mark, around);
    made[words + around * 2] = 0;
    const size_t first = from + around;
    VividRange then = {was.anchor < low ? first : was.anchor > high ? first + words : was.anchor - low +
        first, was.head < low ? first : was.head > high ? first + words : was.head - low + first};
    const bool ok = vv_lines_splice(e, from, to, made, words + around * 2, then);
    free(made);
    return ok;
}

bool vivid_markdown_link(VividEditor *e) {
    if (!e || vv_locked(e) || e->marking) return false;
    const size_t low = vv_low(e->selection), high = vv_high(e->selection), words = high - low;
    if (high > vivid_editor_line_end(e, vivid_editor_line_at(e, low))) return false;
    char *made = malloc(words + 5);
    if (!made) return false;
    made[0] = '[';
    memcpy(made + 1, e->text + low, words);
    memcpy(made + 1 + words, "]()", 4);
    const size_t caret = low + 1 + (words ? words + 2 : 0);
    const bool ok = vv_lines_splice(e, low, high, made, words + 4, (VividRange){caret, caret});
    free(made);
    return ok;
}

bool vivid_markdown_task(VividEditor *e, size_t line) {
    if (!e || line >= e->lines) return false;
    const size_t start = vivid_editor_line_start(e, line);
    VvMarkScan scan = {.before = 1};
    const VvMarkLine l = vv_mark_line(e->text + start, vivid_editor_line_end(e, line) - start, &scan);
    return l.task && vv_lines_splice(e, start + l.box + 1, start + l.box + 2,
        l.checked ? " " : "x", 1, e->selection);
}
