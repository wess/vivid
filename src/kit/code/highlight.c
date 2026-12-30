#include "highlight.h"

typedef struct { VvToken *tokens; unsigned count; size_t bytes; bool done; } Kept;

static void drop(void *state) { free(((Kept *)state)->tokens); }

VividColor vv_code_fill(const VividTheme *t) {
    return vivid_mix(t->body, t->dark ? t->hover : t->palette[VV_HUE_GRAY][1], t->dark ? 0.7f : 1);
}

static VividColor tone(const VividTheme *t, VividToken token) {
    static const VividHue hues[VV_TOKENS] = {
        [VV_TOKEN_KEYWORD] = VV_HUE_VIOLET, [VV_TOKEN_NUMBER] = VV_HUE_ORANGE,
        [VV_TOKEN_STRING] = VV_HUE_GREEN, [VV_TOKEN_TYPE] = VV_HUE_TEAL, [VV_TOKEN_FUNCTION] = VV_HUE_BLUE,
        [VV_TOKEN_PROPERTY] = VV_HUE_CYAN
    };
    if (token == VV_TOKEN_COMMENT) return t->dimmed;
    if ((unsigned)token >= VV_TOKENS || token == VV_TOKEN_TEXT || token == VV_TOKEN_NAME ||
            token == VV_TOKEN_PUNCTUATION) return t->text;
    return t->palette[hues[token]][t->dark ? 4 : 7];
}

VividColor vivid_token_color(const Vivid *ui, VividToken token) {
    const VividTheme *t = vivid_theme(ui);
    return vv_legible(tone(t, token), (const VividColor[]){t->body, t->surface, vv_code_fill(t)}, 3);
}

typedef struct { VividColor colors[VV_TOKENS]; bool made; } Inks;
void vv_code_colors(Vivid *ui, const VividColor *custom, const VividColor *grounds, unsigned count,
                    VividColor colors[VV_TOKENS]) {
    const VividTheme *t = vivid_theme(ui);
    bool fixed[VV_TOKENS];
    for (int i = 0; i < VV_TOKENS; ++i) {
        const bool own = custom && !vv_unset(custom[i]);
        fixed[i] = own && custom[i].a >= 0;
        colors[i] = own ? vivid_tone(ui, custom[i]) : tone(t, (VividToken)i);
    }
    const VividKey key = vv_hash(vv_hash(vv_hash(0x696e6b73, colors, VV_TOKENS * sizeof(*colors)), fixed,
        sizeof(fixed)), grounds, count * sizeof(*grounds));
    Inks *k = vivid_state(ui, key ? key : 1, sizeof(*k), NULL);
    if (!k) return;
    if (!k->made)
        for (int i = 0; i < VV_TOKENS; ++i)
            k->colors[i] = fixed[i] ? colors[i] : vv_legible(colors[i], grounds, count);
    k->made = true;
    memcpy(colors, k->colors, sizeof(k->colors));
}

static void usual(Vivid *ui, VividColor colors[VV_TOKENS]) {
    const VividTheme *t = vivid_theme(ui);
    vv_code_colors(ui, NULL, (const VividColor[]){t->body, t->surface, vv_code_fill(t)}, 3, colors);
}

VvToken *vv_code_scan(VividLanguage language, const char *text, size_t bytes, unsigned *count) {
    enum { MOST = 1 << 24, SPARE = 512 };
    VvToken *tokens = NULL;
    VvScan state = {0};
    unsigned used = 0, capacity = 0;
    *count = 0;
    if (language == VV_LANGUAGE_NONE || bytes > UINT32_MAX) return NULL;
    for (size_t at = 0; at < bytes;) {
        const char *newline = memchr(text + at, '\n', bytes - at);
        const size_t end = newline ? (size_t)(newline - text) : bytes;
        const size_t need = end - at < VV_LONG_LINE ? end - at : VV_LONG_LINE;
        if (!vv_reserve((void **)&tokens, &capacity, used + need + SPARE, sizeof(*tokens), MOST)) break;
        VvSource line = {text + at, end - at, tokens + used, 0, capacity - used};
        vv_scan_line(language, &line, &state);
        for (unsigned i = 0; i < line.count; ++i) {
            line.tokens[i].start += (uint32_t)at;
            line.tokens[i].end += (uint32_t)at;
        }
        used += line.count;
        at = end + 1;
    }
    *count = used;
    return tokens;
}

VvTokens vv_code_tokens(Vivid *ui, VividLanguage language, const char *text, size_t bytes) {
    if (language == VV_LANGUAGE_NONE || !text || !bytes) return (VvTokens){0};
    const VividKey key = vv_hash(vv_hash(0x636f6465, &language, sizeof(language)), text, bytes);
    Kept *k = vivid_state(ui, key ? key : 1, sizeof(*k), drop);
    if (!k) return (VvTokens){0};
    if (!k->done || k->bytes != bytes) {
        free(k->tokens);
        *k = (Kept){.bytes = bytes, .done = true};
        k->tokens = vv_code_scan(language, text, bytes, &k->count);
    }
    return (VvTokens){k->tokens, k->count};
}

const VividSpan *vv_code_part(Vivid *ui, VvTokens t, size_t start, size_t end,
                              const VividColor *colors, size_t *count) {
    VividColor own[VV_TOKENS];
    *count = 0;
    if (!colors) { usual(ui, own); colors = own; }
    unsigned low = 0, high = t.count;
    while (low < high) {
        const unsigned middle = low + (high - low) / 2;
        if (t.tokens[middle].end <= start) low = middle + 1;
        else high = middle;
    }
    for (high = low; high < t.count && t.tokens[high].start < end;) high++;
    VividSpan *spans = high > low ? vv_alloc(&ui->arena, (high - low) * sizeof(*spans)) : NULL;
    if (!spans) return NULL;
    for (unsigned i = low; i < high; ++i) {
        const VvToken *k = &t.tokens[i];
        if (k->kind == VV_TOKEN_NAME || k->kind == VV_TOKEN_PUNCTUATION) {
            const VividColor c = colors[k->kind], plain = colors[VV_TOKEN_TEXT];
            if (!memcmp(&c, &plain, sizeof(c))) continue;
        }
        spans[(*count)++] = (VividSpan){.start = k->start > start ? k->start - start : 0,
                                        .end = (k->end < end ? k->end : end) - start, .ink = colors[k->kind]};
    }
    return spans;
}

const VividSpan *vv_code_spans(Vivid *ui, VividLanguage language, const char *text,
                               size_t bytes, size_t *count) {
    return vv_code_part(ui, vv_code_tokens(ui, language, text, bytes), 0, bytes, NULL, count);
}

void vv_code_text(Vivid *ui, VividId parent, VividLanguage language, VvTokens tokens, const char *text,
                  size_t bytes, VividNode style) {
    enum { LINES = 32 };
    VividColor colors[VV_TOKENS];
    usual(ui, colors);
    if (language == VV_LANGUAGE_NONE) tokens.count = 0;
    for (size_t at = 0; at < bytes || !at;) {
        size_t end = at;
        for (unsigned i = 0; i < LINES && end < bytes; ++i) {
            const char *newline = memchr(text + end, '\n', bytes - end);
            end = newline ? (size_t)(newline - text) + 1 : bytes;
        }
        const size_t shown = end > at && text[end - 1] == '\n' ? end - 1 : end;
        style.text = vv_string(&ui->arena, text + at, shown - at);
        style.spans = vv_code_part(ui, tokens, at, shown, colors, &style.span_count);
        if (!style.text || vivid_node(ui, parent, style) == VV_NONE || !bytes) return;
        at = end;
    }
}
