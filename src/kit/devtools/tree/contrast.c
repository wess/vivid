#include "tree.h"

typedef struct { VividColor color; bool known; } Ground;
typedef struct {
    Ground ground;
    struct { VividRect rect; Ground ground; bool live; } cover;
    float fade;
    bool disabled;
} Level;

static Ground lay(Ground g, const VividNode *d) {
    if (d->image.generation) return (Ground){0};
    VividColor fill = d->use_gradient ? vivid_mix(d->fill, d->gradient, 0.5f) : d->fill;
    if (fill.a <= 0) return g;
    const float a = fill.a;
    fill.a = 1;
    if (a >= 0.95f) return (Ground){fill, true};
    return (Ground){vivid_mix(g.color, fill, a), g.known};
}

static bool large(const VividNode *d) {
    const float size = vv_font_size(d);
    return size >= 24 || (size >= 18.66f && (d->bold || d->weight >= 700));
}

static float worst(const VividNode *d, VividColor behind, float shown) {
    float least = 21;
    for (size_t i = 0; i <= d->span_count && i < 64; ++i) {
        const VividSpan *s = i ? &d->spans[i - 1] : NULL;
        VividColor ink = s && s->ink.a > 0 ? s->ink : d->ink, ground = behind;
        if (s && s->fill.a > 0) ground = vivid_mix(behind, vivid_alpha(s->fill, 1), s->fill.a);
        const float a = ink.a * shown;
        if (a < 0.05f) continue;
        ink.a = 1;
        least = vv_min(least, vivid_contrast(vivid_mix(ground, ink, vv_min(a, 1)), ground));
    }
    return least;
}

static void check(VvTree *t, uint32_t i, const VividNode *d, Ground g, float fade) {
    char have[VV_DECIMAL];
    const float need = large(d) ? 3 : 4.5f, ratio = worst(d, g.color, fade);
    if (ratio >= need - 0.005f) return;
    vv_dev_finding(t, VV_DEV_RULE_CONTRAST, ratio < 3 ? VV_DEV_SEVERE : VV_DEV_CAUTION, i,
        "%s:1 against the fill behind it, below %s:1", vv_dev_short(have, floorf(ratio * 100) / 100),
        need > 3 ? "4.5" : "3");
}

void vv_dev_audit_contrast(VvTree *t, const Vivid *ui) {
    Level *levels = calloc(VV_DEPTH + 2, sizeof(*levels));
    if (!levels) return;
    levels[0] = (Level){.ground = {ui->app.clear, ui->app.clear.a >= 0.95f}, .fade = 1};
    for (uint32_t i = 1; i < t->count; ++i) {
        const VvElement *e = &t->items[i];
        const VividNode *d = &ui->nodes[t->ids[i]].desc, *in = &ui->nodes[ui->nodes[t->ids[i]].parent].desc;
        if (e->depth > VV_DEPTH + 1) continue;
        Level *up = &levels[e->depth - 1], *l = &levels[e->depth];
        const VividPoint middle = {e->rect.x + e->rect.w / 2, e->rect.y + e->rect.h / 2};
        Ground behind = e->layer > 0 ? (Ground){0} : up->ground;
        if (e->layer <= 0 && up->cover.live && vv_inside(up->cover.rect, middle.x, middle.y))
            behind = up->cover.ground;
        *l = (Level){.ground = lay(behind, d), .fade = up->fade * (1 - vv_clamp(d->fade, 0, 1)),
            .disabled = up->disabled || d->disabled};
        if ((in->flow == VV_OVERLAY || d->absolute) && (d->fill.a >= 0.95f || d->image.generation)) {
            up->cover.rect = e->rect;
            up->cover.ground = l->ground;
            up->cover.live = true;
        }
        if (e->seen && !l->disabled && l->ground.known && e->words && d->ink.a > 0)
            check(t, i, d, l->ground, l->fade);
    }
    free(levels);
}
