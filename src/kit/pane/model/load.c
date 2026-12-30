#include "../pane.h"

typedef struct {
    const char *text, *wrong;
    size_t at, end;
    VividPanes made;
} Reader;

static uint32_t fail(Reader *r, const char *why) {
    if (!r->wrong) r->wrong = why;
    return 0;
}

static char peek(const Reader *r) { return r->at < r->end ? r->text[r->at] : 0; }
static bool digit(char c) { return c >= '0' && c <= '9'; }

static bool take(Reader *r, char c, const char *why) {
    if (peek(r) != c) return fail(r, why);
    r->at++;
    return true;
}

static bool number(Reader *r, uint64_t *value, const char *why) {
    const size_t start = r->at;
    *value = 0;
    for (; digit(peek(r)); r->at++) {
        const unsigned d = (unsigned)(peek(r) - '0');
        if (*value > (UINT64_MAX - d) / 10) { r->at = start; return fail(r, why); }
        *value = *value * 10 + d;
    }
    return r->at > start || fail(r, why);
}

static bool share(Reader *r, float *value) {
    const size_t start = r->at;
    double sum = 0, unit = 1;
    bool point = false;
    for (; digit(peek(r)) || (peek(r) == '.' && !point); r->at++) {
        if (peek(r) == '.') { point = true; continue; }
        if (point) sum += (peek(r) - '0') * (unit /= 10);
        else sum = fmin(sum * 10 + (peek(r) - '0'), 10);
    }
    if (sum > 0 && sum < 1) { *value = vv_split_clamp((float)sum); return true; }
    r->at = start;
    return fail(r, "Expected a share between 0 and 1");
}

static uint32_t pane(Reader *r) {
    uint64_t active, item;
    if (!number(r, &active, "Expected the number of the active tab") || !take(r, '@', "Expected '@'"))
        return 0;
    const uint32_t id = vv_cell_add(&r->made);
    if (!id) return fail(r, "Not enough memory");
    if (r->at == r->end && r->at == 3 && !active) return id;
    do {
        if (!number(r, &item, "Expected an item")) return 0;
        if (!vv_pane_insert(vv_cell_of(&r->made, id), item, SIZE_MAX)) return fail(r, "Not enough memory");
    } while (peek(r) == ',' && ++r->at);
    VvCell *c = vv_cell_of(&r->made, id);
    if (active >= c->count) return fail(r, "The active tab is out of range");
    c->active = (size_t)active;
    return id;
}

static uint32_t cell(Reader *r, unsigned depth) {
    const char kind = peek(r);
    if (kind != 'p' && kind != 'h' && kind != 'v') return fail(r, "Expected 'p', 'h' or 'v'");
    if (depth > VV_SPLIT_DEPTH) return fail(r, "Splits are too deep");
    r->at++;
    if (kind == 'p') return pane(r);
    float ratio;
    uint32_t first, second;
    if (!share(r, &ratio) || !take(r, '(', "Expected '('") || !(first = cell(r, depth + 1)) ||
            !take(r, '|', "Expected '|'") || !(second = cell(r, depth + 1)) || !take(r, ')', "Expected ')'"))
        return 0;
    const uint32_t id = vv_cell_add(&r->made);
    if (!id) return fail(r, "Not enough memory");
    VvCell *c = vv_cell_of(&r->made, id);
    c->split = true;
    c->vertical = kind == 'v';
    c->ratio = ratio;
    c->first = first;
    c->second = second;
    vv_cell_of(&r->made, first)->up = vv_cell_of(&r->made, second)->up = id;
    return id;
}

static bool blank(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

bool vivid_panes_load(VividPanes *p, const char *text, size_t bytes, char *error, size_t room) {
    if (error && room) *error = 0;
    if (!p) return false;
    size_t skip = 0;
    if (!text) bytes = 0;
    while (skip < bytes && blank(text[skip])) skip++;
    while (bytes > skip && blank(text[bytes - 1])) bytes--;
    /* New panes get names that the old ones never had, so a late event can't reach the wrong one. */
    Reader r = {.text = text ? text + skip : "", .end = bytes - skip, .made = {.names = p->names}};
    r.made.root = cell(&r, 0);
    if (!r.wrong && r.at < r.end) fail(&r, "Unexpected text after the layout");
    if (!r.wrong && vv_items_repeat(&r.made)) fail(&r, "An item is there twice");
    if (r.wrong) {
        if (error && room) snprintf(error, room, "%s at byte %zu", r.wrong, r.at + skip);
        vv_cells_free(&r.made);
        return false;
    }
    r.made.focused = vv_cell_of(&r.made, vv_pane_first(&r.made, r.made.root))->name;
    vv_cells_free(p);
    *p = r.made;
    return true;
}
