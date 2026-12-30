#include "choice.h"

static const char star[] =
    "M11.525 2.295a.53.53 0 0 1 .95 0l2.31 4.679a2.123 2.123 0 0 0 1.595 1.16l5.166.756a.53.53 0 0 1 .294.904"
    "l-3.736 3.638a2.123 2.123 0 0 0-.611 1.878l.882 5.14a.53.53 0 0 1-.771.56l-4.618-2.428a2.122 2.122 0 0 0-1.973 0"
    "L6.396 21.01a.53.53 0 0 1-.77-.56l.881-5.139a2.122 2.122 0 0 0-.611-1.879L2.16 9.795a.53.53 0 0 1 .294-.906"
    "l5.165-.755a2.122 2.122 0 0 0 1.597-1.16z";
enum { MOST = 20, PARTS = 10, GAP = 2 };

typedef struct { VividPath *path; float hover; bool over; } Stars;
typedef struct {
    VvWire wire;
    Stars *stars;
    float value, side;
    unsigned count, parts;
    bool clearable;
    VividColor on, off;
} Rate;

static void drop(void *state) { vivid_path_free(((Stars *)state)->path); }

static void paint(Vivid *ui, VividRect r, void *context) {
    const Rate *p = context;
    const float shown = p->stars->over ? p->stars->hover : p->value, scale = p->side / 24;
    for (unsigned i = 0; i < p->count; ++i) {
        const VividPoint at = {r.x + (float)i * (p->side + GAP), r.y};
        const float part = vv_clamp(shown - (float)i, 0, 1);
        if (part < 1) vivid_draw_fill(ui, p->stars->path, at, scale, false, p->off);
        if (part <= 0) continue;
        if (part < 1) vivid_draw_clip(ui, (VividRect){at.x, at.y, (2 + 20 * part) * scale, p->side});
        vivid_draw_fill(ui, p->stars->path, at, scale, false, p->on);
        if (part < 1) vivid_draw_unclip(ui);
    }
}

static float under(const Rate *p, float x) {
    const float pitch = p->side + GAP;
    const float whole = vv_clamp(floorf(x / pitch), 0, (float)p->count - 1);
    const float part = vv_clamp((x - whole * pitch) / p->side, 0, 1);
    return whole + fmaxf(1, ceilf(part * (float)p->parts - 0.001f)) / (float)p->parts;
}

static void rate(Vivid *ui, const Rate *p, float to) {
    to = vv_clamp(to, 0, (float)p->count);
    if (to != p->value) vv_send(ui, &p->wire, (VividEvent){.kind = VV_CHANGE, .value = to});
}

static float step(const Rate *p, int by) {
    const float at = p->value * (float)p->parts, slack = 0.001f;
    return ((by < 0 ? ceilf(at - slack) : floorf(at + slack)) + (float)by) / (float)p->parts;
}

static bool keys(Vivid *ui, const Rate *p, const VividEvent *e) {
    const float least = p->clearable ? 0 : 1 / (float)p->parts;
    if (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) return false;
    switch (e->keyboard) {
        case VV_LEFT: case VV_DOWN: rate(ui, p, fmaxf(least, step(p, -1))); return true;
        case VV_RIGHT: case VV_UP: rate(ui, p, step(p, 1)); return true;
        case VV_HOME: rate(ui, p, least); return true;
        case VV_END: rate(ui, p, (float)p->count); return true;
        case VV_BACKSPACE: case VV_DELETE: if (p->clearable) rate(ui, p, 0); return p->clearable;
        default: return false;
    }
}

static bool event(Vivid *ui, const VividEvent *e, void *context) {
    const Rate *p = context;
    VividRect r;
    if (!vivid_rect(ui, p->wire.key, &r)) return false;
    switch (e->kind) {
        case VV_POINTER_MOVE: {
            const float to = under(p, e->x - r.x);
            if (p->stars->over && p->stars->hover == to) return false;
            p->stars->hover = to;
            p->stars->over = true;
            return true;
        }
        case VV_HOVER:
            if (e->value > 0 || !p->stars->over) return false;
            p->stars->over = false;
            return true;
        case VV_POINTER_DOWN: return e->button == VV_PRIMARY;
        case VV_POINTER_UP: {
            if (e->button != VV_PRIMARY) return false;
            if (e->x < r.x || e->x >= r.x + r.w || e->y < r.y || e->y >= r.y + r.h) return true;
            const float to = under(p, e->x - r.x);
            p->stars->over = false;
            rate(ui, p, to == p->value && p->clearable ? 0 : to);
            return true;
        }
        case VV_KEY_DOWN: return keys(ui, p, e);
        case VV_TEXT_INPUT:
            if (e->text && e->text[0] >= '0' && e->text[0] <= '9' && !e->text[1]) {
                const float to = (float)(e->text[0] - '0');
                if (to > 0 || p->clearable) rate(ui, p, to);
                return true;
            }
            return false;
        default: return false;
    }
}

VividId vivid_rating(Vivid *ui, VividId parent, VividRating p) {
    static const float sides[] = {14, 18, 22, 28, 36};
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Rating");
    Stars *stars = vivid_state(ui, vivid_subkey(key, "stars"), sizeof(Stars), drop);
    if (!stars) return VV_NONE;
    if (!stars->path) {
        if (!(stars->path = vivid_path())) return VV_NONE;
        vivid_path_svg(stars->path, star);
    }
    Rate made = {
        .wire = VV_WIRE(key, p), .stars = stars, .side = sides[vv_step(p.size, VV_MD)],
        .clearable = p.clearable, .count = !p.count ? 5 : p.count > MOST ? MOST : p.count,
        .parts = !p.fractions ? 1 : p.fractions > PARTS ? PARTS : p.fractions,
        .on = vv_solid(t, vv_or(p.color, VV_YELLOW)),
        .off = vivid_mix(t->surface, t->text, t->dark ? 0.24f : 0.2f),
    };
    made.value = p.value > 0 ? fminf(p.value, (float)made.count) : 0;
    const bool still = p.readonly || p.disabled;
    if (still) stars->over = false;
    Rate *copy = vivid_copy(ui, &made, sizeof(made));
    if (!copy) return VV_NONE;
    VividNode n = {
        .role = VV_SLIDER, .id = key, .label = p.label ? p.label : "Rating", .value = made.value,
        .width = (float)made.count * (made.side + GAP) - GAP, .height = made.side, .rigid = true, .radius = 4,
        .disabled = p.disabled, .fade = p.disabled ? 0.5f : 0, .paint = paint, .paint_context = copy,
        .ring = t->primary, .focusable = !p.readonly, .handler = still ? NULL : event,
        .context = still ? NULL : copy, .cursor = still ? VV_CURSOR_AUTO : VV_CURSOR_POINTER,
    };
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}
