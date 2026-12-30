#include "input.h"

static uint32_t fold(uint32_t c) {
    if (c < 0x80) return c >= 'A' && c <= 'Z' ? c + 32 : c;
    if (c >= 0xc0 && c <= 0xde) return c == 0xd7 ? c : c + 32;
    if (c == 0x130) return 'i';
    if (c == 0x178) return 0xff;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17e)) return c & 1 ? c + 1 : c;
    if (c >= 0x100 && c <= 0x177 && c != 0x138 && c != 0x149) return c | 1;
    if (c >= 0x391 && c <= 0x3a9) return c + 32;
    if (c == 0x3c2) return 0x3c3;
    if (c >= 0x400 && c <= 0x40f) return c + 80;
    if (c >= 0x410 && c <= 0x42f) return c + 32;
    if ((c >= 0x460 && c <= 0x481) || (c >= 0x48a && c <= 0x4bf) || (c >= 0x4d0 && c <= 0x52f)) return c | 1;
    if (c >= 0x531 && c <= 0x556) return c + 48;
    if (c >= 0x1e00 && c <= 0x1eff && !(c >= 0x1e96 && c <= 0x1e9f)) return c | 1;
    return c;
}

bool vv_same_words(const char *a, const char *b) {
    while (*a && *b) if (fold(vv_utf8(&a)) != fold(vv_utf8(&b))) return false;
    return !*a && !*b;
}

static bool contains(const char *text, const uint32_t *query, size_t length) {
    while (*text) {
        if (fold(vv_utf8(&text)) != query[0]) continue;
        const char *p = text;
        size_t i = 1;
        while (i < length && *p && fold(vv_utf8(&p)) == query[i]) i++;
        if (i == length) return true;
    }
    return false;
}

VvPicks vv_picks(Vivid *ui, const VividOption *options, size_t count) {
    if (!options || count > SIZE_MAX / 8 / sizeof(VvPick)) count = 0;
    size_t bytes = 0;
    for (size_t i = 0; i < count; ++i) bytes += (options[i].label ? strlen(options[i].label) : 0) + 1;
    VvPick *all = vv_alloc(&ui->arena, (2 * count + 1) * sizeof(*all));
    char *text = vv_alloc(&ui->arena, bytes);
    if (!all || !text) { ui->overflow = true; return (VvPicks){0}; }
    for (size_t i = 0; i < count; ++i) {
        const char *label = options[i].label ? options[i].label : "";
        const size_t size = strlen(label) + 1;
        memcpy(text, label, size);
        all[i] = (VvPick){text, (int64_t)i, options[i].disabled};
        text += size;
    }
    return (VvPicks){.all = all, .shown = all, .total = count, .count = count};
}

void vv_picks_match(Vivid *ui, VvPicks *p, const char *query, size_t most) {
    if (!p->all) return;
    size_t length = 0;
    uint32_t *folded = query && *query ? vv_alloc(&ui->arena, strlen(query) * sizeof(*folded)) : NULL;
    if (folded) while (*query) folded[length++] = fold(vv_utf8(&query));
    p->shown = p->all;
    p->count = most && most < p->total ? most : p->total;
    if (!length) return;
    p->shown = p->all + p->total;
    p->count = 0;
    for (size_t i = 0; i < p->total && (!most || p->count < most); ++i)
        if (contains(p->all[i].label, folded, length)) p->shown[p->count++] = p->all[i];
}

int64_t vv_picks_first(const VvPicks *p) {
    for (size_t i = 0; i < p->count; ++i) if (!p->shown[i].disabled) return (int64_t)i;
    return -1;
}

int64_t vv_picks_find(const VvPicks *p, int64_t index) {
    for (size_t i = 0; index >= 0 && i < p->count; ++i) if (p->shown[i].index == index) return (int64_t)i;
    return -1;
}

bool vv_pick_row(const void *rows, size_t i, const char **label) {
    const VvPick *pick = (const VvPick *)rows + i;
    *label = pick->label;
    return !pick->disabled;
}
