#include "states.h"

void vv_states_free(VvStates *s) {
    free(s->states);
    *s = (VvStates){0};
}

static bool reserve(VvStates *s, size_t count) {
    return vv_reserve((void **)&s->states, &s->capacity, count, sizeof(*s->states), 1u << 27);
}

static void restart(VvStates *s, const VividEditor *e, VividLanguage language) {
    s->source = e->id;
    s->language = language;
    s->lines = (unsigned)e->lines;
    s->from = s->to = s->filled = s->changed = 0;
    s->changed_end = s->lines;
    if (!reserve(s, 1)) return;
    s->states[0] = (VvScan){0};
    s->filled = 1;
}

static bool shift(VvStates *s, const VvChange *c) {
    const size_t next = c->line + c->removed + 1, lines = s->lines - c->removed + c->added;
    if (next > s->lines) return false;
    if (next < s->filled) {
        if (!reserve(s, s->filled - c->removed + c->added)) return false;
        memmove(s->states + c->line + 1 + c->added, s->states + next,
            (s->filled - next) * sizeof(*s->states));
        for (size_t i = 0; i < c->added; ++i) s->states[c->line + 1 + i] = s->states[c->line];
        s->filled = (unsigned)(s->filled - c->removed + c->added);
    } else if (s->filled > c->line + 1) s->filled = (unsigned)c->line + 1;
    const size_t end = c->line + c->added + 1;
    size_t to = s->to > c->line + c->removed ? s->to - c->removed + c->added : end;
    if (to < end) to = end;
    s->to = (unsigned)to;
    if (c->line < s->from) s->from = (unsigned)c->line;
    if (s->changed < s->changed_end) {
        if (c->line < s->changed) s->changed = (unsigned)c->line;
        s->changed_end += (unsigned)c->added;
    }
    s->lines = (unsigned)lines;
    return true;
}

static void follow(VvStates *s, const VividEditor *e, VividLanguage language) {
    bool lost = s->source != e->id || s->language != language || !s->filled || s->revision > e->revision ||
                e->revision - s->revision > VV_CHANGES;
    for (uint64_t r = s->revision + 1; !lost && r <= e->revision; ++r) {
        const VvChange *c = &e->changes[r % VV_CHANGES];
        lost = c->revision != r || !shift(s, c);
    }
    if (lost || s->lines != e->lines) restart(s, e, language);
    s->revision = e->revision;
}

static void changed(VvStates *s, unsigned line) {
    const bool some = s->changed < s->changed_end;
    if (!some || line < s->changed) s->changed = line;
    if (!some || line >= s->changed_end) s->changed_end = line + 1;
}

bool vv_states_run(VvStates *s, const VividEditor *e, VividLanguage language, size_t budget) {
    follow(s, e, language);
    if (!s->filled || language == VV_LANGUAGE_NONE) { s->from = s->lines; return false; }
    for (size_t spent = 0; s->from < s->lines && spent < budget;) {
        const size_t line = s->from, start = vivid_editor_line_start(e, line);
        VvSource source = {.text = e->text + start, .bytes = vivid_editor_line_end(e, line) - start};
        VvScan state = s->states[line];
        vv_scan_line(language, &source, &state);
        spent += source.bytes + 64;
        s->from++;
        if (s->from >= s->lines) break;
        if (s->from >= s->to && s->from < s->filled && vv_same_scan(&s->states[s->from], &state)) {
            s->from = s->filled < s->lines ? s->filled - 1 : s->lines;
            continue;
        }
        if (s->from >= s->filled) {
            if (!reserve(s, (size_t)s->from + 1)) { s->from = s->lines; return false; }
            s->filled = s->from + 1;
            changed(s, s->from);
        } else if (!vv_same_scan(&s->states[s->from], &state)) changed(s, s->from);
        s->states[s->from] = state;
    }
    if (s->from < s->lines && s->to <= s->from) s->to = s->from + 1;
    if (s->from >= s->lines) s->to = 0;
    return s->from < s->lines;
}

VvScan vv_states_at(const VvStates *s, size_t line) {
    return !s->filled ? (VvScan){0} : s->states[line < s->filled ? line : s->filled - 1];
}
