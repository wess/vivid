#if defined(__linux__)
#include "host.h"

enum { CHOICE = 1, CHOICES = 8, WIDTH = 420 };

typedef struct {
    LinuxApp *app;
    Vivid *ui;
    unsigned action;
    VividLevel level;
    char *title, *detail, *id, *buttons[CHOICES + 1];
    bool answered;
} Prompt;

static void drop(void *data) {
    Prompt *p = data;
    free(p->title);
    free(p->detail);
    free(p->id);
    for (unsigned i = 0; i < CHOICES; ++i) free(p->buttons[i]);
    free(p);
}

static void answer(Prompt *p, int64_t index) {
    if (p->answered) return;
    p->answered = true;
    LinuxWindow *own = linux_find(p->app, p->ui), *asker = own ? own->parent : NULL;
    if (own) own->closed = true;
    if (!asker || asker->closed) return;
    asker->prompt = NULL;
    vv_app_event(asker->ui, (VividEvent){.kind = VV_REPLY, .action = p->action, .index = index});
}

static bool update(void *state, VividEvent e) {
    if (e.kind == VV_PRESS && e.action == CHOICE) answer(state, e.index);
    else if (e.kind == VV_CLOSE) answer(state, -1);
    else if (e.kind == VV_KEY_DOWN && e.keyboard == VV_ESCAPE) answer(state, -1);
    else if (e.kind == VV_KEY_DOWN && e.keyboard == VV_ENTER) answer(state, 0);
    else return false;
    return true;
}

static void view(Vivid *ui, const void *state) {
    const Prompt *p = state;
    const bool dark = vivid_dark(ui);
    const VividColor fill = dark ? VV_COLOR(0x26282c) : VV_COLOR(0xf6f6f7),
        ink = dark ? VV_COLOR(0xf2f3f5) : VV_COLOR(0x1c1d20);
    const VividColor soft = vivid_alpha(ink, 0.75f), edge = vivid_alpha(ink, 0.2f),
        plain = dark ? VV_COLOR(0x3a3d43) : VV_COLOR(0xffffff);
    const VividColor strong = p->level == VV_CRITICAL ? VV_COLOR(0xb3261e) : VV_COLOR(0x2f5fd0);
    const VividId page = VV_NODE(ui, VV_ROOT, .width = VV_FILL, .height = VV_FILL, .fill = fill);
    const VividId body = VV_NODE(ui, page, .key = "content", .width = VV_FILL, .padding = 20, .gap = 10);
    VV_TEXT(ui, body, p->title, .font_size = 16, .bold = true, .wrap = true, .ink = ink, .width = VV_FILL);
    if (p->detail) VV_TEXT(ui, body, p->detail, .font_size = 13, .wrap = true, .ink = soft, .width = VV_FILL);
    const VividId row = VV_NODE(ui, body, .flow = VV_ROW, .gap = 8, .wrap = true, .reverse = true,
        .justify = VV_ALIGN_END, .width = VV_FILL, .pad = VV_EDGES(10, 0, 0, 0));
    for (int64_t i = 0; p->buttons[i]; ++i)
        VV_NODE(ui, row, .role = VV_BUTTON, .text = p->buttons[i],
            .id = vivid_indexkey(vivid_key("choice"), (uint64_t)i), .index = i, .action = CHOICE,
            .pad = VV_XY(16, 8), .radius = 6, .font_size = 13, .autofocus = i == 0, .border = i ? 1 : 0,
            .outline = edge, .fill = i ? plain : strong, .ink = i ? ink : VV_COLOR(0xffffff));
}

static Prompt *copy(LinuxApp *app, const VividPrompt *from, unsigned action) {
    static const char *const fallback[] = {"OK", NULL};
    const char *const *buttons = from->buttons && from->buttons[0] ? from->buttons : fallback;
    Prompt *p = calloc(1, sizeof(*p));
    if (!p) return NULL;
    *p = (Prompt){.app = app, .action = action, .level = from->level, .title = linux_clean(from->title),
                  .detail = from->detail ? linux_clean(from->detail) : NULL};
    bool ok = p->title && (p->detail || !from->detail);
    for (unsigned i = 0; ok && i < CHOICES && buttons[i]; ++i)
        ok = (p->buttons[i] = linux_clean(buttons[i])) != NULL;
    if (ok) return p;
    drop(p);
    return NULL;
}

bool linux_prompt(void *data, Vivid *ui, const VividPrompt *from, unsigned action) {
    LinuxApp *app = data;
    LinuxWindow *w = linux_find(app, ui);
    if (!w || w->closed || w->prompt) return false;
    Prompt *p = copy(app, from, action);
    if (!p) return false;
    if (linux_id(w)) p->id = vv_strdup(linux_id(w));
    VividApp desc = {.title = ui->app.title ? ui->app.title : "Vivid", .id = p->id, .width = WIDTH,
        .height = 160, .view = view, .update = update, .kind = VV_WINDOW_FLOATING, .fixed_size = true,
        .no_minimize = true, .clear = vivid_dark(ui) ? VV_COLOR(0x26282c) : VV_COLOR(0xf6f6f7)};
    p->ui = vv_window(app->hub, &desc, p);
    if (!p->ui) { drop(p); return false; }
    VividRect content;
    if (vivid_frame(p->ui, WIDTH, 4096, 1, vv_now()) && vivid_rect(p->ui, vivid_key("content"), &content))
        p->ui->app.height = (unsigned)vv_clamp(ceilf(content.h), 80, 900);
    LinuxWindow *own = linux_place(app, p->ui, w);
    if (!own) { vivid_destroy(p->ui); drop(p); return false; }
    own->release = drop;
    w->prompt = own;
    w->gone = true;
    return true;
}
#else
typedef int vivid_prompt_linux_unused;
#endif
