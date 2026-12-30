#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

static void clear(Way *x) {
    free(x->text.commit);
    free(x->text.preedit);
    x->text.commit = x->text.preedit = NULL;
    x->text.before = x->text.after = 0;
}

static void send(Way *x) {
    zwp_text_input_v3_commit(x->text.object);
    x->text.commits++;
}

static void switch_off(Way *x) {
    clear(x);
    x->text.composing = false;
    if (!x->text.enabled) return;
    x->text.enabled = false;
    zwp_text_input_v3_disable(x->text.object);
    send(x);
    x->text.since = x->text.commits;
}

static bool settled(const Way *x) {
    return x->text.composing && x->text.focus && !linux_marking(x->text.focus->base.ui);
}

static void keep(const Way *x) {
    Vivid *ui = x->text.composing && x->text.focus ? linux_live(&x->text.focus->base) : NULL;
    const char *text = ui ? vv_marked(ui) : NULL;
    if (text) vivid_text(ui, text);
}

static void drop_preedit(Way *x, WayWindow *w) {
    if (!x->text.composing) return;
    x->text.composing = false;
    if (w && !w->base.closed) vivid_compose(w->base.ui, "", 0, 0);
}

static void enter(void *data, struct zwp_text_input_v3 *t, struct wl_surface *surface) {
    LinuxApp *app = data;
    Way *x = way(app);
    (void)t;
    x->text.focus = way_find(app, surface, NULL);
    x->text.enabled = false;
    if (x->text.focus) x->text.focus->base.ui->dirty = true;
}

static void leave(void *data, struct zwp_text_input_v3 *t, struct wl_surface *surface) {
    Way *x = way(data);
    (void)t; (void)surface;
    keep(x);
    x->text.focus = NULL;
    switch_off(x);
}

static void preedit(void *data, struct zwp_text_input_v3 *t, const char *text, int32_t start, int32_t end) {
    Way *x = way(data);
    (void)t;
    free(x->text.preedit);
    x->text.preedit = text && *text ? vv_strdup(text) : NULL;
    x->text.start = start;
    x->text.end = end;
}

static void commit(void *data, struct zwp_text_input_v3 *t, const char *text) {
    Way *x = way(data);
    (void)t;
    free(x->text.commit);
    x->text.commit = text && *text ? vv_strdup(text) : NULL;
}

static void erase(void *data, struct zwp_text_input_v3 *t, uint32_t before, uint32_t after) {
    Way *x = way(data);
    (void)t;
    x->text.before = before;
    x->text.after = after;
}

static void done(void *data, struct zwp_text_input_v3 *t, uint32_t serial) {
    Way *x = way(data);
    WayWindow *w = x->text.focus;
    (void)t;
    if ((int32_t)(serial - x->text.since) < 0) { clear(x); return; }
    if (settled(x)) { switch_off(x); w->base.ui->dirty = true; return; }
    char *text = x->text.commit, *marked = x->text.preedit;
    const uint32_t before = x->text.before, after = x->text.after;
    x->text.commit = x->text.preedit = NULL;
    clear(x);
    if (w && linux_live(&w->base)) {
        x->text.applied = true;
        if (!marked || text || before || after) drop_preedit(x, w);
        vv_text_erase(w->base.ui, before, after);
        if (text && linux_live(&w->base)) vivid_text(w->base.ui, text);
        if (marked && linux_live(&w->base)) {
            const size_t n = strlen(marked);
            const size_t start = x->text.start < 0 || (size_t)x->text.start > n ? n : (size_t)x->text.start;
            const size_t end = x->text.end < 0 || (size_t)x->text.end > n ? n : (size_t)x->text.end;
            x->text.composing = vivid_compose(w->base.ui, marked, start, end) && linux_marking(w->base.ui);
        }
    }
    free(text);
    free(marked);
}

static const struct zwp_text_input_v3_listener listener = {
    .enter = enter, .leave = leave, .preedit_string = preedit, .commit_string = commit,
    .delete_surrounding_text = erase, .done = done,
};

static bool boundary(char c) { return ((unsigned char)c & 0xc0) != 0x80; }

static VividRange near(const VvTextTarget *t) {
    enum { SIDE = 1500 };
    const size_t head = t->selection.head;
    size_t from = head > SIDE ? head - SIDE : 0, to = t->bytes - head > SIDE ? head + SIDE : t->bytes;
    while (from < head && !boundary(t->text[from])) from++;
    while (to > head && to < t->bytes && !boundary(t->text[to])) to--;
    return (VividRange){from, to};
}

static void surround(struct zwp_text_input_v3 *object, const VvTextTarget *t, VividRange part) {
    const size_t from = part.anchor, to = part.head;
    const VividRange s = t->selection;
    const size_t anchor = s.anchor < from ? from : s.anchor > to ? to : s.anchor;
    char *copy = malloc(to - from + 1);
    if (!copy) return;
    memcpy(copy, t->text + from, to - from);
    copy[to - from] = 0;
    zwp_text_input_v3_set_surrounding_text(object, copy, (int32_t)(s.head - from), (int32_t)(anchor - from));
    free(copy);
}

void way_text_caret(LinuxWindow *window, bool active, VividRect caret) {
    WayWindow *w = (WayWindow *)window;
    Way *x = way_of(w);
    struct zwp_text_input_v3 *t = x->text.object;
    VvTextTarget at;
    if (!t || x->text.focus != w) return;
    if (!active || !vv_text_target(window->ui, &at)) {
        /* Without a caret, letters are shortcuts and the input method must not take them. */
        switch_off(x);
        return;
    }
    if (settled(x)) switch_off(x);
    const bool secret = at.secret, fresh = !x->text.enabled || secret != x->text.secret;
    const VividRange s = at.selection, part = near(&at);
    const uint64_t revision = secret ? 0 : vv_hash(part.anchor, at.text + part.anchor,
        part.head - part.anchor);
    const bool moved = memcmp(&caret, &x->text.caret, sizeof(caret)) != 0;
    const bool edited = revision != x->text.revision || s.anchor != x->text.selection.anchor ||
        s.head != x->text.selection.head;
    if (!fresh && !moved && !edited) return;
    if (fresh) {
        zwp_text_input_v3_enable(t);
        zwp_text_input_v3_set_content_type(t, secret ? ZWP_TEXT_INPUT_V3_CONTENT_HINT_HIDDEN_TEXT |
            ZWP_TEXT_INPUT_V3_CONTENT_HINT_SENSITIVE_DATA
                                                     : ZWP_TEXT_INPUT_V3_CONTENT_HINT_NONE,
                                                         secret ? ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_PASSWORD :
                                                         ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_NORMAL);
    }
    /* The surrounding text must not hold the preedit. */
    if ((fresh || edited) && !secret && !at.marking) {
        zwp_text_input_v3_set_text_change_cause(t,
            x->text.applied ? ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_INPUT_METHOD
                                                                   : ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_OTHER);
        surround(t, &at, part);
    }
    zwp_text_input_v3_set_cursor_rectangle(t, (int)caret.x, (int)caret.y,
        (int)ceilf(caret.w), (int)ceilf(caret.h));
    send(x);
    x->text.enabled = true;
    x->text.applied = false;
    x->text.secret = secret;
    x->text.caret = caret;
    x->text.selection = s;
    x->text.revision = revision;
}

void way_text_open(LinuxApp *app) {
    Way *x = way(app);
    if (x->text.object || !x->methods) return;
    x->text.object = zwp_text_input_manager_v3_get_text_input(x->methods, x->seat);
    if (x->text.object) zwp_text_input_v3_add_listener(x->text.object, &listener, app);
}

void way_text_close(Way *x) {
    clear(x);
    keep(x);
    if (x->text.object) zwp_text_input_v3_destroy(x->text.object);
    memset(&x->text, 0, sizeof(x->text));
}
#else
typedef int vivid_wayland_text_unused;
#endif
