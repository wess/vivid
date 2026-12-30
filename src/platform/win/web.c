#if defined(_WIN32)
#include "webview.h"

static const WCHAR box_class[] = L"VividPage";

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE)
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)((const CREATESTRUCTW *)lp)->lpCreateParams);
    WinPage *p = (WinPage *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (message == WM_ERASEBKGND) return 1;
    if (message == WM_NCDESTROY && p) p->box = NULL;
    return DefWindowProcW(hwnd, message, wp, lp);
}

static HWND box(WinPage *p, HWND parent) {
    const HINSTANCE instance = GetModuleHandleW(NULL);
    const WNDCLASSEXW c = {.cbSize = sizeof(c), .lpfnWndProc = proc, .hInstance = instance,
        .lpszClassName = box_class};
    if (!RegisterClassExW(&c) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return NULL;
    return CreateWindowExW(0, box_class, L"", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 1, 1,
        parent, NULL, instance, p);
}

static void shut(VividWeb *w) {
    WinPage *p = w->native;
    w->native = NULL;
    p->web = NULL;
    win_page_shut(p);
    if (p->box) {
        const HWND hwnd = p->box;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        p->box = NULL;
        DestroyWindow(hwnd);
    }
    for (unsigned i = 0; i < p->count; ++i) free(p->scripts[i]);
    free(p->scripts);
    p->scripts = NULL;
    p->count = 0;
    win_web_let(&p->owner);
}

static bool start(void *host, VividWeb *w) {
    WinApp *app = host;
    const WinWindow *window = win_find(app, w->ui);
    WinPage *p = window ? calloc(1, sizeof(*p)) : NULL;
    if (!p) return false;
    p->owner.refs = 1;
    p->app = app;
    p->web = w;
    w->native = p;
    p->box = box(p, window->hwnd);
    if (!p->box || !win_engine_start(app)) { shut(w); return false; }
    if (app->engine->environment) win_page_start(p);
    return true;
}

static RECT pixels(VividRect r, float scale) {
    return (RECT){lroundf(r.x * scale), lroundf(r.y * scale), lroundf((r.x + r.w) * scale),
        lroundf((r.y + r.h) * scale)};
}

static HRGN outline(const VvWebPlace *place, RECT whole, float scale) {
    const int radius = (int)lroundf(place->radius * scale * 2);
    const LONG w = whole.right - whole.left, h = whole.bottom - whole.top;
    HRGN out = CreateRectRgn(0, 0, 0, 0);
    for (unsigned i = 0; i < place->count; ++i) {
        const RECT r = pixels(place->parts[i], scale);
        HRGN part = CreateRectRgn(r.left - whole.left, r.top - whole.top,
            r.right - whole.left, r.bottom - whole.top);
        CombineRgn(out, out, part, RGN_OR);
        DeleteObject(part);
    }
    if (radius > 0) { /* The far edges don't count, hence one more pixel. */
        HRGN round = CreateRoundRectRgn(0, 0, w + 1, h + 1, radius, radius);
        CombineRgn(out, out, round, RGN_AND);
        DeleteObject(round);
    }
    return out;
}

static void visible(WinPage *p) {
    const bool on = p->shown && !IsIconic(GetAncestor(p->box, GA_ROOT));
    if (!p->controller || on == p->visible) return;
    p->visible = on;
    COM(p->controller, set_visible, on);
}

void win_page_place(WinPage *p) {
    if (!p->box) return;
    if (p->shown) {
        const float scale = (float)p->dpi / USER_DEFAULT_SCREEN_DPI;
        const RECT v = pixels(p->place.visible, scale), all = pixels(p->place.rect, scale);
        const RECT inside = {all.left - v.left, all.top - v.top, all.right - v.left, all.bottom - v.top};
        HRGN shape = outline(&p->place, v, scale);
        if (!SetWindowRgn(p->box, shape, TRUE)) DeleteObject(shape);
        SetWindowPos(p->box, HWND_TOP, v.left, v.top, v.right - v.left, v.bottom - v.top,
            SWP_NOACTIVATE | SWP_SHOWWINDOW);
        if (p->controller) COM(p->controller, set_bounds, inside);
    } else ShowWindow(p->box, SW_HIDE);
    visible(p);
}

static bool typing(const WinPage *p) {
    const HWND focus = GetFocus();
    return p->box && focus && (focus == p->box || IsChild(p->box, focus));
}

static void place(void *host, Vivid *ui, VividWeb *w, const VvWebPlace *to) {
    WinPage *p = w->native;
    const WinWindow *window = win_find(host, ui);
    if (!p->box) return;
    if (!to || !window) {
        if (!p->shown) return;
        if (window && typing(p)) SetFocus(window->hwnd);
        p->shown = p->keyboard = false;
        win_page_place(p);
        return;
    }
    const bool moves = GetParent(p->box) != window->hwnd;
    if (moves) SetParent(p->box, window->hwnd);
    if (!moves && p->shown && p->dpi == window->dpi && !memcmp(&p->place, to, sizeof(*to))) return;
    p->place = *to;
    p->dpi = window->dpi;
    p->shown = true;
    win_page_place(p);
    if (moves && p->controller) COM0(p->controller, moved);
}

static void load(VividWeb *w) { win_page_load(w->native); }

static void run(VividWeb *w, const char *script) {
    WinPage *p = w->native;
    WCHAR *text = win_wide(script);
    if (text && p->loaded && p->view) COM(p->view, run, text, NULL);
    else if (text && vv_reserve((void **)&p->scripts, &p->capacity, (size_t)p->count + 1,
            sizeof(*p->scripts), 1024)) {
        p->scripts[p->count++] = text;
        return;
    }
    free(text);
}

static void step(VividWeb *w, VvWebStep s) {
    WinPage *p = w->native;
    if (s == VV_WEB_RELOAD && p->broken) { win_page_load(p); return; }
    if (!p->view) return;
    switch (s) {
        case VV_WEB_GO_BACK: COM0(p->view, back); break;
        case VV_WEB_GO_FORWARD: COM0(p->view, forward); break;
        case VV_WEB_RELOAD: COM0(p->view, reload); break;
        case VV_WEB_HALT: COM0(p->view, stop); break;
    }
}

void win_webs_moved(const WinWindow *window) {
    for (VividWeb *w = window->ui->webs; w; w = w->next) {
        WinPage *p = w->native;
        if (!p || !p->box || !p->controller) continue;
        visible(p);
        if (p->visible) COM0(p->controller, moved);
    }
}

/* The system gives the keyboard to the window itself when it comes back. */
void win_webs_focus(const WinWindow *window, bool leaves) {
    for (VividWeb *w = window->ui->webs; w; w = w->next) {
        WinPage *p = w->native;
        if (!p) continue;
        if (leaves) { p->keyboard = p->shown && typing(p); continue; }
        const bool back = p->keyboard && p->shown && p->controller;
        p->keyboard = false;
        if (back) COM(p->controller, focus, 0);
    }
}

const VvWebHost win_web = {.open = start, .close = shut, .place = place, .load = load,
    .run = run, .step = step};
#else
typedef int vivid_web_win_unused;
#endif
