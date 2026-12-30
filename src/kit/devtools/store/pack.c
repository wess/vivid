#include "store.h"

enum { PAIRS = 256, VALUE = 16 * 1024 };

void *vv_dev_pack_room(VvPack *p, size_t bytes) {
    const size_t at = (p->used + 7) & ~(size_t)7;
    p->used = at + bytes;
    return p->base ? p->base + at : NULL;
}

const char *vv_dev_pack_text(VvPack *p, const char *text, size_t most) {
    if (!text) return NULL;
    size_t n = 0;
    while (n < most && text[n]) n++;
    const bool cut = text[n] != 0;
    while (cut && n && ((unsigned char)text[n] & 0xc0) == 0x80) n--;
    char *out = p->base ? p->base + p->used : NULL;
    p->used += n + (cut ? 4 : 1);
    if (!out) return NULL;
    memcpy(out, text, n);
    if (cut) memcpy(out + n, "\xe2\x80\xa6", 4);
    else out[n] = 0;
    return out;
}

const VividDevPair *vv_dev_pack_pairs(VvPack *p, const VividDevPair *pairs, size_t *count) {
    if (!pairs) *count = 0;
    if (*count > PAIRS) *count = PAIRS;
    if (!*count) return NULL;
    VividDevPair *out = vv_dev_pack_room(p, *count * sizeof(*out));
    for (size_t i = 0; i < *count; ++i) {
        const char *name = vv_dev_pack_text(p, pairs[i].name ? pairs[i].name : "", 256);
        const char *value = vv_dev_pack_text(p, pairs[i].value ? pairs[i].value : "", VALUE);
        if (out) out[i] = (VividDevPair){name, value};
    }
    return out;
}

const void *vv_dev_pack_frame(Vivid *ui, VvFill fill, const void *input, double time) {
    VvPack p = {0};
    fill(&p, input, time);
    p = (VvPack){.base = vv_alloc(&ui->arena, p.used)};
    if (p.base) fill(&p, input, time);
    return p.base;
}

VvRecord *vv_dev_pack_record(VvFill fill, const void *input, double time) {
    VvPack p = {0};
    fill(&p, input, time);
    const size_t bytes = p.used;
    p = (VvPack){.base = calloc(1, bytes)};
    if (!p.base) return NULL;
    fill(&p, input, time);
    VvRecord *record = (VvRecord *)(void *)p.base;
    record->bytes = bytes;
    return record;
}
