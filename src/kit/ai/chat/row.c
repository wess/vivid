#include "../ai.h"
#include "../../data/data.h"

typedef struct { VvWire wire; size_t turn; VividKey part; } Part;

static Part *part(Vivid *ui, const VvChatFrame *v, size_t turn, VividKey key) {
    const Part made = {v->wire, turn, key};
    return vivid_copy(ui, &made, sizeof(made));
}

static bool tell(Vivid *ui, const Part *p, VividEvent e) {
    VvWire wire = p->wire;
    wire.index = (int64_t)p->turn;
    return vv_send(ui, &wire, e);
}

static bool words(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind == VV_URL || e->kind == VV_CHANGE)
        tell(ui, context, (VividEvent){.kind = e->kind, .text = e->text, .value = e->value});
    return true;
}

static bool source(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind == VV_PRESS)
        tell(ui, context, (VividEvent){.kind = VV_PRESS, .text = e->text, .value = (float)e->index,
            .modifiers = e->modifiers});
    return e->kind == VV_PRESS;
}

typedef struct { Part part; const char *location; size_t slot; } Cited;
static bool cited(Vivid *ui, const VividEvent *e, void *context) {
    const Cited *c = context;
    if (e->kind == VV_PRESS)
        tell(ui, &c->part, (VividEvent){.kind = VV_PRESS, .text = c->location, .value = (float)c->slot,
            .modifiers = e->modifiers});
    return e->kind == VV_PRESS;
}

static bool fold(Vivid *ui, const VividEvent *e, void *context) {
    const Part *p = context;
    if (e->kind == VV_URL) return words(ui, e, context);
    VvChatState *s = e->kind == VV_CHANGE ? vv_chat_state(ui, p->wire.key) : NULL;
    VvRollState *roll = vv_roll_state(ui, p->wire.key);
    if (!s) return false;
    vivid_keys_set(&s->flipped, p->part, !vivid_keys_has(&s->flipped, p->part));
    if (roll && e->value > 0) roll->tail = false;
    return true;
}

static bool opened(const VvChatFrame *v, VividKey key, bool first) {
    return vivid_keys_has(&v->state->flipped, key) != first;
}

static void sources(Vivid *ui, VividId body, const VvChatFrame *v, const VividTurn *t,
                    size_t index, VividKey key) {
    const bool live = v->wire.action || v->wire.on;
    if (!t->sources || !t->source_count) return;
    const VividId chips = VV_NODE(ui, body, .flow = VV_ROW, .wrap = true, .gap = 4);
    for (size_t i = 0; i < t->source_count; ++i) {
        const VividSource *s = &t->sources[i];
        const Cited made = {{v->wire, index, 0},
            s->location ? vivid_copy(ui, s->location, strlen(s->location) + 1) : NULL, i};
        const VividId chip = vivid_citation(ui, chips, (VividCitation){.number = (unsigned)i + 1,
            .label = s->title, .id = vivid_indexkey(vivid_subkey(key, "cite"), i), .on = live ? cited : NULL,
            .context = live ? vivid_copy(ui, &made, sizeof(made)) : NULL, .disabled = v->p.disabled});
        if (chip != VV_NONE && live) ui->nodes[chip].desc.tab_index = -1;
    }
    vivid_sources(ui, body, (VividSources){.sources = t->sources, .count = t->source_count, .excerpts = true,
        .id = vivid_subkey(key, "sources"), .on = live ? source : NULL, .context = part(ui, v, index, 0),
        .disabled = v->p.disabled});
}

static void turn(Vivid *ui, VividId parent, const VvChatFrame *v, size_t index) {
    const VividTurn t = vv_chat_at(ui, v, index);
    const VividKey key = vivid_indexkey(vivid_subkey(v->wire.key, "turn"),
        vv_chat_identify(index, (void *)(uintptr_t)v));
    const bool some = t.text && *t.text, live = v->wire.action || v->wire.on;
    const VividChatMessage m = {.text = t.text, .role = t.role, .name = t.name, .meta = t.meta,
        .streaming = t.streaming, .size = v->p.size, .on = live ? words : NULL,
        .context = live ? part(ui, v, index, 0) : NULL, .disabled = v->p.disabled};
    const VividId body = vv_message_frame(ui, parent, key, &m);
    if (body == VV_NONE) return;
    if (t.reasoning) {
        const VividKey at = vivid_subkey(key, "reasoning");
        vivid_reasoning(ui, body, (VividReasoning){.text = t.reasoning, .id = at,
            .open = opened(v, at, t.reasoning_open), .streaming = t.streaming && !some, .size = v->p.size,
            .on = fold, .context = part(ui, v, index, at), .disabled = v->p.disabled});
    }
    vv_message_text(ui, body, key, &m);
    vv_message_error(ui, body, t.error);
    for (size_t i = 0; t.tools && i < t.tool_count; ++i) {
        const VividToolUse *u = &t.tools[i];
        const VividKey at = vivid_indexkey(vivid_subkey(key, "tool"), i);
        vivid_toolcall(ui, body, (VividToolCall){.name = u->name, .status = u->status,
            .arguments = u->arguments, .result = u->result, .meta = u->meta, .id = at,
            .open = opened(v, at, u->open), .size = v->p.size, .on = fold, .context = part(ui, v, index, at),
            .disabled = v->p.disabled});
    }
    sources(ui, body, v, &t, index, key);
    if (v->p.footer) v->p.footer(ui, body, index, v->p.data);
}

void vv_chat_row(Vivid *ui, VividId parent, size_t index, void *frame) {
    const VvChatFrame *v = frame;
    const VividId column = VV_NODE(ui, parent, .width = VV_FILL,
        .max_width = v->p.reading > 0 ? v->p.reading : 0, .self = VV_SELF_CENTER, .align = VV_STRETCH);
    if (index < v->count) turn(ui, column, v, index);
    else vivid_thinking(ui, column, (VividThinking){.label = v->p.pending, .size = v->p.size});
}
