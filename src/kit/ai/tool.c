#include "ai.h"
#include "../code/highlight.h"
#include <vivid/kit/feedback.h>
#include <vivid/kit/surface.h>

enum { SHOWN = 1 << 16, TALLEST = 280 };

static const struct { const char *name, *icon; VividColor color; } states[] = {
    [VV_TOOL_QUEUED] = {"Queued", "clock", {VV_TONE_DIMMED, 0, 0, -1}}, [VV_TOOL_RUNNING] = {"Running", NULL,
    {VV_TONE_INFO, 0, 0, -1}}, [VV_TOOL_DONE] = {"Done", "check", {VV_TONE_SUCCESS, 0, 0, -1}},
    [VV_TOOL_FAILED] = {"Failed", "circle-x", {VV_TONE_DANGER, 0, 0, -1}},
};

static size_t cut(const char *text, size_t bytes) {
    if (bytes <= SHOWN) return bytes;
    size_t end = SHOWN;
    while (end && text[end] != '\n') end--;
    if (end) return end;
    for (end = SHOWN; end && ((unsigned char)text[end] & 0xc0) == 0x80;) end--;
    return end;
}

static bool json(const char *text) {
    while (*text == ' ' || *text == '\n' || *text == '\t' || *text == '\r') text++;
    return *text == '{' || *text == '[';
}

static void part(Vivid *ui, VividId parent, VividKey key, const char *title, const char *text,
                 float size, bool failed) {
    const VividTheme *t = vivid_theme(ui);
    const VividColor ground = vv_code_fill(t);
    const size_t bytes = strlen(text), shown = cut(text, bytes);
    const VividLanguage language = !failed && json(text) ? VV_LANGUAGE_JSON : VV_LANGUAGE_NONE;
    const VividId box = VV_NODE(ui, parent, .gap = 2, .align = VV_STRETCH);
    vivid_node(ui, box, vv_line(t, title, t->text_size[0], t->dimmed));
    const VividId back = VV_NODE(ui, box, .fill = ground, .radius = vv_corner(t, VV_SM), .align = VV_STRETCH);
    const bool more = vivid_scroll_limit(ui, vivid_scrollarea_view(key)).y > 0.5f;
    const VividId view = vivid_scrollarea(ui, back, (VividScrollArea){.id = key, .label = title,
        .max_height = TALLEST, .focusable = more});
    const VividId lines = VV_NODE(ui, view, .pad = {6, 8, 6, 8}, .align = VV_STRETCH);
    const VividNode style = {.role = VV_LABEL, .font = vv_mono(t), .font_size = size * 0.92f,
        .line_height = 1.45f, .wrap = true, .ink = failed ? vv_legible(vv_ink(t, VV_DANGER), &ground, 1) :
        t->text};
    vv_code_text(ui, lines, language, vv_code_tokens(ui, language, text, shown), text, shown, style);
    if (shown < bytes)
        vivid_label(ui, box, (VividLabel){.text = vivid_format(ui, "Shows the first %zu KB of %zu KB.",
            shown / 1024, bytes / 1024), .size = VV_XS, .dimmed = true});
}

VividId vivid_toolcall(Vivid *ui, VividId parent, VividToolCall p) {
    const VividTheme *t = vivid_theme(ui);
    const char *name = p.name ? p.name : "Tool";
    const VividToolStatus status = (unsigned)p.status <= VV_TOOL_FAILED ? p.status : VV_TOOL_FAILED;
    const bool failed = status == VV_TOOL_FAILED, folds = p.expandable || p.arguments || p.result;
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, name), p);
    const float size = t->text_size[0], icon = size + 2;
    const VividColor ink = vv_ink(t, states[status].color);
    VividNode n = {.gap = 6, .align = VV_STRETCH, .pad = {4, 10, 4, 10},
        .radius = fminf(vv_corner(t, VV_SM), 16), .border = 1, .outline = failed ? ink : t->border,
        .fade = p.disabled ? 0.5f : 0};
    if (p.open && folds) n.pad.bottom = 10;
    VV_PLACE(n, p);
    const VividId card = vivid_node(ui, parent, n);
    const VividId head = vv_folder(ui, card, &wire,
        (VvFolder){.label = vivid_format(ui, "%s, %s", name, states[status].name),
        .open = p.open, .live = folds});
    if (head == VV_NONE) return head;
    if (states[status].icon) vv_icon(ui, head, states[status].icon, icon, ink);
    else
        vivid_loader(ui, head, (VividLoader){.label = states[status].name, .size = VV_XS,
            .color = states[status].color});
    vv_icon(ui, head, "wrench", icon, t->dimmed);
    VividNode words = vv_line(t, name, size, t->text);
    words.width = VV_FLEX(1);
    words.ellipsis = true;
    vivid_node(ui, head, words);
    if (p.meta) vivid_node(ui, head, vv_line(t, p.meta, size, t->dimmed));
    vivid_node(ui, head, vv_line(t, states[status].name, size, ink));
    if (folds && (p.action || p.on))
        vv_icon(ui, head, p.open ? "chevron-down" : "chevron-right", icon, t->dimmed);
    if (!p.open) return card;
    const float text = vv_letters(t, p.size, VV_SM);
    if (p.arguments)
        part(ui, card, vivid_subkey(wire.key, "arguments"), "Arguments", p.arguments, text, false);
    if (p.result)
        part(ui, card, vivid_subkey(wire.key, "result"), failed ? "Error" : "Result", p.result, text, failed);
    return card;
}
