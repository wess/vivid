#include "../data.h"

enum { BLOCK = 256 };

static double guess(const VvRuler *r) { return r->known ? r->sum / (double)r->known : r->height; }

static size_t block_rows(const VvRuler *r, size_t block) {
    const size_t left = r->count - block * BLOCK;
    return left < BLOCK ? left : BLOCK;
}

static double block_height(const VvRuler *r, size_t block, double each) {
    return r->blocks[block].sum + (double)(block_rows(r, block) - r->blocks[block].known) * each;
}

static void add_up(VvRuler *r) {
    r->sum = 0;
    r->known = 0;
    for (size_t b = 0; b < r->blocks_count; ++b) {
        VvBlock total = {0};
        for (size_t i = b * BLOCK, end = i + block_rows(r, b); i < end; ++i)
            if (r->rows[i] > 0) { total.sum += r->rows[i] - 1; total.known++; }
        r->blocks[b] = total;
        r->sum += total.sum;
        r->known += total.known;
    }
}

void vv_ruler_free(VvRuler *r) {
    free(r->rows);
    free(r->blocks);
    r->rows = NULL;
    r->blocks = NULL;
    r->count = r->blocks_count = r->known = 0;
    r->sum = 0;
}

void vv_ruler_resize(VvRuler *r, size_t count, bool varied, int64_t shift) {
    if (varied && r->varied && r->rows && count == r->count && !shift) return;
    if (!varied || !count || count > SIZE_MAX / sizeof(float)) {
        vv_ruler_free(r);
        r->count = count;
        r->varied = false;
        return;
    }
    const size_t blocks_count = (count - 1) / BLOCK + 1;
    float *rows = calloc(count, sizeof(*rows));
    VvBlock *blocks = calloc(blocks_count, sizeof(*blocks));
    if (rows && blocks && r->varied) {
        const size_t gone = shift < 0 ? (size_t)-shift : 0, came = shift > 0 ? (size_t)shift : 0;
        if (gone < r->count && came < count) {
            const size_t old = r->count - gone, space = count - came;
            memcpy(rows + came, r->rows + gone, (old < space ? old : space) * sizeof(*rows));
        }
    }
    vv_ruler_free(r);
    r->count = count;
    r->varied = rows && blocks;
    if (!r->varied) { free(rows); free(blocks); return; }
    r->rows = rows;
    r->blocks = blocks;
    r->blocks_count = blocks_count;
    add_up(r);
}

void vv_ruler_set(VvRuler *r, size_t row, float height) {
    if (!r->varied || row >= r->count) return;
    VvBlock *b = &r->blocks[row / BLOCK];
    if (r->rows[row] > 0) {
        const double before = r->rows[row] - 1;
        b->sum -= before;
        r->sum -= before;
    } else {
        b->known++;
        r->known++;
    }
    r->rows[row] = height + 1;
    b->sum += r->rows[row] - 1;
    r->sum += r->rows[row] - 1;
}

float vv_ruler_height(const VvRuler *r, size_t row) {
    if (!r->varied) return r->height;
    return row < r->count && r->rows[row] > 0 ? r->rows[row] - 1 : (float)guess(r);
}

double vv_ruler_top(const VvRuler *r, size_t row) {
    if (row > r->count) row = r->count;
    if (!r->varied) return (double)row * r->height;
    const double each = guess(r);
    if (row == r->count) return r->sum + (double)(r->count - r->known) * each;
    double y = 0;
    const size_t block = row / BLOCK;
    for (size_t b = 0; b < block; ++b) y += block_height(r, b, each);
    for (size_t i = block * BLOCK; i < row; ++i) y += r->rows[i] > 0 ? r->rows[i] - 1 : each;
    return y;
}

size_t vv_ruler_find(const VvRuler *r, double y, double *into) {
    size_t row = 0;
    double top = 0;
    if (!r->count || y <= 0) { *into = y; return 0; }
    if (!r->varied) {
        const double at = r->height > 0 ? y / r->height : 0;
        row = at < (double)r->count ? (size_t)at : r->count;
        if (row >= r->count) row = r->count - 1;
        *into = y - (double)row * r->height;
        return row;
    }
    const double each = guess(r);
    size_t block = 0;
    for (double h; block + 1 < r->blocks_count && y >= top + (h = block_height(r, block, each)); ++block)
        top += h;
    for (row = block * BLOCK; row + 1 < r->count; ++row) {
        const double h = r->rows[row] > 0 ? r->rows[row] - 1 : each;
        if (y < top + h) break;
        top += h;
    }
    *into = y - top;
    return row;
}
