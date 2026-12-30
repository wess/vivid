#include "ai.h"

static const struct { const char *name, *icon; } roles[] = {
    [VV_CHAT_USER] = {"You", "user"}, [VV_CHAT_ASSISTANT] = {"Assistant", "sparkles"},
    [VV_CHAT_SYSTEM] = {"System", "info"}, [VV_CHAT_TOOL] = {"Tool", "wrench"},
};

static VividChatRole known(VividChatRole role) {
    return (unsigned)role <= VV_CHAT_TOOL ? role : VV_CHAT_ASSISTANT;
}

static void small(Vivid *ui, VividId parent, const VividTheme *t, const char *text) {
    VividNode n = vv_line(t, text, t->text_size[0], t->dimmed);
    n.ellipsis = true;
    vivid_node(ui, parent, n);
}

VividId vv_message_frame(Vivid *ui, VividId parent, VividKey key, const VividChatMessage *p) {
    const VividTheme *t = vivid_theme(ui);
    const VividChatRole role = known(p->role);
    const bool user = role == VV_CHAT_USER, quiet = role == VV_CHAT_SYSTEM || role == VV_CHAT_TOOL;
    const char *name = p->name ? p->name : roles[role].name;
    VividNode n = {.id = vivid_subkey(key, "message"), .label = name, .flow = VV_ROW, .align = VV_START,
        .gap = 10, .fade = p->disabled ? 0.5f : 0};
    VV_PLACE(n, *p);
    const VividId row = vivid_node(ui, parent, n);
    if (!user && !p->no_avatar) {
        const VividId disc = VV_NODE(ui, row, .width = 24, .height = 24, .radius = 12, .rigid = true,
            .fill = t->hover, .align = VV_CENTER, .justify = VV_CENTER);
        vv_icon(ui, disc, roles[role].icon, 14, vv_ink(t, VV_DIMMED));
    }
    const VividId column = VV_NODE(ui, row, .width = VV_FLEX(1), .gap = 2,
        .align = user ? VV_ALIGN_END : VV_STRETCH);
    const VividId head = VV_NODE(ui, column, .flow = VV_ROW, .align = VV_CENTER, .gap = 6);
    small(ui, head, t, name);
    if (p->meta) {
        small(ui, head, t, "\u00b7");
        small(ui, head, t, p->meta);
    }
    const float round = vv_corner(t, VV_MD);
    VividNode body = {.gap = 8, .align = VV_STRETCH};
    if (user) {
        body.max_width = 560;
        body.pad = (VividEdges){8, 12, 8, 12};
        body.fill = t->hover;
    } else if (quiet) {
        body.pad = (VividEdges){6, 10, 6, 10};
        body.border = 1;
        body.outline = t->border;
    }
    body.radius = fminf(round, 20);
    return vivid_node(ui, column, body);
}

void vv_message_text(Vivid *ui, VividId body, VividKey key, const VividChatMessage *p) {
    const VividTheme *t = vivid_theme(ui);
    const VividChatRole role = known(p->role);
    if (body == VV_NONE || (!p->streaming && !(p->text && *p->text))) return;
    vivid_streamingtext(ui, body, (VividStreamingText){.text = p->text, .id = key, .no_caret = !p->streaming,
        .size = p->size, .label = p->name ? p->name : roles[role].name, .breaks = role != VV_CHAT_ASSISTANT,
        .ink = role == VV_CHAT_SYSTEM || role == VV_CHAT_TOOL ? t->dimmed : t->text, .action = p->action,
        .index = p->index, .on = p->on, .context = p->context, .disabled = p->disabled});
}

void vv_message_error(Vivid *ui, VividId body, const char *error) {
    const VividTheme *t = vivid_theme(ui);
    const VividColor ink = vv_ink(t, VV_DANGER);
    if (body == VV_NONE || !error || !*error) return;
    const float size = t->text_size[0];
    const VividId row = VV_NODE(ui, body, .role = VV_ALERT, .label = error, .flow = VV_ROW,
        .align = VV_START, .gap = 6);
    vv_icon(ui, row, "triangle-alert", ceilf(size * 1.3f), ink);
    VividNode words = vv_line(t, error, size, ink);
    words.wrap = true;
    words.grow = 1;
    words.min_width = 1;
    vivid_node(ui, row, words);
}

VividId vivid_chatmessage(Vivid *ui, VividId parent, VividChatMessage p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.name ? p.name : roles[known(p.role)].name);
    const VividId body = vv_message_frame(ui, parent, key, &p);
    vv_message_text(ui, body, key, &p);
    vv_message_error(ui, body, p.error);
    return body;
}
