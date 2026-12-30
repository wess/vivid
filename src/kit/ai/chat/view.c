#include "../ai.h"
#include "../../data/data.h"

enum { SLACK = 48, RECENT = 16 };

static void drop(void *state) { vivid_keys_free(&((VvChatState *)state)->flipped); }

VvChatState *vv_chat_state(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "chat"), sizeof(VvChatState), drop);
}

VividTurn vv_chat_at(Vivid *ui, const VvChatFrame *v, size_t i) {
    const VividTurn *kept = vivid_chat_turn(v->p.chat, i);
    return kept ? *kept : v->p.turn && !v->p.chat ? v->p.turn(ui, i, v->p.data) : (VividTurn){0};
}

uint64_t vv_chat_identify(size_t i, void *frame) {
    const VvChatFrame *v = frame;
    if (i >= v->count) return UINT64_MAX;
    return v->p.chat ? vv_chat_name(v->p.chat, i) : v->p.identify ? v->p.identify(i, v->p.data) : i;
}

static bool scrolled(Vivid *ui, const VividEvent *e, void *context) {
    const VvWire *w = context;
    VvRollState *roll = vv_roll_state(ui, w->key);
    VvChatState *s = vv_chat_state(ui, w->key);
    if (e->kind == VV_WHEEL && roll && s) {
        if (roll->offset > s->offset && roll->limit - roll->offset <= SLACK) roll->tail = true;
        s->offset = roll->offset;
    }
    return w->on && w->on(ui, e, w->context);
}

static bool asked(Vivid *ui, const VvChatFrame *v, const VvChatState *s) {
    if (!s->begun || v->count <= s->count) return false;
    for (size_t i = v->count, left = RECENT; i-- > 0 && left--;) {
        if (vv_chat_identify(i, (void *)(uintptr_t)v) == s->last && s->count) return false;
        if (vv_chat_at(ui, v, i).role == VV_CHAT_USER) return true;
    }
    return false;
}

VividId vivid_chatview(Vivid *ui, VividId parent, VividChatView p) {
    const VividTheme *t = vivid_theme(ui);
    const char *label = p.label ? p.label : "Conversation";
    const VividKey key = VV_KEYED(ui, parent, p, label);
    const VvWire wire = VV_WIRE(key, p);
    VvChatState *s = vv_chat_state(ui, key);
    VvRollState *roll = vv_roll_state(ui, key);
    if (!s || !roll) return VV_NONE;
    VvChatFrame v = {p, wire, s, p.chat ? vivid_chat_count(p.chat) : p.turn ? p.count : 0};
    if (v.count > INT64_MAX - 1 || v.count > SIZE_MAX - 1) v.count = 0;
    if (s->begun && s->chat != vv_chat_id(p.chat)) {
        vv_ruler_free(&roll->ruler);
        *roll = (VvRollState){0};
        vivid_keys_free(&s->flipped);
        s->begun = false;
    }
    if (!v.count) vivid_keys_free(&s->flipped);
    if (asked(ui, &v, s)) { roll->tail = true; roll->goal.live = false; }
    const size_t rows = v.count + (p.pending != NULL);
    VividNode n = {.role = VV_LIST, .label = label, .focusable = !p.disabled, .ring = t->primary,
        .width = VV_FILL, .height = p.max_height > 0 ? 0 : VV_FILL};
    VV_PLACE(n, p);
    VvWire inner = wire;
    inner.on = scrolled;
    inner.context = vivid_copy(ui, &wire, sizeof(wire));
    if (!inner.context) return VV_NONE;
    const VividId view = vv_roll(ui, parent, n, (VvRoll){.wire = inner, .view = key, .count = rows,
        .row = vv_chat_row, .identify = vv_chat_identify, .data = &v, .guess = 120, .gap = 18, .pad = 18,
        .varied = true, .follow = true, .role = VV_LIST_ITEM, .tells = true});
    s->offset = roll->offset;
    s->chat = vv_chat_id(p.chat);
    s->count = v.count;
    s->last = v.count ? vv_chat_identify(v.count - 1, &v) : 0;
    s->begun = true;
    if (view == VV_NONE || rows || !p.empty) return view;
    const VividId middle = VV_NODE(ui, view, .width = VV_FILL, .height = VV_FILL, .padding = 18,
        .align = VV_CENTER, .justify = VV_CENTER);
    VividNode words = vv_line(t, p.empty, vv_letters(t, p.size, VV_SM), t->dimmed);
    words.wrap = true;
    words.text_align = VV_TEXT_CENTER;
    vivid_node(ui, middle, words);
    return view;
}

void vivid_chatview_follow(Vivid *ui, VividKey key) {
    VvRollState *roll = ui && key ? vv_roll_state(ui, key) : NULL;
    if (!roll) return;
    roll->tail = true;
    roll->goal.live = false;
    ui->dirty = true;
}

bool vivid_chatview_following(Vivid *ui, VividKey key) {
    const VvRollState *roll = ui && key ? vv_roll_state(ui, key) : NULL;
    return roll && roll->begun && roll->tail;
}
