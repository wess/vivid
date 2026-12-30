#include "../code/highlight.h"
#include "view.h"

VvMarkStyle vv_mark_style(const Vivid *ui, float em, VividColor accent, VividColor ink) {
    const VividTheme *t = vivid_theme(ui);
    const VividColor code = vv_code_fill(t), text = vv_or(ink, t->text),
        yellow = t->palette[VV_HUE_YELLOW][t->dark ? 5 : 3];
    const VividColor grounds[] = {t->body, t->surface, code};
    const float tint = t->dark ? 0.35f : 0.45f;
    const VividColor lit[] = {vivid_mix(t->body, yellow, tint), vivid_mix(t->surface, yellow, tint), code};
    return (VvMarkStyle){
        .ink = text, .dimmed = vv_legible(t->dimmed, grounds, 3), .border = t->border,
        .accent = vv_solid(t, accent),
        .link = vv_legible(vv_surface(t, accent, VV_TRANSPARENT).ink, grounds, 3),
        .code = code, .marked = vivid_alpha(yellow, tint), .marked_ink = vv_legible(text, lit, 3),
        .font = vv_face(t), .mono = vv_mono(t), .em = em,
    };
}

VvMarkSize vv_mark_size(unsigned level) {
    static const VvMarkSize sizes[] = {
        {1, 1.6f, 0, 0}, {1.6f, 1.3f, 0.7f, 0.3f}, {1.45f, 1.3f, 0.6f, 0.25f}, {1.28f, 1.3f, 0.5f, 0.2f},
        {1.15f, 1.3f, 0.4f, 0.15f}, {1.05f, 1.3f, 0.35f, 0.1f}, {0.95f, 1.3f, 0.35f, 0.1f},
    };
    return sizes[level < 7 ? level : 0];
}

VividSpan vv_mark_span(const VvMarkStyle *s, const VvRun *run, size_t start, size_t end) {
    VividSpan span = {.start = start, .end = end, .bold = run->flags & VV_IS_BOLD,
        .italic = run->flags & VV_IS_ITALIC, .strike = run->flags & VV_IS_STRIKE, .line = s->dimmed};
    if (run->flags & VV_IS_MARKED) { span.fill = s->marked; span.ink = s->marked_ink; }
    if (run->flags & VV_IS_CODE) { span.font = s->mono; span.fill = s->code; span.code = true; }
    if (run->flags & VV_IS_LINK) {
        span.line = s->link;
        span.underline = true;
        if (!(run->flags & VV_IS_MARKED)) span.ink = s->link;
    }
    return span;
}

float vv_mark_number(uint32_t number, float em) {
    unsigned digits = 1;
    for (; number >= 10; number /= 10) digits++;
    return em * fmaxf(1.5f, 0.62f * (float)(digits + 1));
}

void vv_mark_box(Vivid *ui, VividRect r, bool checked, const VvMarkStyle *s) {
    const float radius = fminf(4, r.w / 4);
    if (!checked) {
        vivid_draw_quad(ui, (VividQuad){.rect = r, .radius = radius, .border = 1.5f,
            .outline = vivid_mix(s->border, s->dimmed, 0.6f)});
        return;
    }
    vivid_draw_rect(ui, r, s->accent, radius);
    const VividPoint check[] = {{r.x + r.w * 0.25f, r.y + r.h * 0.52f}, {r.x + r.w * 0.43f, r.y + r.h * 0.7f},
        {r.x + r.w * 0.76f, r.y + r.h * 0.32f}};
    vivid_draw_polyline(ui, check, 3, fmaxf(1.5f, r.w / 9), vv_readable(s->accent));
}

void vv_mark_bullet(Vivid *ui, VividPoint center, const VvMarkStyle *s) {
    vivid_draw_circle(ui, center, fmaxf(4, s->em * 0.36f) / 2, s->dimmed);
}
