#include "../internal.h"

typedef struct { VividId id; unsigned column, row, across, down; } Cell;

enum { COLUMNS = 1024, ROWS = 65536 };

static unsigned within(unsigned value, unsigned low, unsigned high) {
    return value < low ? low : value > high ? high : value;
}

static unsigned assign(Vivid *ui, VividId first, unsigned columns, Cell *cells, unsigned *open) {
    unsigned count = 0, column = 0, row = 0, rows = 0;
    for (VividId i = first; i; i = ui->nodes[i].next) {
        const VividNode *d = &ui->nodes[i].desc;
        if (d->absolute || d->layer > 0) continue;
        Cell c = {.id = i, .across = within(d->column_span, 1, columns),
                  .down = within(d->row_span, 1, ROWS)};
        const bool fixed = d->column > 0;
        if (d->row) row = within(d->row - 1, 0, ROWS - 1);
        if (fixed) {
            const unsigned want = within(d->column - 1, 0, columns - c.across);
            if (!d->row && want < column) row++;
            column = want;
        }
        for (unsigned tries = 0; tries < ROWS && !d->row; ++tries) {
            if (column + c.across > columns) { column = 0; row++; }
            bool clear = true;
            for (unsigned k = 0; k < c.across; ++k) clear &= open[column + k] <= row;
            if (clear) break;
            if (fixed) row++; else column++;
        }
        c.column = within(column, 0, columns - c.across);
        row = within(row, 0, ROWS - c.down);
        c.row = row;
        for (unsigned k = 0; k < c.across; ++k)
            if (open[c.column + k] < row + c.down) open[c.column + k] = row + c.down;
        column = c.column + c.across;
        if (row + c.down > rows) rows = row + c.down;
        cells[count++] = c;
    }
    return rows;
}

static float solid(float margin) { return margin >= VV_PUSH ? 0 : margin; }

static VividSize taken(Vivid *ui, VividId id, float w, float h, float room) {
    vv_share(ui, id, w, -1);
    const VividEdges m = ui->nodes[id].desc.margin;
    const float mx = solid(m.left) + solid(m.right), my = solid(m.top) + solid(m.bottom);
    if (w >= 0) w = room = fmaxf(0, w - mx);
    const VividSize size = vv_size(ui, id, w, h, room);
    return (VividSize){size.w + mx, size.h + my};
}

static float place_in(float free, float before, float after, float share) {
    if (before >= VV_PUSH) return after >= VV_PUSH ? free / 2 : free;
    return before + (after >= VV_PUSH ? 0 : free * share);
}

static void settle(Vivid *ui, VividId id, VividRect area, VividRect clip) {
    vv_share(ui, id, area.w, area.h);
    const VividNode *d = &ui->nodes[id].desc;
    const VividEdges m = d->margin;
    const VividSelf self = d->self;
    const float inner_w = area.w - solid(m.left) - solid(m.right),
        inner_h = area.h - solid(m.top) - solid(m.bottom);
    const float w = vv_limit(inner_w, d->min_width, d->max_width);
    float h = vv_limit(inner_h, d->min_height, d->max_height);
    if (self && self != VV_SELF_STRETCH) h = fminf(h, vv_size(ui, id, w, -1, w).h);
    const float x = place_in(fmaxf(0, inner_w - w), m.left, m.right, 0);
    const float y = place_in(fmaxf(0, inner_h - h), m.top, m.bottom,
                             self == VV_SELF_CENTER ? 0.5f : self == VV_SELF_END ? 1 : 0);
    vv_arrange(ui, id, (VividRect){area.x + x, area.y + y, w, h}, clip);
}

static void tracks(Vivid *ui, const VividNode *d, const Cell *cells, unsigned count, unsigned columns,
                   float inner, float room, float gap, float *widths) {
    const float gaps = gap * (float)(columns - 1);
    if (!d->tracks) {
        float width = (inner - gaps) / (float)columns;
        if (inner < 0) {
            width = 0;
            for (unsigned i = 0; i < count; ++i) {
                const float w = taken(ui, cells[i].id, -1, VV_WIDE, room).w;
                width = fmaxf(width, (w - gap * (float)(cells[i].across - 1)) / (float)cells[i].across);
            }
            width = fminf(width, (room - gaps) / (float)columns);
        }
        for (unsigned i = 0; i < columns; ++i) widths[i] = fmaxf(0, width);
        return;
    }
    float used = gaps, weights = 0;
    for (unsigned i = 0; i < columns; ++i) {
        widths[i] = fmaxf(0, d->tracks[i]);
        if (d->tracks[i] < 0 && inner >= 0) weights -= d->tracks[i];
    }
    for (unsigned i = 0; i < count; ++i) {
        const unsigned c = cells[i].column;
        if (cells[i].across > 1 || d->tracks[c] > 0 || (d->tracks[c] < 0 && inner >= 0)) continue;
        widths[c] = fmaxf(widths[c], taken(ui, cells[i].id, -1, VV_WIDE, room).w);
    }
    for (unsigned i = 0; i < columns; ++i) used += widths[i];
    if (weights > 0)
        for (unsigned i = 0; i < columns; ++i)
            if (d->tracks[i] < 0) widths[i] = fmaxf(0, inner - used) * -d->tracks[i] / weights;
}

static float total(const float *sizes, unsigned first, unsigned count, float gap) {
    float sum = gap * (float)(count ? count - 1 : 0);
    for (unsigned i = 0; i < count; ++i) sum += sizes[first + i];
    return sum;
}

VividSize vv_grid(Vivid *ui, VividId id, VividRect inner, float room, VividRect clip, bool place) {
    const VividNode *d = &ui->nodes[id].desc;
    unsigned count = 0;
    for (VividId i = ui->nodes[id].first; i; i = ui->nodes[i].next)
        count += !ui->nodes[i].desc.absolute && ui->nodes[i].desc.layer <= 0;
    if (!count) return (VividSize){0, 0};
    unsigned columns = within(d->columns, 1, COLUMNS);
    if (!d->columns && d->rows) columns = within((count + d->rows - 1) / d->rows, 1, COLUMNS);
    const VividPoint gaps = vv_gaps(ui, id, inner.w, inner.h);
    const float gap_x = gaps.x, gap_y = gaps.y;
    Cell *cells = vv_alloc(&ui->arena, count * sizeof(*cells));
    unsigned *open = vv_alloc(&ui->arena, columns * sizeof(*open));
    float *widths = vv_alloc(&ui->arena, columns * sizeof(*widths));
    if (!cells || !open || !widths) { ui->overflow = true; return (VividSize){0, 0}; }
    memset(open, 0, columns * sizeof(*open));
    unsigned rows = assign(ui, ui->nodes[id].first, columns, cells, open);
    rows = within(d->rows, rows, ROWS);
    float *heights = vv_alloc(&ui->arena, rows * sizeof(*heights));
    if (!heights) { ui->overflow = true; return (VividSize){0, 0}; }
    memset(heights, 0, rows * sizeof(*heights));
    tracks(ui, d, cells, count, columns, inner.w, inner.w >= 0 ? inner.w : room, gap_x, widths);
    if (inner.h == VV_WIDE) return (VividSize){total(widths, 0, columns, gap_x), 0};
    for (unsigned pass = 0; pass < 2; ++pass)
        for (unsigned i = 0; i < count; ++i) {
            const Cell *c = &cells[i];
            if ((c->down > 1) != (pass == 1)) continue;
            const float w = total(widths, c->column, c->across, gap_x);
            const float h = taken(ui, c->id, w, -1, w).h;
            const float missing = h - total(heights, c->row, c->down, gap_y);
            if (missing > 0) heights[c->row + c->down - 1] += missing;
        }
    if (d->rows && inner.h >= 0 && d->role != VV_SCROLL) {
        const float spare = inner.h - total(heights, 0, rows, gap_y);
        if (spare > 0) for (unsigned i = 0; i < rows; ++i) heights[i] += spare / (float)rows;
    }
    const VividSize size = {total(widths, 0, columns, gap_x), total(heights, 0, rows, gap_y)};
    if (!place) return size;
    float *starts = vv_alloc(&ui->arena, rows * sizeof(*starts));
    if (!starts) { ui->overflow = true; return size; }
    float top = 0;
    for (unsigned i = 0; i < rows; ++i) { starts[i] = top; top += heights[i] + gap_y; }
    for (unsigned i = 0; i < count; ++i) {
        const Cell *c = &cells[i];
        settle(ui, c->id, (VividRect){inner.x + total(widths, 0, c->column, gap_x) + (c->column ? gap_x : 0),
                                      inner.y + starts[c->row], total(widths, c->column, c->across, gap_x),
                                      total(heights, c->row, c->down, gap_y)}, clip);
    }
    return size;
}
