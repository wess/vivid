#include "surface.h"

enum { DOTS = 12 };

typedef struct { VvWire wire; int64_t at, count; bool wrap; } Deck;
typedef struct { Deck deck; int64_t to; } Jump;
typedef struct { double next; int64_t at; int side; bool begun; } Clock;
typedef struct { const Deck *deck; Clock *clock; float every; bool wait; } Play;

static int64_t step(const Deck *d, int by) {
    const int64_t to = d->at + by;
    return to < 0 ? d->wrap ? d->count - 1 : 0 : to >= d->count ? d->wrap ? 0 : d->count - 1 : to;
}

static void go(Vivid *ui, const Deck *d, int64_t to) {
    if (to == d->at || to < 0 || to >= d->count) return;
    vv_send(ui, &d->wire, (VividEvent){.kind = VV_CHANGE, .index = to, .value = (float)to});
}

static bool press(Vivid *ui, const VividEvent *e, void *context) {
    const Jump *j = context;
    if (e->kind != VV_PRESS) return false;
    go(ui, &j->deck, j->to);
    return true;
}

static bool key(Vivid *ui, const VividEvent *e, void *context) {
    const Deck *d = context;
    if (e->kind != VV_KEY_DOWN || (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER | VV_SHIFT))) return false;
    switch (e->keyboard) {
        case VV_LEFT: go(ui, d, step(d, -1)); return true;
        case VV_RIGHT: go(ui, d, step(d, 1)); return true;
        case VV_HOME: go(ui, d, 0); return true;
        case VV_END: go(ui, d, d->count - 1); return true;
        default: return false;
    }
}

static void play(Vivid *ui, VividRect bounds, void *context) {
    const Play *p = context;
    const VividRect seen = vv_intersect(bounds, vv_paint_clip(ui));
    const double now = vivid_time(ui);
    if (p->wait || !(seen.w > 0 && seen.h > 0)) { p->clock->next = 0; return; }
    if (p->clock->next <= 0) p->clock->next = now + p->every;
    if (now < p->clock->next) { vivid_animate_at(ui, p->clock->next); return; }
    p->clock->next = 0;
    go(ui, p->deck, step(p->deck, 1));
    vivid_animate_at(ui, now + p->every);
}

static void arrow(Vivid *ui, VividId stage, const Deck *d, int by) {
    const int64_t to = step(d, by);
    if (to == d->at) return;
    const Jump made = {*d, to};
    const VividId id = vv_disc(ui, VV_NODE(ui, stage, .absolute = true, .rigid = true, .y_fraction = 0.5f,
        .x_fraction = by > 0 ? 1 : 0, .x = by > 0 ? -8 : 8),
        vivid_subkey(d->wire.key, by > 0 ? "next" : "previous"), by > 0 ? "chevron-right" : "chevron-left",
        by > 0 ? "Next slide" : "Previous slide", 28);
    if (id == VV_NONE) return;
    ui->nodes[id].desc.handler = press;
    ui->nodes[id].desc.context = vivid_copy(ui, &made, sizeof(made));
}

static void dots(Vivid *ui, VividId box, const Deck *d) {
    const VividTheme *t = vivid_theme(ui);
    const VividId row = VV_NODE(ui, box, .flow = VV_ROW, .justify = VV_CENTER,
        .align = VV_CENTER, .wrap = true);
    if (d->count > DOTS) {
        vivid_node(ui, row,
            vv_line(t, vivid_format(ui, "%lld / %lld", (long long)d->at + 1, (long long)d->count),
            t->text_size[0], t->dimmed));
        return;
    }
    for (int64_t i = 0; i < d->count; ++i) {
        const Jump made = {*d, i};
        const VividKey dot = vivid_indexkey(d->wire.key, (uint64_t)i);
        const bool on = i == d->at;
        const VividId id = VV_NODE(ui, row, .role = VV_BUTTON, .id = dot,
            .label = vivid_format(ui, "Slide %lld", (long long)i + 1), .pad = {8, 8, 8, 8}, .focusable = true,
            .tab_index = VV_KEEP_FOCUS, .checked = on, .handler = press,
            .context = vivid_copy(ui, &made, sizeof(made)));
        VV_NODE(ui, id, .width = on ? 18 : 8, .height = 8, .radius = 4,
                .fill = on ? t->primary : vivid_key_hovered(ui, dot) ? t->dimmed : t->border);
    }
}

VividId vivid_carousel(Vivid *ui, VividId parent, VividCarousel p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey own = VV_KEYED(ui, parent, p, p.label ? p.label : "carousel");
    Deck deck = {VV_WIRE(own, p), 0, p.count > 0 ? p.count : 0, !p.no_wrap};
    deck.at = p.index < 0 || !deck.count ? 0 : p.index >= deck.count ? deck.count - 1 : p.index;
    deck.wire.index = 0;
    const Deck *kept = vivid_copy(ui, &deck, sizeof(deck));
    Clock *clock = vivid_state(ui, vivid_subkey(own, "clock"), sizeof(*clock), NULL);
    const bool live = !p.disabled && kept && deck.count > 1;
    if (clock && clock->begun && clock->at != deck.at) {
        clock->side = deck.at > clock->at ? 1 : -1;
        clock->next = 0;
    }
    if (clock) { clock->at = deck.at; clock->begun = true; }

    VividNode n = {.id = own, .label = p.label, .align = VV_STRETCH, .width = VV_FILL, .height = 220};
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    VividNode stage = {.id = vivid_subkey(own, "stage"), .label = p.label ? p.label : "Slides", .clip = true,
        .height = VV_FILL, .min_height = 40, .radius = vv_corner(t, p.radius), .border = 1,
        .outline = t->border, .fill = t->surface, .align = VV_STRETCH, .ring = t->primary, .focusable = live,
        .handler = live ? key : NULL, .context = (void *)kept};
    if (live && p.autoplay > 0 && clock) {
        const Play made = {kept, clock, fmaxf(p.autoplay, 0.25f), vivid_key_hovered(ui, own) ||
            vivid_focus_within(ui, own) || vivid_reduced_motion(ui)};
        stage.paint = play;
        stage.paint_context = vivid_copy(ui, &made, sizeof(made));
    }
    const VividId view = vivid_node(ui, box, stage);
    const float shown = clock &&
        clock->side ? vivid_enter(ui, vivid_indexkey(vivid_subkey(own, "enter"), (uint64_t)deck.at),
        0.2f, VV_EASE_OUT) : 1;
    const VividId slide = VV_NODE(ui, view, .height = VV_FILL, .align = VV_STRETCH,
        .fade = (1 - shown) * 0.8f, .shift = {clock ? (float)clock->side * 24 * (1 - shown) : 0, 0});
    if (live && !p.no_arrows) { arrow(ui, view, kept, -1); arrow(ui, view, kept, 1); }
    if (live && !p.no_dots) dots(ui, box, kept);
    return deck.count ? slide : VV_NONE;
}
