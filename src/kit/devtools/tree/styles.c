#include "tree.h"

static const char *const flows[] = {"column", "row", "grid", "overlay"};
static const char *const aligns[] = {"start", "center", "end", "stretch", "between",
    "around", "evenly", "baseline"};
static const char *const selves[] = {"auto", "start", "center", "end", "stretch", "baseline"};
static const char *const text_aligns[] = {"start", "center", "end"};
static const char *const fits[] = {"fill", "contain", "cover", "down", "none"};
static const char *const hits[] = {"auto", "block", "block_press", "none"};
static const char *const areas[] = {"none", "drag", "close", "minimize", "zoom"};
static const char *const anchors[] = {
    "below_start", "below", "below_end", "above_start", "above", "above_end", "after_start", "after",
        "after_end", "before_start", "before", "before_end", "centered", "at_point"};
static const char *const cursors[] = {
    "auto", "arrow", "text", "crosshair", "grabbing", "grab", "pointer", "west", "east", "eastwest", "north",
        "south", "northsouth", "nesw", "nwse", "column", "row", "vertical_text", "forbidden", "alias",
        "copy", "menu", "none"};

#define VV_WORD(facts, name, words, value) word((facts), (name), (words), sizeof(words) / sizeof(*(words)), (unsigned)(value))
static void word(VvFacts *f, const char *name, const char *const *words, size_t count, unsigned value) {
    if (value && value < count) vv_dev_fact(f, name, "%s", words[value]);
}

static void flag(VvFacts *f, const char *name, bool on) { if (on) vv_dev_fact(f, name, "true"); }

static void length(VvFacts *f, const char *name, float v) {
    char text[VV_DECIMAL];
    if (v == VV_FILL) vv_dev_fact(f, name, "fill");
    else if (v < 0) vv_dev_fact(f, name, "flex(%s)", vv_dev_short(text, -v));
    else vv_dev_fact_number(f, name, v);
}

static void point(VvFacts *f, const char *name, float x, float y) {
    char a[VV_DECIMAL], b[VV_DECIMAL];
    if (x != 0 || y != 0) vv_dev_fact(f, name, "%s %s", vv_dev_short(a, x), vv_dev_short(b, y));
}

static void corners(VvFacts *f, VividCorners c) {
    vv_dev_fact_edges(f, "corners", (VividEdges){c.top_left, c.top_right, c.bottom_right, c.bottom_left});
}

static void share(VvFacts *f, const VividShare *s) {
    vv_dev_fact_edges(f, "share.pad", s->pad);
    vv_dev_fact_edges(f, "share.margin", s->margin);
    vv_dev_fact_number(f, "share.row_gap", s->row_gap);
    vv_dev_fact_number(f, "share.column_gap", s->column_gap);
    vv_dev_fact_number(f, "share.min_width", s->min_width);
    vv_dev_fact_number(f, "share.max_width", s->max_width);
    vv_dev_fact_number(f, "share.min_height", s->min_height);
    vv_dev_fact_number(f, "share.max_height", s->max_height);
    vv_dev_fact_number(f, "share.basis", s->basis);
}

static void look(VvFacts *f, const VividLook *l) {
    if (l->shadow_count) vv_dev_fact(f, "look.shadows", "%u", (unsigned)l->shadow_count);
    vv_dev_fact_number(f, "look.gradient_start", l->gradient_start);
    vv_dev_fact_number(f, "look.gradient_end", l->gradient_end);
    flag(f, "look.oklab", l->oklab);
    vv_dev_fact_number(f, "look.hatch_gap", l->hatch_gap);
    point(f, "look.zoom", l->zoom.x, l->zoom.y);
}

static void layout(VvFacts *f, const VividNode *d) {
    if (d->role == VV_GROUP || d->flow)
        vv_dev_fact(f, "flow", "%s", (unsigned)d->flow < 4 ? flows[d->flow] : flows[0]);
    flag(f, "hidden", d->hidden);
    flag(f, "absolute", d->absolute);
    vv_dev_fact_number(f, "x", d->x);
    vv_dev_fact_number(f, "y", d->y);
    vv_dev_fact_number(f, "x_fraction", d->x_fraction);
    vv_dev_fact_number(f, "y_fraction", d->y_fraction);
    if (d->layer) vv_dev_fact(f, "layer", "%d", d->layer);
    if (d->layer > 0)
        vv_dev_fact(f, "anchor", "%s", (unsigned)d->anchor < VV_AT_POINT + 1 ? anchors[d->anchor] : "");
    vv_dev_fact_number(f, "anchor_gap", d->anchor_gap);
    flag(f, "match_width", d->match_width);
    length(f, "width", d->width);
    length(f, "height", d->height);
    vv_dev_fact_number(f, "width_fraction", d->width_fraction);
    vv_dev_fact_number(f, "height_fraction", d->height_fraction);
    vv_dev_fact_number(f, "min_width", d->min_width);
    vv_dev_fact_number(f, "max_width", d->max_width);
    vv_dev_fact_number(f, "min_height", d->min_height);
    vv_dev_fact_number(f, "max_height", d->max_height);
    vv_dev_fact_number(f, "aspect", d->aspect);
    vv_dev_fact_number(f, "grow", d->grow);
    flag(f, "rigid", d->rigid);
    vv_dev_fact_edges(f, "margin", d->margin);
    vv_dev_fact_number(f, "padding", d->padding);
    vv_dev_fact_edges(f, "pad", d->pad);
    VV_WORD(f, "align", aligns, d->align);
    VV_WORD(f, "justify", aligns, d->justify);
    VV_WORD(f, "self", selves, d->self);
    flag(f, "wrap", d->wrap);
    flag(f, "wrap_reverse", d->wrap_reverse);
    VV_WORD(f, "lines", aligns, d->lines);
    flag(f, "reverse", d->reverse);
    vv_dev_fact_number(f, "gap", d->gap);
    vv_dev_fact_number(f, "row_gap", d->row_gap);
    vv_dev_fact_number(f, "column_gap", d->column_gap);
    point(f, "shift", d->shift.x, d->shift.y);
    if (d->columns) vv_dev_fact(f, "columns", "%u", d->columns);
    if (d->rows) vv_dev_fact(f, "rows", "%u", d->rows);
    if (d->column) vv_dev_fact(f, "column", "%u", d->column);
    if (d->row) vv_dev_fact(f, "row", "%u", d->row);
    if (d->column_span) vv_dev_fact(f, "column_span", "%u", d->column_span);
    if (d->row_span) vv_dev_fact(f, "row_span", "%u", d->row_span);
    flag(f, "clip", d->clip);
    flag(f, "clip_x", d->clip_x);
    flag(f, "clip_y", d->clip_y);
    if (d->share) share(f, d->share);
}

static void paint(VvFacts *f, const VividNode *d) {
    vv_dev_fact_color(f, "fill", d->fill);
    if (d->use_gradient) vv_dev_fact_color(f, "gradient", d->gradient);
    vv_dev_fact_number(f, "gradient_angle", d->gradient_angle);
    vv_dev_fact_number(f, "hatch", d->hatch);
    vv_dev_fact_number(f, "border", d->border);
    vv_dev_fact_edges(f, "borders", d->borders);
    vv_dev_fact_color(f, "outline", d->outline);
    flag(f, "dashed", d->dashed);
    vv_dev_fact_number(f, "radius", d->radius);
    corners(f, d->corners);
    vv_dev_fact_number(f, "shadow", d->shadow);
    point(f, "shadow_offset", d->shadow_x, d->shadow_y);
    vv_dev_fact_number(f, "spread", d->spread);
    if (d->shadow > 0) vv_dev_fact_color(f, "shade", d->shade);
    vv_dev_fact_number(f, "fade", d->fade);
    vv_dev_fact_number(f, "turn", d->turn);
    flag(f, "gray", d->gray);
    VV_WORD(f, "fit", fits, d->fit);
    flag(f, "tint", d->tint);
    flag(f, "paint", d->paint != NULL);
    if (d->look) look(f, d->look);
}

static void words(VvFacts *f, const VividNode *d) {
    vv_dev_fact_color(f, "ink", d->ink);
    if (d->font) vv_dev_fact(f, "font", "%s", d->font);
    vv_dev_fact_number(f, "font_size", d->font_size);
    if (d->weight) vv_dev_fact(f, "weight", "%u", d->weight);
    flag(f, "bold", d->bold);
    flag(f, "italic", d->italic);
    flag(f, "underline", d->underline);
    flag(f, "strike", d->strike);
    vv_dev_fact_number(f, "line_height", d->line_height);
    VV_WORD(f, "text_align", text_aligns, d->text_align);
    if (d->max_lines) vv_dev_fact(f, "max_lines", "%u", d->max_lines);
    flag(f, "ellipsis", d->ellipsis);
    if (d->span_count) vv_dev_fact(f, "spans", "%zu", d->span_count);
}

void vv_dev_styles_read(VvFacts *f, const VividNode *d) {
    layout(f, d);
    paint(f, d);
    words(f, d);
    VV_WORD(f, "cursor", cursors, d->cursor);
    VV_WORD(f, "hit", hits, d->hit);
    VV_WORD(f, "area", areas, d->area);
    vv_dev_fact_color(f, "ring", d->ring);
    flag(f, "no_ring", d->no_ring);
}
