#include "ai.h"
#include <vivid/kit/button.h>
#include <vivid/kit/choice.h>

enum { HOTTEST = 2, LONGEST = 4096, USUAL = 1024, STEP = 256 };
typedef struct { VvWire wire; uint64_t tokens, ceiling; } Change;

uint64_t vivid_modelsettings_tokens(double wanted, uint64_t ceiling) {
    if (!ceiling) ceiling = LONGEST;
    if (!(wanted >= 1) || !isfinite(wanted)) return 1;
    return wanted >= (double)ceiling ? ceiling : (uint64_t)(wanted + 0.5);
}

static void send(Vivid *ui, const VvWire *from, int64_t which, double value) {
    VvWire wire = *from;
    wire.index = which;
    vv_send(ui, &wire, (VividEvent){.kind = VV_CHANGE, .value = (float)value, .data = &value});
}

static bool warm(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind == VV_CHANGE && e->data)
        send(ui, &((const Change *)context)->wire, VV_MODEL_TEMPERATURE,
            fmin(fmax(*(const double *)e->data, 0), HOTTEST));
    return e->kind == VV_CHANGE;
}

static bool length(Vivid *ui, const VividEvent *e, void *context) {
    const Change *c = context;
    if (e->kind == VV_CHANGE && e->data)
        send(ui, &c->wire, VV_MODEL_TOKENS, (double)vivid_modelsettings_tokens(*(const double *)e->data,
            c->ceiling));
    return e->kind == VV_CHANGE;
}

static bool nudge(Vivid *ui, const VividEvent *e, void *context) {
    const Change *c = context;
    if (e->kind == VV_PRESS)
        send(ui, &c->wire, VV_MODEL_TOKENS,
            (double)vivid_modelsettings_tokens((double)c->tokens + (double)(e->index * STEP), c->ceiling));
    return e->kind == VV_PRESS;
}

VividId vivid_modelsettings(Vivid *ui, VividId parent, VividModelSettings p) {
    const VividKey key = VV_KEYED(ui, parent, p, "Model settings");
    const uint64_t ceiling = p.ceiling ? p.ceiling : LONGEST;
    const double warmth = isfinite(p.temperature) ? fmin(fmax(p.temperature, 0), HOTTEST) : 1;
    const uint64_t tokens = vivid_modelsettings_tokens((double)(p.max_tokens ? p.max_tokens : USUAL),
        ceiling);
    Change *made = vivid_copy(ui, &(Change){VV_WIRE(key, p), tokens, ceiling}, sizeof(*made));
    if (!made) return VV_NONE;
    char figure[VV_DECIMAL];
    vv_decimal_text(figure, warmth, 2, true);
    VividNode n = {.gap = 12, .align = VV_STRETCH};
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    const VividScale size = p.size ? p.size : VV_SM;
    vivid_valueslider(ui, box, (VividValueSlider){.label = "Temperature",
        .id = vivid_subkey(key, "temperature"), .value = warmth, .max = HOTTEST, .step = 0.05,
        .display = figure, .note = "Lower is more predictable, and higher is more varied.", .size = size,
        .on = warm, .context = made, .disabled = p.disabled});
    const VividId row = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_ALIGN_END, .gap = 6);
    vivid_numberinput(ui, row, (VividNumberInput){.label = "Max tokens", .id = vivid_subkey(key, "tokens"),
        .width = VV_FLEX(1), .value = (double)tokens, .min = 1, .max = (double)ceiling, .step = STEP,
        .whole = true, .no_steppers = true, .size = size, .on = length, .context = made,
        .disabled = p.disabled});
    const float side = vv_metrics(size).height;
    for (int by = -1; by <= 1; by += 2)
        vivid_actionicon(ui, row, (VividActionIcon){.icon = by < 0 ? "minus" : "plus",
            .label = by < 0 ? "Fewer tokens" : "More tokens",
            .id = vivid_subkey(key, by < 0 ? "less" : "more"), .index = by, .size = size,
            .variant = VV_NEUTRAL, .width = side, .height = side, .on = nudge, .context = made,
            .disabled = p.disabled || (by < 0 ? tokens <= 1 : tokens >= ceiling)});
    return box;
}
