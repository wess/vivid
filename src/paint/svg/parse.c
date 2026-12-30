#include "document.h"

static const char space[] = "http://www.w3.org/2000/svg";

static bool blank(char c) { return c == ' ' || (c >= 9 && c <= 13); }
static bool starts(const char *s, const char *end, const char *word) {
    const size_t n = strlen(word);
    return (size_t)(end - s) >= n && !memcmp(s, word, n);
}

static const char *after(const char *s, const char *end, const char *word) {
    const size_t n = strlen(word);
    while (s < end && (s = memchr(s, *word, (size_t)(end - s))) && (size_t)(end - s) >= n) {
        if (!memcmp(s, word, n)) return s + n;
        s++;
    }
    return end;
}

static const char *doctype(const char *s, const char *end) {
    for (int inside = 0; s < end; ++s) {
        if (*s == '"' || *s == '\'') {
            s = memchr(s + 1, *s, (size_t)(end - s - 1));
            if (!s) return end;
        } else if (starts(s, end, "<!--")) s = after(s, end, "-->") - 1;
        else if (*s == '[') inside++;
        else if (*s == ']') inside--;
        else if (*s == '>' && inside <= 0) return s + 1;
    }
    return end;
}

typedef struct { VvSlice names[4]; unsigned count; } Prefixes;

static bool ours(const Prefixes *p, VvSlice prefix) {
    for (unsigned i = 0; i < p->count; ++i)
        if (prefix.n && prefix.n == p->names[i].n && !memcmp(prefix.s, p->names[i].s, prefix.n)) return true;
    return vv_is(prefix, "svg");
}

static VvSlice split(VvSlice *name) {
    const char *colon = memchr(name->s, ':', name->n);
    if (!colon) return (VvSlice){0};
    const VvSlice prefix = {name->s, (unsigned)(colon - name->s)};
    *name = (VvSlice){colon + 1, name->n - prefix.n - 1};
    return prefix;
}

bool vv_svg_attribute(VvSvgDoc *doc, VvSvgName name, VvSlice value, bool important) {
    if (!vv_reserve((void **)&doc->attributes, &doc->attribute_capacity, (size_t)doc->attribute_count + 1,
                    sizeof(*doc->attributes), VV_SVG_ATTRIBUTES)) return false;
    doc->attributes[doc->attribute_count++] = (VvSvgAttribute){value, (uint8_t)name, important};
    doc->id_count += name == VV_AT_ID;
    doc->origins |= name == VV_AT_ORIGIN;
    doc->contexts |= (name == VV_AT_FILL || name == VV_AT_STROKE) && value.n > 8 &&
        !memcmp(value.s, "context-", 8);
    return true;
}

static const char *attributes(VvSvgDoc *doc, const char *s, const char *end,
                              Prefixes *prefixes, bool *closed) {
    enum { MOST = 250 };
    const unsigned first = doc->attribute_count;
    *closed = false;
    while (s < end && *s != '>') {
        if (blank(*s) || *s == '/') { *closed = *s++ == '/'; continue; }
        *closed = false;
        if (!vv_spend(doc, 15)) return NULL;
        const char *from = s;
        while (s < end && *s != '=' && *s != '>' && *s != '/' && !blank(*s)) s++;
        VvSlice name = {from, (unsigned)(s - from)};
        while (s < end && blank(*s)) s++;
        if (s >= end || *s != '=') continue;
        for (++s; s < end && blank(*s);) s++;
        if (s >= end || (*s != '"' && *s != '\'')) return NULL;
        const char *close = memchr(s + 1, *s, (size_t)(end - s - 1));
        if (!close) return NULL;
        VvSlice value = {s + 1, (unsigned)(close - s) - 1};
        s = close + 1;
        const VvSlice prefix = split(&name);
        if (vv_is(prefix, "xmlns")) {
            if (vv_is(value, space) && prefixes->count < 4) prefixes->names[prefixes->count++] = name;
            continue;
        }
        const VvSvgName id = vv_svg_name(name);
        if (!id || doc->attribute_count - first >= MOST ||
                (prefix.n && id != VV_AT_HREF && !ours(prefixes, prefix) && !vv_is(prefix, "xml")) ||
                (id == VV_AT_SPACE) != vv_is(prefix, "xml")) continue;
        if (id == VV_AT_BLEND || id == VV_AT_ISOLATION || id == VV_AT_MARKER) continue;
        if (!vv_svg_attribute(doc, id, vv_trim(vv_svg_decode(doc, value)), false)) break;
    }
    return s < end ? s + 1 : NULL;
}

static unsigned open(VvSvgDoc *doc, unsigned parent) {
    if (!vv_reserve((void **)&doc->nodes, &doc->node_capacity, (size_t)doc->node_count + 1,
                    sizeof(*doc->nodes), VV_SVG_NODES)) return 0;
    vv_spend(doc, 30);
    const unsigned at = doc->node_count++;
    doc->nodes[at] = (VvSvgNode){.parent = parent, .attributes = doc->attribute_count};
    VvSvgNode *up = &doc->nodes[parent];
    if (at) {
        doc->nodes[at].before = up->last;
        if (up->last) doc->nodes[up->last].next = at; else up->first = at;
        up->last = at;
    }
    return at;
}

static void keep(VvSvgDoc *doc, VvSlice text, bool raw) {
    if (!doc->room && !(doc->room = malloc(doc->bytes + 1))) return;
    const size_t before = doc->used;
    if (!raw) text = vv_svg_decode(doc, text);
    if (doc->used != before || !text.n) return;
    memcpy(doc->room + doc->used, text.s, text.n);
    doc->used += text.n;
}

static void letters(VvSvgDoc *doc, unsigned parent, VvSlice text, bool raw) {
    const unsigned at = text.n ? open(doc, parent) : 0;
    if (!at) return;
    VvSvgNode *n = &doc->nodes[at];
    n->tag = VV_SVG_LETTERS;
    n->plain = n->count = vv_svg_attribute(doc, VV_AT_LETTERS, raw ? text : vv_svg_decode(doc, text), false);
}

static bool styled(const VvSvgDoc *doc, unsigned node) {
    const VvSlice type = vv_svg_get(doc, node, VV_AT_TYPE);
    return !type.n || vv_is(type, "text/css");
}

bool vv_svg_parse(VvSvgDoc *doc) {
    if (!vv_svg_unpack(doc)) return false;
    const char *s = doc->text, *end = s + doc->bytes;
    Prefixes prefixes = {0};
    unsigned at = 0;
    size_t sheet = 0;
    if (starts(s, end, "\xef\xbb\xbf")) s += 3;
    if (!vv_spend(doc, (int64_t)doc->bytes)) return false;
    open(doc, 0);
    while (doc->nodes && *doc->work > 0) {
        const char *text = s;
        s = memchr(s, '<', (size_t)(end - s));
        if (!s) return false;
        const bool style = doc->nodes[at].tag == VV_SVG_STYLE;
        if (style) keep(doc, (VvSlice){text, (unsigned)(s - text)}, false);
        const bool wordy = doc->nodes[at].wordy;
        if (wordy) letters(doc, at, (VvSlice){text, (unsigned)(s - text)}, false);
        if (starts(s, end, "<!--")) { s = after(s + 4, end, "-->"); continue; }
        if (starts(s, end, "<![CDATA[")) {
            const char *close = after(s + 9, end, "]]>");
            const VvSlice inside = {s + 9, close - s >= 12 ? (unsigned)(close - s) - 12 : 0};
            if (style && inside.n) keep(doc, inside, true);
            if (wordy) letters(doc, at, inside, true);
            s = close;
            continue;
        }
        if (starts(s, end, "<!")) {
            const char *from = s;
            s = doctype(s + 2, end);
            if (doc->node_count > 1 || doc->expanded) continue;
            if (!vv_svg_expand(doc, from, s)) return false;
            if (doc->expanded) { s = doc->text; end = s + doc->bytes; }
            continue;
        }
        if (starts(s, end, "<?")) { s = after(s + 2, end, "?>"); continue; }
        if (starts(s, end, "</")) {
            s = after(s, end, ">");
            if (style && doc->room && styled(doc, at))
                vv_svg_sheet(doc, (VvSlice){doc->room + sheet, (unsigned)(doc->used - sheet)});
            at = doc->nodes[at].parent;
            if (at) continue;
            break;
        }
        const char *from = ++s;
        while (s < end && !blank(*s) && *s != '>' && *s != '/') s++;
        VvSlice name = {from, (unsigned)(s - from)};
        const unsigned node = open(doc, at);
        if (!node) break;
        bool closed;
        s = attributes(doc, s, end, &prefixes, &closed);
        if (!s) return false;
        const VvSlice prefix = split(&name);
        VvSvgNode *n = &doc->nodes[node];
        n->at = (unsigned)(from - doc->text);
        n->tag = (uint8_t)(!prefix.n || ours(&prefixes, prefix) ? vv_svg_tag(name) : VV_SVG_OTHER);
        n->wordy = n->tag == VV_SVG_TEXT ||
            (doc->nodes[at].wordy &&
            (n->tag == VV_SVG_TSPAN || n->tag == VV_SVG_A || n->tag == VV_SVG_TEXT_PATH));
        n->plain = doc->attribute_count - n->attributes;
        for (unsigned i = n->attributes; i < doc->attribute_count; ++i) {
            const uint8_t id = doc->attributes[i].name;
            n->tests |= id == VV_AT_EXTENSIONS || id == VV_AT_FEATURES || id == VV_AT_LANGUAGE;
        }
        if (node == 1 && n->tag != VV_SVG_SVG) return false;
        vv_svg_declarations(doc, vv_svg_get(doc, node, VV_AT_STYLE));
        n->count = doc->attribute_count - n->attributes;
        sheet = doc->used;
        if (!closed) at = node;
        else if (!at) break;
    }
    if (doc->node_count < 2 || *doc->work <= 0) return false;
    vv_svg_match(doc);
    return true;
}

VvSlice vv_svg_get(const VvSvgDoc *doc, unsigned node, VvSvgName name) {
    const VvSvgNode *n = &doc->nodes[node];
    VvSlice value = {0};
    unsigned i = 0;
    while (i < n->plain && doc->attributes[n->attributes + i].name != name) i++;
    if (i < n->plain) value = doc->attributes[n->attributes + i].value;
    vv_spend(doc, 4 + (int64_t)i + value.n);
    return value;
}

void vv_svg_free(VvSvgDoc *doc) {
    for (VvSvgPicture *p = doc->pictures, *next; p; p = next) {
        next = p->next;
        *doc->memory += (size_t)p->width * p->height * 4;
        free(p->pixels);
        free(p);
    }
    for (unsigned i = 0; i < VV_SVG_SPARES; ++i) {
        *doc->memory += doc->spares[i].room;
        free(doc->spares[i].pixels);
    }
    *doc->memory += doc->held;
    free(doc->shades);
    free(doc->unpacked);
    free(doc->expanded);
    free(doc->room);
    free(doc->nodes);
    free(doc->attributes);
    free(doc->rules);
    free(doc->parts);
    free(doc->matches);
    free(doc->ids);
}
