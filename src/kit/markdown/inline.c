#include "inline.h"

enum { TICKS = 64 };

static void hide(VvPass *p, uint32_t start, uint32_t end) {
    for (; start < end; ++start) p->marks[start] |= VV_HIDDEN | VV_TAKEN;
}

static uint32_t ticks(const VvPass *p, uint32_t *starts) {
    uint32_t n = 0;
    for (uint32_t at = 0; at < p->bytes;) {
        const char *next = memchr(p->text + at, '`', p->bytes - at);
        if (!next) break;
        at = (uint32_t)(next - p->text);
        if (starts) starts[n] = at;
        n++;
        while (at < p->bytes && p->text[at] == '`') at++;
    }
    return n;
}

static uint32_t length(const VvPass *p, uint32_t at) {
    uint32_t end = at;
    while (end < p->bytes && p->text[end] == '`') end++;
    return end - at;
}

static uint32_t code(VvPass *p, uint32_t start, uint32_t close, uint32_t n) {
    uint32_t from = start + n, to = close;
    bool blank = true;
    for (uint32_t i = from; i < to && blank; ++i) blank = vv_mark_space(p->text[i]);
    if (!blank && to - from > 2 && vv_mark_space(p->text[from]) && vv_mark_space(p->text[to - 1])) {
        from++;
        to--;
    }
    memset(p->marks + start, VV_TAKEN, close + n - start);
    hide(p, start, from);
    hide(p, to, close + n);
    p->marks[start] |= VV_CODE_ON;
    p->marks[close + n - 1] |= VV_CODE_ON | VV_STYLE_OFF;
    return close + n;
}

static uint32_t line_break(VvPass *p, uint32_t at) {
    uint32_t i = at + 1;
    if (p->bytes - at < 4 || (p->text[i] | 32) != 'b' || (p->text[i + 1] | 32) != 'r') return at + 1;
    for (i += 2; i < p->bytes && p->text[i] == ' ';) i++;
    if (i < p->bytes && p->text[i] == '/') i++;
    if (i >= p->bytes || p->text[i] != '>') return at + 1;
    memset(p->marks + at, VV_TAKEN | VV_BREAKS, i + 1 - at);
    return i + 1;
}

static bool literals(VvPass *p) {
    const uint32_t count = ticks(p, NULL);
    uint32_t *starts = NULL, *next = NULL, last[TICKS + 1] = {0}, run = 0;
    if (count) {
        starts = vv_alloc(p->arena, (size_t)count * 2 * sizeof(*starts));
        if (!starts) return false;
        next = starts + count;
        ticks(p, starts);
    }
    for (uint32_t i = count; i--;) {
        const uint32_t n = length(p, starts[i]);
        next[i] = n <= TICKS ? last[n] : 0;
        if (n <= TICKS) last[n] = i + 1;
    }
    for (uint32_t at = 0; at < p->bytes;) {
        const char c = p->text[at];
        if (c == '\\' && at + 1 < p->bytes && vv_mark_sign(p->text[at + 1])) {
            hide(p, at, at + 1);
            p->marks[at + 1] |= VV_TAKEN;
            at += 2;
        } else if (c == '`') {
            while (run < count && starts[run] < at) run++;
            const uint32_t n = length(p, at);
            at = run < count && starts[run] == at &&
                next[run] ? code(p, at, starts[next[run] - 1], n) : at + n;
        } else if (c == '<') at = line_break(p, at);
        else at++;
    }
    return true;
}

typedef struct { VvRun *runs; unsigned count; } Runs;
static void add(Runs *out, uint32_t at, uint8_t flags, uint32_t link) {
    VvRun *last = out->runs && out->count ? &out->runs[out->count - 1] : NULL;
    if (last) last->end = at;
    if (out->runs) out->runs[out->count] = (VvRun){at, at, link, flags};
    out->count++;
}

static unsigned sweep(const VvPass *p, VvRun *runs) {
    static const uint8_t styles[] = {0, VV_IS_BOLD, VV_IS_ITALIC, VV_IS_STRIKE,
        VV_IS_MARKED, VV_IS_CODE, 0, 0};
    uint32_t open[VV_STYLE + 1] = {0}, link = 0, linked = 0;
    Runs out = {runs, 0};
    uint8_t style = 0, now = 0;
    for (uint32_t at = 0; at < p->bytes; ++at) {
        const uint8_t mark = p->marks[at], kind = mark & VV_STYLE;
        if (kind && !(mark & VV_STYLE_OFF) && !open[kind]++) style |= styles[kind];
        while (link < p->link_count && p->links[link].end <= at) link++;
        const VvLink *l = link < p->link_count && p->links[link].start <= at ? &p->links[link] : NULL;
        uint8_t flags = style | (mark & VV_HIDDEN ? VV_IS_SYNTAX : 0) | (mark & VV_BREAKS ? VV_IS_BREAK : 0);
        if (l && at >= l->words && at < l->words_end) flags |= VV_IS_LINK;
        const uint32_t to = l ? link + 1 : 0;
        if (!out.count || flags != now || to != linked || (mark & VV_BREAKS && p->text[at] == '<'))
            add(&out, at, flags, to);
        now = flags;
        linked = to;
        if (kind && mark & VV_STYLE_OFF && open[kind] && !--open[kind]) style &= (uint8_t)~styles[kind];
    }
    if (runs && out.count) runs[out.count - 1].end = p->bytes;
    return out.count;
}

static bool is_plain(const char *text, size_t bytes) {
    for (size_t i = 0; i < bytes; ++i) {
        switch (text[i]) {
            case '\\': case '`': case '*': case '_': case '~': case '=': case '[': case '<': case ':': case 'w': return false;
            default: break;
        }
    }
    return true;
}

VvInline vv_mark_inline(VvArena *arena, const char *text, size_t bytes) {
    static const VvRun none = {0};
    if (!bytes) return (VvInline){.runs = &none};
    VvRun *plain = vv_alloc(arena, sizeof(*plain));
    if (!plain) return (VvInline){.runs = &none};
    *plain = (VvRun){.end = bytes < UINT32_MAX ? (uint32_t)bytes : UINT32_MAX};
    const VvInline whole = {.runs = plain, .run_count = 1};
    if (bytes > VV_INLINE_MOST || is_plain(text, bytes)) return whole;
    VvPass p = {.arena = arena, .text = text, .bytes = (uint32_t)bytes, .marks = vv_alloc(arena, bytes)};
    if (!p.marks) return whole;
    memset(p.marks, 0, bytes);
    if (!literals(&p)) return whole;
    vv_mark_links(&p);
    vv_mark_emphasis(&p);
    const unsigned count = sweep(&p, NULL);
    VvRun *runs = vv_alloc(arena, count * sizeof(*runs));
    if (!runs) return whole;
    sweep(&p, runs);
    return (VvInline){runs, p.links, count, p.link_count};
}

char *vv_mark_target(VvArena *arena, const char *text, const VvLink *link) {
    const char *scheme = link->kind == VV_TO_MAIL ? "mailto:" : link->kind == VV_TO_SITE ? "https://" : "";
    const size_t before = strlen(scheme);
    char *target = vv_alloc(arena, before + (link->target_end - link->target) + 1);
    if (!target) return NULL;
    memcpy(target, scheme, before);
    size_t n = before;
    for (uint32_t at = link->target; at < link->target_end; ++at) {
        if (text[at] == '\\' && link->kind <= VV_TO_IMAGE && at + 1 < link->target_end &&
                vv_mark_sign(text[at + 1]))
            at++;
        target[n++] = text[at];
    }
    target[n] = 0;
    return target;
}
