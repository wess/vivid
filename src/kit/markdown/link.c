#include "inline.h"

enum { NESTING = 16 };
typedef struct { uint32_t at; bool image; } Bracket;

static bool taken(const VvPass *p, uint32_t at) { return p->marks[at] & VV_TAKEN; }

static bool codes(const VvPass *p, uint32_t at) { return p->marks[at] & VV_STYLE; }

static void hide(VvPass *p, uint32_t start, uint32_t end) {
    memset(p->marks + start, VV_HIDDEN | VV_TAKEN, end - start);
}

static void add(VvPass *p, VvLink link) {
    while (p->link_count && p->links[p->link_count - 1].start >= link.start) p->link_count--;
    if (p->link_count == p->link_room) {
        const unsigned room = p->link_room ? p->link_room * 2 : 8;
        VvLink *more = vv_alloc(p->arena, room * sizeof(*more));
        if (!more) return;
        if (p->link_count) memcpy(more, p->links, p->link_count * sizeof(*more));
        p->links = more;
        p->link_room = room;
    }
    p->links[p->link_count++] = link;
}

static uint32_t blank(const VvPass *p, uint32_t at) {
    while (at < p->bytes && vv_mark_space(p->text[at])) at++;
    return at;
}

static uint32_t title(const VvPass *p, uint32_t at) {
    const char open = p->text[at], close = open == '(' ? ')' : open;
    if (open != '"' && open != '\'' && open != '(') return 0;
    for (++at; at < p->bytes && !codes(p, at); ++at) {
        if (p->text[at] == '\\') at++;
        else if (p->text[at] == close) return at + 1;
        else if (p->text[at] == '(' && open == '(') return 0;
    }
    return 0;
}

static uint32_t address(const VvPass *p, uint32_t at, VvLink *link) {
    at = blank(p, at + 1);
    if (at < p->bytes && p->text[at] == '<') {
        link->target = ++at;
        while (at < p->bytes && p->text[at] != '>' && p->text[at] != '<' &&
                p->text[at] != '\n' && !codes(p, at))
            at += p->text[at] == '\\' ? 2 : 1;
        if (at >= p->bytes || p->text[at] != '>') return 0;
        link->target_end = at++;
    } else {
        unsigned depth = 0;
        for (link->target = at; at < p->bytes && !vv_mark_space(p->text[at]); ++at) {
            const char c = p->text[at];
            if (codes(p, at)) return 0;
            if (c == '\\' && at + 1 < p->bytes && vv_mark_sign(p->text[at + 1])) at++;
            else if (c == '(' && ++depth > NESTING) return 0;
            else if (c == ')' && !depth--) break;
        }
        if (at > p->bytes) at = p->bytes;
        link->target_end = at;
    }
    const uint32_t next = blank(p, at);
    if (next > at && next < p->bytes && p->text[next] != ')') {
        at = title(p, next);
        if (!at) return 0;
        at = blank(p, at);
    } else at = next;
    return at < p->bytes && p->text[at] == ')' ? at + 1 : 0;
}

static uint32_t note(VvPass *p, uint32_t at) {
    uint32_t end = at + 2, bar = 0;
    for (; end < p->bytes && p->text[end] != ']' && p->text[end] != '[' &&
        p->text[end] != '\n' && !codes(p, end); ++end)
        if (!bar && p->text[end] == '|') bar = end;
    if (end + 1 >= p->bytes || p->text[end] != ']' || p->text[end + 1] != ']' || end == at + 2) return 0;
    if (end + 2 < p->bytes && p->text[end + 2] == '(') return 0;
    if (bar && (bar == at + 2 || bar + 1 == end)) bar = 0;
    const uint32_t words = bar ? bar + 1 : at + 2;
    hide(p, at, words);
    hide(p, end, end + 2);
    add(p, (VvLink){at, end + 2, words, end, at + 2, bar ? bar : end, VV_TO_NOTE});
    return end + 2;
}

static uint32_t site(VvPass *p, uint32_t at) {
    const char *text = p->text + at;
    const uint32_t left = p->bytes - at;
    if (at && (vv_letter(p->text[at - 1]) || vv_digit(p->text[at - 1]))) return 0;
    const bool www = left > 4 && !memcmp(text, "www.", 4);
    const uint32_t scheme = www ? 4 : left > 7 && !memcmp(text, "http://", 7) ? 7 : left > 8 &&
        !memcmp(text, "https://", 8) ? 8 : 0;
    if (!scheme) return 0;
    uint32_t end = scheme, extra = 0, depth = 0;
    for (; end < left && !vv_mark_space(text[end]) && text[end] && !strchr("<>\"`[]", text[end]); ++end) {
        if (text[end] == '(') depth++;
        else if (text[end] == ')') { if (depth) depth--; else extra++; }
    }
    while (end > scheme && (strchr(".,;:!?'*_~|", text[end - 1]) || (text[end - 1] == ')' && extra)))
        extra -= text[--end] == ')';
    if (end == scheme) return 0;
    memset(p->marks + at, VV_TAKEN, end);
    add(p, (VvLink){at, at + end, at, at + end, at, at + end, www ? VV_TO_SITE : VV_TO_PAGE});
    return at + end;
}

static uint32_t angle(VvPass *p, uint32_t at) {
    uint32_t end = at + 1, colon = 0, sign = 0;
    for (; end < p->bytes && p->text[end] != '>' && p->text[end] != '<' && !vv_mark_space(p->text[end]) &&
            !codes(p, end); ++end) {
        if (p->text[end] == ':' && !colon) colon = end;
        if (p->text[end] == '@' && !sign) sign = end;
    }
    if (end >= p->bytes || p->text[end] != '>') return 0;
    bool scheme = colon > at + 2 && colon - at <= 33 && colon + 1 < end;
    for (uint32_t i = at + 1; scheme && i < colon; ++i)
        scheme = (p->text[i] | 32) >= 'a' && (p->text[i] | 32) <= 'z';
    if (!scheme && (sign <= at + 1 || sign + 1 >= end || p->text[at + 1] == '/')) return 0;
    memset(p->marks + at, VV_TAKEN, end + 1 - at);
    hide(p, at, at + 1);
    hide(p, end, end + 1);
    add(p, (VvLink){at, end + 1, at + 1, end, at + 1, end, scheme ? VV_TO_PAGE : VV_TO_MAIL});
    return end + 1;
}

void vv_mark_links(VvPass *p) {
    unsigned room = 0, depth = 0, dead = 0;
    for (uint32_t i = 0; i < p->bytes; ++i) room += p->text[i] == '[';
    Bracket *open = room ? vv_alloc(p->arena, room * sizeof(*open)) : NULL;
    for (uint32_t at = 0; at < p->bytes;) {
        const char c = p->text[at];
        uint32_t end = 0;
        if (taken(p, at)) { at++; continue; }
        if (c == '[' && open) {
            if (at + 1 < p->bytes && p->text[at + 1] == '[' && !taken(p, at + 1)) end = note(p, at);
            if (!end) open[depth++] = (Bracket){at, at && p->text[at - 1] == '!' && !taken(p, at - 1)};
        } else if (c == ']' && depth) {
            const Bracket b = open[--depth];
            const bool lives = b.image || depth >= dead;
            if (dead > depth) dead = depth;
            VvLink link = {.start = b.at - b.image, .words = b.at + 1, .words_end = at,
                .kind = b.image ? VV_TO_IMAGE : VV_TO_PAGE};
            if (lives && at + 1 < p->bytes && p->text[at + 1] == '(') end = address(p, at + 1, &link);
            if (end) {
                link.end = end;
                hide(p, link.start, link.words);
                hide(p, at, end);
                add(p, link);
                if (!b.image) dead = depth;
            }
        } else if (c == 'h' || c == 'w') end = site(p, at);
        else if (c == '<') end = angle(p, at);
        at = end ? end : at + 1;
    }
}
