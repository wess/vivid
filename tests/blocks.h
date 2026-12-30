#ifndef VIVID_BLOCKS_H
#define VIVID_BLOCKS_H
#include "check.h"

typedef struct { uint8_t bytes[4096]; size_t used; } Blocks;

static inline void blocks_put(Blocks *b, unsigned size, uint32_t value) {
    while (size--) b->bytes[b->used++] = (uint8_t)(value >> (8 * size));
}

static inline void blocks_list(Blocks *b, const int *values, unsigned count) {
    for (unsigned i = 0; i < count; ++i) blocks_put(b, 2, (uint16_t)values[i]);
}
#define BLOCKS(...) blocks_list(b, (const int[]){__VA_ARGS__}, sizeof((const int[]){__VA_ARGS__}) / sizeof(int))

static inline void blocks_glyph(Blocks *b, int width) {
    BLOCKS(1, 0, 0, width, 800, 3, 0);
    for (unsigned i = 0; i < 4; ++i) blocks_put(b, 1, 1);
    BLOCKS(0, 0, width, 0, 0, 800, 0, -800);
}

static inline void blocks_name(Blocks *b) {
    static const char *const names[] = {"Blocks", "Regular", "Blocks 1", "Blocks", "Version 1", "Blocks"};
    unsigned at = 0;
    BLOCKS(0, 6, 6 + 6 * 12);
    for (unsigned i = 0; i < 6; ++i) {
        const int bytes = (int)strlen(names[i]) * 2;
        BLOCKS(3, 1, 0x409, (int)i + 1, bytes, (int)at);
        at += (unsigned)bytes;
    }
    for (unsigned i = 0; i < 6; ++i) for (const char *c = names[i]; *c; ++c) blocks_put(b, 2, (uint8_t)*c);
}

static inline void blocks_table(Blocks *b, unsigned table) {
    switch (table) {
        case 0:
            BLOCKS(4, 800, 400, 5, 0, 600, 600, 0, 100, 600, 600, 0, 400, 100, 300, 0);
            for (unsigned i = 0; i < 10; ++i) blocks_put(b, 1, 0);
            for (unsigned i = 0; i < 4; ++i) blocks_put(b, 4, i == 0);
            blocks_put(b, 4, 0x54455354);
            BLOCKS(0x40, ' ', 'z', 800, -200, 0, 800, 200);
            blocks_put(b, 4, 1);
            blocks_put(b, 4, 0);
            BLOCKS(500, 800, 0, ' ', 1);
            break;
        case 1:
            BLOCKS(0, 1, 3, 1);
            blocks_put(b, 4, 12);
            BLOCKS(4, 40, 0, 6, 4, 1, 2, ' ', 'z', 0xffff, 0, ' ', 'a', 0xffff, 1 - ' ', 2 - 'a', 1, 0, 0, 0);
            break;
        case 2:
            for (unsigned i = 0; i < 26; ++i) blocks_glyph(b, i == 'i' - 'a' ? 500 : 1000);
            break;
        case 3:
            BLOCKS(1, 0, 1, 0, 0, 0, 0x5f0f, 0x3cf5, 3, 1000);
            for (unsigned i = 0; i < 4; ++i) blocks_put(b, 4, 0);
            BLOCKS(0, 0, 1000, 800, 0, 8, 2, 0, 0);
            break;
        case 4: BLOCKS(1, 0, 800, -200, 0, 1000, 0, 0, 1000, 1, 0, 0, 0, 0, 0, 0, 0, 28); break;
        case 5: for (int i = 0; i < 28; ++i) BLOCKS(i == 1 || i == 10 ? 500 : 1000, 0); break;
        case 6: for (int i = 0; i < 29; ++i) BLOCKS(i < 2 ? 0 : (i - 2) * 17); break;
        case 7: BLOCKS(1, 0, 28, 4, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0); break;
        case 8: blocks_name(b); break;
        case 9:
            BLOCKS(3, 0, 0, 0, -100, 100);
            for (unsigned i = 0; i < 5; ++i) blocks_put(b, 4, 0);
            break;
    }
}

static inline bool blocks_add(Vivid *ui) {
    static const char tags[] = "OS/2cmapglyfheadhheahmtxlocamaxpnamepost";
    enum { TABLES = 10, HEAD = 12 + 16 * TABLES };
    Blocks *b = calloc(1, sizeof(*b));
    if (!b) return false;
    BLOCKS(1, 0, TABLES, 128, 3, 32);
    b->used = HEAD;
    for (unsigned i = 0; i < TABLES; ++i) {
        const size_t from = b->used;
        blocks_table(b, i);
        const size_t bytes = b->used - from, record = 12 + 16 * i;
        uint32_t sum = 0;
        while (b->used & 3) b->used++;
        for (size_t k = from; k < b->used; ++k) sum += (uint32_t)b->bytes[k] << (24 - 8 * (k & 3));
        const size_t end = b->used;
        memcpy(b->bytes + record, tags + 4 * i, 4);
        b->used = record + 4;
        blocks_put(b, 4, sum);
        blocks_put(b, 4, (uint32_t)from);
        blocks_put(b, 4, (uint32_t)bytes);
        b->used = end;
    }
    const bool ok = vivid_font(ui, b->bytes, b->used);
    free(b);
    return ok;
}
#endif
