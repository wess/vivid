#include "slider.h"

static const VividSliderMark *marks(Vivid *ui, const VividSliderMark *from, size_t *count) {
    if (!from || !*count || *count > SIZE_MAX / sizeof(*from)) { *count = 0; return NULL; }
    VividSliderMark *copy = vivid_copy(ui, from, *count * sizeof(*from));
    if (!copy) { *count = 0; return NULL; }
    for (size_t i = 0; i < *count; ++i)
        if (copy[i].label) copy[i].label = vivid_copy(ui, copy[i].label, strlen(copy[i].label) + 1);
    return copy;
}

static const char *reading(Vivid *ui, const VvTrack *t, double value, const VvSliderLook *look) {
    char text[128];
    const unsigned places = vv_figure_places(t->step), start = vv_figure_places(t->min);
    vv_figure(text, sizeof(text), value, (VvFigure){.decimals = places > start ? places : start,
        .group = true, .prefix = look->prefix, .suffix = look->suffix});
    return vivid_format(ui, "%s", text);
}

static VividId slider_frame(Vivid *ui, VividId parent, VividNode box, VvTrack *t, VvSliderLook look) {
    static const struct { float thumb, bar; } sizes[] = {{12, 4}, {14, 5}, {16, 6}, {20, 8}, {24, 10}};
    const VividTheme *theme = vivid_theme(ui);
    const unsigned step = vv_step(look.size, VV_MD);
    vv_slider_settle(t);
    t->marks = marks(ui, t->marks, &t->mark_count);
    t->thumb = sizes[step].thumb;
    t->bar = sizes[step].bar;
    t->letters = theme->text_size[0];
    t->font = vv_face(theme);
    const float shown = look.disabled ? 0.5f : 1;
    t->accent = vivid_mix(theme->surface, vv_solid(theme, look.color), shown);
    t->rail = vivid_mix(theme->surface, theme->text, (theme->dark ? 0.16f : 0.1f) * shown);
    t->knob = theme->surface;
    t->ink = vivid_alpha(theme->dimmed, shown);
    t->ringed = -1;
    box.disabled = look.disabled;
    const VividId inner = vv_field(ui, parent, box, (VvField){.note = look.note});
    if (!look.label && look.no_value) return inner;
    const VividId head = VV_NODE(ui, inner, .flow = VV_ROW, .gap = 8, .align = VV_BASELINE);
    VividNode label = vv_line(theme, look.label ? look.label : "", theme->text_size[1],
        vivid_alpha(theme->text, shown));
    label.width = VV_FLEX(1);
    label.wrap = true;
    vivid_node(ui, head, label);
    if (look.no_value) return inner;
    const char *value = look.display ? look.display : reading(ui, t, t->high, &look);
    if (t->pair && !look.display)
        value = vivid_format(ui, "%s \u2013 %s", reading(ui, t, t->low, &look), value);
    vivid_node(ui, head, vv_line(theme, value, theme->text_size[0], t->ink));
    return inner;
}

static VividNode slider_node(VvSlider *s) {
    bool named = false;
    for (size_t i = 0; i < s->track.mark_count; ++i) named |= s->track.marks[i].label != NULL;
    return (VividNode){
        .id = s->wire.key, .height = s->track.thumb + 4 + (named ? 4 + ceilf(s->track.letters * 1.3f) : 0),
        .rigid = true, .disabled = s->wire.disabled, .handler = vv_slider_event, .context = s,
        .paint = vv_slider_paint, .paint_context = &s->track, .cursor = s->wire.disabled ? VV_CURSOR_AUTO :
        VV_CURSOR_POINTER, .no_ring = true,
        .value = (float)(s->track.max > s->track.min ? (s->track.high - s->track.min) /
        (s->track.max - s->track.min) : 0),
    };
}

VividId vivid_valueslider(Vivid *ui, VividId parent, VividValueSlider p) {
    VvSlider made = {VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : "Slider"), p), {.min = p.min,
        .max = p.max, .step = p.step, .high = p.value, .marks = p.marks, .mark_count = p.mark_count}};
    VividNode box = {.min_width = 80};
    VV_PLACE_INPUT(box, p);
    const VividId inner = slider_frame(ui, parent, box, &made.track, (VvSliderLook){
        .label = p.label, .note = p.note, .prefix = p.prefix, .suffix = p.suffix, .display = p.display,
        .no_value = p.no_value, .disabled = p.disabled, .color = p.color, .size = p.size});
    VvSlider *s = vivid_copy(ui, &made, sizeof(made));
    if (!s) return VV_NONE;
    if (vivid_key_focused(ui, made.wire.key) && vivid_focus_visible(ui)) s->track.ringed = 1;
    vv_slider_high(ui, s);
    VividNode n = slider_node(s);
    n.role = VV_SLIDER;
    n.label = VV_NAME(p);
    n.focusable = true;
    vivid_node(ui, inner, n);
    return inner;
}

VividId vivid_rangeslider(Vivid *ui, VividId parent, VividRangeSlider p) {
    VvSlider made = {VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : "Slider"), p),
        {.min = p.min, .max = p.max, .step = p.step, .gap = p.gap, .low = p.low, .high = p.high, .pair = true,
         .marks = p.marks, .mark_count = p.mark_count}};
    VividNode box = {.min_width = 80};
    VV_PLACE_INPUT(box, p);
    const VividId inner = slider_frame(ui, parent, box, &made.track, (VvSliderLook){
        .label = p.label, .note = p.note, .prefix = p.prefix, .suffix = p.suffix, .display = p.display,
        .no_value = p.no_value, .disabled = p.disabled, .color = p.color, .size = p.size});
    VvSlider *s = vivid_copy(ui, &made, sizeof(made));
    if (!s) return VV_NONE;
    const bool last = vv_slider_high(ui, s), visible = vivid_focus_visible(ui);
    VividNode n = slider_node(s);
    n.label = VV_NAME(p);
    const VividId track = vivid_node(ui, inner, n);
    const double span = s->track.max - s->track.min;
    for (int high = 0; high < 2; ++high) {
        const VividKey key = vv_slider_end(s, high);
        const float at = span > 0 ? (float)(((high ? s->track.high : s->track.low) - s->track.min) / span) :
            0;
        if (visible && vivid_key_focused(ui, key)) s->track.ringed = high;
        VV_NODE(ui, track, .role = VV_SLIDER, .id = key,
            .label = vivid_format(ui, "%s%s", VV_NAME(p) ? VV_NAME(p) : "", high ? " maximum" : " minimum"),
            .absolute = true, .x_fraction = at, .y = 2, .width = s->track.thumb, .height = s->track.thumb,
            .rigid = true, .focusable = true, .no_ring = true, .disabled = p.disabled,
            .tab_index = (high != 0) == last ? 0 : -1, .value = at);
    }
    return inner;
}
