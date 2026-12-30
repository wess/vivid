#include "document.h"

enum { PARTS = 16 };

static unsigned until(VvSlice t, unsigned at, const char *marks) {
    int inside = 0;
    for (; at < t.n; ++at) {
        const char c = t.s[at];
        if (!inside && c && strchr(marks, c)) return at;
        if (c == '(' || c == '{') inside++;
        else if ((c == ')' || c == '}') && inside) inside--;
        else if (c == '"' || c == '\'') {
            const char *close = memchr(t.s + at + 1, c, t.n - at - 1);
            if (!close) return t.n;
            at = (unsigned)(close - t.s);
        }
    }
    return t.n;
}

static VvSlice piece(VvSlice t, unsigned from, unsigned to) {
    return vv_trim((VvSlice){t.s + from, to - from});
}

void vv_svg_declarations(VvSvgDoc *doc, VvSlice t) {
    for (unsigned at = 0, stop; at < t.n; at = stop + 1) {
        stop = until(t, at, ";");
        VvSlice one = piece(t, at, stop);
        if (one.n > 1 && one.s[0] == '/' && one.s[1] == '*') {
            unsigned i = 2;
            while (i + 1 < one.n && !(one.s[i] == '*' && one.s[i + 1] == '/')) i++;
            one = i + 2 < one.n ? piece(one, i + 2, one.n) : (VvSlice){0};
        }
        const char *colon = one.n ? memchr(one.s, ':', one.n) : NULL;
        if (!colon) continue;
        const unsigned n = (unsigned)(colon - one.s);
        const VvSvgName name = vv_svg_name(piece(one, 0, n));
        VvSlice value = piece(one, n + 1, one.n);
        static const char mark[] = "important";
        bool important = false;
        if (value.n > sizeof(mark) - 1 && !memcmp(value.s + value.n - (sizeof(mark) - 1),
                mark, sizeof(mark) - 1)) {
            const VvSlice rest = piece(value, 0, value.n - (sizeof(mark) - 1));
            important = rest.n && rest.s[rest.n - 1] == '!';
            if (important) value = piece(rest, 0, rest.n - 1);
        }
        if (name >= VV_AT_CLIP_PATH && !vv_svg_attribute(doc, name, value, important)) return;
    }
}

static bool letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
        c == '_' || (unsigned char)c >= 0x80;
}

static unsigned bracket(VvSlice t, unsigned i, VvSvgPart *part) {
    const unsigned close = until(t, i, "]");
    if (close >= t.n) return 0;
    const VvSlice all = piece(t, i, close);
    const unsigned sign = until(all, 0, "=");
    part->kind = '[';
    part->name = all;
    if (sign < all.n) {
        const char how = sign ? all.s[sign - 1] : 0;
        part->how = how == '~' || how == '|' ? how : '=';
        part->name = piece(all, 0, part->how == '=' ? sign : sign - 1);
        part->value = piece(all, sign + 1, all.n);
        if (part->value.n > 1 && (*part->value.s == '"' || *part->value.s == '\''))
            part->value = (VvSlice){part->value.s + 1, part->value.n - 2};
    }
    for (unsigned k = 0; k < part->name.n; ++k) if (!letter(part->name.s[k])) return 0;
    return part->name.n ? close + 1 : 0;
}

static bool selector(VvSvgDoc *doc, VvSlice t, VvSvgRule *rule) {
    char before = 0;
    rule->parts = doc->part_count;
    rule->part_count = rule->weight = 0;
    for (unsigned i = 0; i < t.n;) {
        const char c = t.s[i];
        if (c == ' ' || c == '>' || c == '+' || (c >= 9 && c <= 13)) {
            if (c == '>' || c == '+') before = c; else if (!before) before = ' ';
            i++;
            continue;
        }
        const char kind = c == '.' || c == '#' || c == '*' || c == '[' || c == ':' ? c : letter(c) ? 't' : 0;
        if (!kind || rule->part_count == PARTS ||
            (rule->part_count && !before && (kind == 't' || kind == '*')))
            return false;
        if (kind != 't') i++;
        const unsigned from = i;
        VvSvgPart part = {.kind = kind, .before = before};
        if (kind == '[') { if (!(i = bracket(t, i, &part))) return false; }
        else {
            while (kind != '*' && i < t.n && letter(t.s[i])) i++;
            if (kind != '*' && i == from) return false;
            part.name = (VvSlice){t.s + from, i - from};
            if (kind == 't') part.tag = (uint8_t)vv_svg_tag(part.name);
            if (kind == ':' && !vv_is(part.name, "first-child")) return false;
        }
        if (!vv_reserve((void **)&doc->parts, &doc->part_capacity, (size_t)doc->part_count + 1,
                        sizeof(*doc->parts), VV_SVG_NODES)) return false;
        doc->parts[doc->part_count++] = part;
        rule->part_count++;
        rule->weight += kind == '#' ? 1 << 16 : kind == '.' || kind == '[' ||
            kind == ':' ? 1 << 8 : kind == 't';
        before = 0;
    }
    return rule->part_count > 0 && before != '>' && before != '+';
}

static void uncomment(char *s, char *end) {
    for (; s + 1 < end; ++s) {
        if (*s == '"' || *s == '\'') {
            char *close = memchr(s + 1, *s, (size_t)(end - s - 1));
            if (close) s = close;
        } else if (s[0] == '/' && s[1] == '*') {
            char *close = s + 2;
            while (close + 1 < end && !(close[0] == '*' && close[1] == '/')) close++;
            close = close + 1 < end ? close + 2 : end;
            memset(s, ' ', (size_t)(close - s));
            s = close - 1;
        }
    }
}

void vv_svg_sheet(VvSvgDoc *doc, VvSlice t) {
    if (!t.n) return;
    char *text = doc->room + (t.s - doc->room);
    uncomment(text, text + t.n);
    for (unsigned at = 0; at < t.n;) {
        const unsigned open = until(t, at, "{;"), close = open < t.n &&
            t.s[open] == '{' ? until(t, open + 1, "}") : open;
        const VvSlice names = piece(t, at, open);
        at = close + 1;
        if (close == open || (names.n && *names.s == '@')) continue;
        VvSvgRule rule = {.attributes = doc->attribute_count};
        vv_svg_declarations(doc, (VvSlice){t.s + open + 1, close - open - 1});
        rule.count = doc->attribute_count - rule.attributes;
        for (unsigned from = 0, to; rule.count && from <= names.n; from = to + 1) {
            to = until(names, from, ",");
            const unsigned before = doc->part_count;
            rule.order = doc->rule_count;
            if (!selector(doc, piece(names, from, to), &rule)) { doc->part_count = before; continue; }
            if (!vv_reserve((void **)&doc->rules, &doc->rule_capacity, (size_t)doc->rule_count + 1,
                            sizeof(*doc->rules), VV_SVG_NODES)) return;
            doc->rules[doc->rule_count++] = rule;
        }
    }
}
