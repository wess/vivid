#include "input.h"

enum { MOST = 32 };
typedef struct { uint32_t slots[MOST]; unsigned length, at; } Code;
typedef struct { VvWire wire; bool masked, digits; float cell; } Pin;

static void drop(void *state) { vivid_erase(state, sizeof(Code)); }

static Code *code(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "code"), sizeof(Code), drop);
}

static bool usable(uint32_t c, bool digits) {
    if (digits) return c >= '0' && c <= '9';
    return c > ' ' && c != 0x7f && !(c >= 0x80 && c <= 0xa0) && !(c >= 0x2000 && c <= 0x200f) &&
        c != 0x3000 && c != 0xfeff;
}

static unsigned filled(const Code *c) {
    unsigned n = 0;
    for (unsigned i = 0; i < c->length; ++i) n += c->slots[i] != 0;
    return n;
}

static Code read(const char *text, unsigned length, bool digits) {
    Code c = {.length = length};
    while (*text && c.at < length) {
        const uint32_t next = vv_utf8(&text);
        if (usable(next, digits)) c.slots[c.at++] = next;
    }
    c.at = c.at < length ? c.at : length - 1;
    return c;
}

static bool same(const Code *a, const Code *b) { return !memcmp(a->slots, b->slots, sizeof(a->slots)); }

static bool alike(const Code *a, const Code *b) {
    unsigned i = 0, j = 0;
    for (;; ++i, ++j) {
        while (i < a->length && !a->slots[i]) i++;
        while (j < b->length && !b->slots[j]) j++;
        if (i >= a->length || j >= b->length) return i >= a->length && j >= b->length;
        if (a->slots[i] != b->slots[j]) return false;
    }
}

static size_t join(const Code *c, char out[MOST * 4 + 1]) {
    size_t n = 0;
    for (unsigned i = 0; i < c->length; ++i) if (c->slots[i]) n += vv_encode(c->slots[i], out + n);
    out[n] = 0;
    return n;
}

static bool send(Vivid *ui, const Pin *p, const Code *c, bool changed) {
    char text[MOST * 4 + 1];
    const Code now = *c;
    bool taken = false;
    join(&now, text);
    ui->dirty = true;
    if (changed) taken = vv_send(ui, &p->wire, (VividEvent){.kind = VV_CHANGE, .text = text});
    if (filled(&now) == now.length)
        taken |= vv_send(ui, &p->wire, (VividEvent){.kind = VV_SUBMIT, .text = text});
    vivid_erase(text, sizeof(text));
    return taken;
}

static void told(Vivid *ui, const Pin *p, const Code *c, const VividEvent *e) {
    char text[MOST * 4 + 1];
    if (e->value <= 0 && vv_editmenu_shown(ui, p->wire.key)) return;
    join(c, text);
    vv_told(ui, &p->wire, *e, text);
    vivid_erase(text, sizeof(text));
}

static void type(Code *c, const char *text, bool digits) {
    while (*text) {
        const uint32_t next = vv_utf8(&text);
        if (!usable(next, digits)) continue;
        c->slots[c->at] = next;
        if (c->at + 1 < c->length) c->at++;
    }
}

static void backspace(Code *c) {
    if (!c->slots[c->at] && c->at) c->at--;
    c->slots[c->at] = 0;
}

static void copy(Vivid *ui, const Pin *p, const Code *c) {
    char text[MOST * 4 + 1];
    if (!p->masked && join(c, text)) vivid_clipboard_set(ui, text);
}

static bool key(Vivid *ui, const Pin *p, Code *c, const VividEvent *e) {
    const unsigned held = e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    if (vv_pastes(e)) {
        ui->arena.secret |= p->masked;
        const char *text = vivid_clipboard(ui);
        const Code pasted = read(text ? text : "", c->length, p->digits);
        if (filled(&pasted)) *c = pasted;
        return true;
    }
    if (held == VV_COMMAND && (e->keyboard == 'c' || e->keyboard == 'x')) {
        copy(ui, p, c);
        if (e->keyboard == 'x' && !p->masked) *c = (Code){.length = c->length};
        return true;
    }
    if (held & ~(unsigned)VV_SHIFT) return false;
    switch (e->keyboard) {
        case VV_LEFT: c->at -= c->at > 0; return true;
        case VV_RIGHT: c->at += c->at + 1 < c->length; return true;
        case VV_HOME: c->at = 0; return true;
        case VV_END: c->at = c->length - 1; return true;
        case VV_BACKSPACE: backspace(c); return true;
        case VV_DELETE: c->slots[c->at] = 0; return true;
        default: return false;
    }
}

static bool input(Vivid *ui, const VividEvent *e, void *context) {
    const Pin *p = context;
    Code *c = code(ui, p->wire.key);
    VividRect r;
    if (!c || !c->length) return false;
    const Code was = *c;
    bool used = false;
    switch (e->kind) {
        case VV_FOCUS: told(ui, p, c, e); return false;
        case VV_TEXT_INPUT: if (e->text) type(c, e->text, p->digits); used = true; break;
        case VV_KEY_DOWN:
            if (e->keyboard == VV_ENTER) return filled(c) == c->length && send(ui, p, c, false);
            used = key(ui, p, c, e);
            break;
        case VV_POINTER_DOWN: case VV_MENU:
            if (!vivid_rect(ui, p->wire.key, &r)) return false;
            if (e->button) {
                const float at = floorf((e->x - r.x) / p->cell);
                c->at = at <= 0 ? 0 : at >= (float)c->length ? c->length - 1 : (unsigned)at;
                ui->dirty = true;
            }
            if (e->kind == VV_POINTER_DOWN) return false;
            vv_editmenu_open(ui, p->wire.key, e->button ? (VividPoint){e->x, e->y} :
                             (VividPoint){r.x + (float)c->at * p->cell, r.y + r.h + 4});
            return true;
        default: return false;
    }
    if (!same(&was, c)) send(ui, p, c, true);
    return used;
}

VividId vivid_pininput(Vivid *ui, VividId parent, VividPinInput p) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label), p);
    const unsigned length = p.length > MOST ? MOST : p.length ? p.length : 4;
    Code *c = code(ui, wire.key);
    if (!c) return VV_NONE;
    for (unsigned i = length; i < MOST; ++i) c->slots[i] = 0;
    c->length = length;
    if (c->at >= length) c->at = length - 1;
    if (p.value) {
        const Code value = read(p.value, length, p.digits);
        if (!alike(&value, c)) *c = value;
    }
    const float gap = 8;
    const Pin made = {wire, p.masked, p.digits, m.height + gap};
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    const VividId row = VV_NODE(ui, inner, .role = VV_TEXTBOX, .label = VV_NAME(p), .id = wire.key,
        .index = wire.index, .flow = VV_ROW, .gap = gap, .self = VV_SELF_START, .rigid = true,
        .focusable = true, .no_ring = true, .autofocus = p.autofocus, .disabled = p.disabled,
        .handler = input, .context = vivid_copy(ui, &made, sizeof(made)),
        .cursor = p.disabled ? VV_CURSOR_ARROW : VV_CURSOR_TEXT);
    const bool focused = !p.disabled && vv_box_focused(ui, wire.key);
    for (unsigned i = 0; i < length; ++i) {
        const bool active = focused && i == c->at;
        VividNode n = vv_frame(t, active, p.error, p.size, p.radius);
        n.width = n.height;
        n.rigid = true;
        n.justify = VV_CENTER;
        const VividId cell = vivid_node(ui, row, n);
        if (c->slots[i] && p.masked) VV_NODE(ui, cell, .width = 8, .height = 8, .radius = 4, .fill = t->text);
        else if (c->slots[i]) {
            char text[5] = {0};
            vv_encode(c->slots[i], text);
            vivid_node(ui, cell, vv_line(t, text, m.text, t->text));
        } else if (active) VV_NODE(ui, cell, .width = 1.5f, .height = m.text * 1.2f, .fill = t->text);
    }
    const bool any = filled(c) > 0;
    if (!p.disabled)
        vv_editmenu(ui, row, wire.key, (VvEdits){any && !p.masked, any && !p.masked, true, false});
    return inner;
}
