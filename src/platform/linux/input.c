#if defined(__linux__)
#include "host.h"

static unsigned edges(const LinuxWindow *w, float x, float y) {
    const float slack = 6, reach = w->inset > 0 ? 10 : 0;
    if (!w->grips || w->ui->primary_down || !linux_resizable(w)) return 0;
    x -= linux_shadow(w, VV_EDGE_LEFT);
    y -= linux_shadow(w, VV_EDGE_TOP);
    const float wide = (float)w->width / w->scale - linux_shadow(w, VV_EDGE_LEFT) -
        linux_shadow(w, VV_EDGE_RIGHT);
    const float high = (float)w->height / w->scale - linux_shadow(w, VV_EDGE_TOP) -
        linux_shadow(w, VV_EDGE_BOTTOM);
    if (x < -reach || y < -reach || x > wide + reach || y > high + reach) return 0;
    return w->grips & ((y < slack ? (unsigned)VV_EDGE_TOP : 0) |
        (y > high - slack ? (unsigned)VV_EDGE_BOTTOM : 0) | (x < slack ? (unsigned)VV_EDGE_LEFT : 0) |
        (x > wide - slack ? (unsigned)VV_EDGE_RIGHT : 0));
}

VividCursor linux_edge_cursor(unsigned e, VividCursor other) {
    const bool up = e & VV_EDGE_TOP, down = e & VV_EDGE_BOTTOM, left = e & VV_EDGE_LEFT,
        right = e & VV_EDGE_RIGHT;
    if ((up && left) || (down && right)) return VV_CURSOR_NWSE;
    if ((up && right) || (down && left)) return VV_CURSOR_NESW;
    return up || down ? VV_CURSOR_NORTHSOUTH : left || right ? VV_CURSOR_EASTWEST : other;
}

void linux_cursor(void *data, Vivid *ui, VividCursor cursor) {
    LinuxWindow *w = linux_find(data, ui);
    if (w && !w->closed) w->app->back->cursor(w, linux_edge_cursor(w->edges, cursor));
}

bool linux_marking(Vivid *ui) {
    VvTextTarget t;
    return vv_text_target(ui, &t) && t.marking;
}

static bool twice(LinuxWindow *w, VividPointer p) {
    const double now = vv_now();
    const bool again = now - w->pressed < 0.4 && fabsf(p.x - w->press.x) < 5 && fabsf(p.y - w->press.y) < 5;
    w->pressed = again ? 0 : now;
    w->press = (VividPoint){p.x, p.y};
    return again;
}

void linux_route(LinuxWindow *w, Vivid *ui, VividPointer p) {
    const LinuxBackend *back = w->app->back;
    const bool press = p.kind == VV_POINTER_DOWN && p.button == VV_PRIMARY;
    /* A move starts with the first motion, so a click or a double click never becomes one. */
    if (press && vv_area(ui, p.x, p.y) == VV_AREA_DRAG) {
        const bool again = twice(w, p);
        w->held = !again && !w->ui->app.no_move;
        if (again) back->command(w, VV_WINDOW_ZOOM);
        return;
    }
    if (w->held) {
        const bool moved = p.kind == VV_POINTER_MOVE && hypotf(p.x - w->press.x, p.y - w->press.y) >= 3;
        if (moved || (p.kind == VV_POINTER_UP && p.button == VV_PRIMARY)) w->held = false;
        if (moved) { back->command(w, VV_WINDOW_DRAG); w->taken = false; }
        return;
    }
    vivid_mouse(ui, p);
}

void linux_pointer(LinuxWindow *w, VividPointer p) {
    const LinuxBackend *back = w->app->back;
    const bool press = p.kind == VV_POINTER_DOWN && p.button == VV_PRIMARY;
    if (w->prompt && press) back->command(w->prompt, VV_WINDOW_RAISE);
    if (w->taken) linux_release(w);
    Vivid *ui = linux_live(w);
    if (!ui) return;
    const unsigned at = edges(w, p.x, p.y);
    if (at != w->edges) { w->edges = at; back->cursor(w, linux_edge_cursor(at, ui->cursor)); }
    if (press && at && back->grip(w, at)) { w->taken = false; return; }
    linux_route(w, ui, p);
    if (w->taken && !w->closed) linux_release(w);
}

void linux_release(LinuxWindow *w) {
    w->taken = w->held = false;
    if (w->ui->primary_down)
        vivid_mouse(w->ui, (VividPointer){.kind = VV_POINTER_UP, .button = VV_PRIMARY, .x = -1, .y = -1,
            .modifiers = w->ui->modifiers});
    vivid_leave(w->ui);
}

void linux_left(LinuxWindow *w) {
    if (w->closed || w->ui->primary_down) return;
    w->edges = 0;
    w->held = false;
    vivid_leave(w->ui);
}

void linux_gone(LinuxWindow *w) {
    w->gone = false;
    w->edges = 0;
    linux_release(w);
    if (!w->closed) vivid_drag_files(w->ui, 0, 0, false);
}

void linux_wheel(LinuxWindow *w, VividWheel wheel) {
    Vivid *ui = linux_live(w);
    if (ui) vivid_scroll_with(ui, wheel);
}

void linux_key_down(LinuxWindow *w, VividKeystroke k) {
    Vivid *ui = linux_live(w);
    const unsigned char first = k.text ? (unsigned char)*k.text : 0;
    const bool types = first >= ' ' && first != 127 && !(k.modifiers & (VV_CONTROL | VV_ALT | VV_SUPER));
    k.modifiers &= ~(unsigned)(VV_CAPS | VV_FUNCTION);
    if (!types) k.text = "";
    if (!ui || ((k.key || k.base) && vivid_keystroke(ui, k))) return;
    if (types && !w->closed) vivid_text(ui, k.text);
}
#else
typedef int vivid_input_linux_unused;
#endif
