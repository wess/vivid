#ifndef VIVID_SVG_CHUNK_H
#define VIVID_SVG_CHUNK_H
#include "letter.h"

typedef struct {
    unsigned letter, first, count;
    float width, advance, narrow;
    float x, y;
    VvMatrix m;
    bool gone, free;
} Cluster;

typedef struct {
    VvWriting *w;
    unsigned from, to;
    VvGlyphs glyphs;
    Cluster *clusters;
    unsigned *at;
    unsigned count, capacity, at_capacity;
    VvMatrix m;
    float x, y;
} Chunk;

static inline VvMatrix move(float x, float y) { return (VvMatrix){1, 0, 0, 1, x, y}; }

static inline const VvLook *look_of(const VvWriting *w, unsigned letter) {
    return &w->looks[w->letters[letter].look];
}

static inline uint32_t code_of(const VvWriting *w, unsigned letter) {
    const char *p = w->text + w->letters[letter].at;
    return vv_utf8(&p);
}

void vv_letter_strips(Chunk *k);
#endif
