/* They need a display, such as Xvfb. */

enum { START = 40 };

static void strike(Vivid *ui, KeySym sym, bool down) {
    X11Window *w = ui->window;
    Display *display = x11_of(w)->display;
    XEvent e = {.xkey = {.type = down ? KeyPress : KeyRelease, .display = display, .window = w->handle,
        .root = DefaultRootWindow(display), .keycode = XKeysymToKeycode(display, sym), .same_screen = True}};
    x11_input(w, &e);
}

static bool press(Vivid *ui, KeySym sym, bool repeat) {
    s.keys = 0;
    strike(ui, sym, true);
    return s.keys == 1 && s.key.repeat == repeat;
}

static void repeats(Vivid *ui) {
    vivid_focus(ui, "list");
    CHECK(press(ui, XK_a, false) && press(ui, XK_a, true));
    CHECK(press(ui, XK_b, false));
    strike(ui, XK_a, false);
    CHECK(press(ui, XK_b, true) && press(ui, XK_b, true));
    strike(ui, XK_b, false);
    CHECK(press(ui, XK_b, false));
    strike(ui, XK_b, false);
    CHECK(press(ui, XK_a, false));
    strike(ui, XK_a, false);
    strike(ui, XK_c, false);
    CHECK(press(ui, XK_c, false) && s.key.keyboard == 'c');
    strike(ui, XK_c, false);
    vivid_focus(ui, "editor");
    for (int i = 0; i < 3; ++i) strike(ui, XK_x, true);
    CHECK(holds("xxx"));
    strike(ui, XK_x, false);
}

static void play(Vivid *ui) { if (vivid_window_native(ui).kind == VV_NATIVE_X11) repeats(ui); }

static int ends[2];
static void ready(void *data, short events) {
    (void)events;
    linux_unwatch(data, ends[0]);
    run();
}

static void started(Vivid *ui) {
    if (!pipe(ends) && write(ends[1], "", 1) == 1)
        linux_watch(ui->hub->host_data, ends[0], POLLIN, ready, ui->hub->host_data);
}

static void soon(void) { vivid_timer(window, START, 0.1, false); }
