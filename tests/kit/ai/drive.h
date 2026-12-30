static void (*scene)(Vivid *ui, VividId parent);
static VividEvent last;
static char said[4096];
static double number;
static unsigned sent[VV_EVENT_KINDS];
static double now;
static float wide = 500, high = 500;

static void view(Vivid *ui, const void *state) {
    (void)state;
    Column(.width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH) if (scene) scene(ui, parent);
}

enum { TOLD = 1, OTHER };
static bool update(void *state, VividEvent e) {
    (void)state;
    if (e.action != TOLD) return false;
    sent[e.kind]++;
    last = e;
    snprintf(said, sizeof(said), "%s", e.text ? e.text : "");
    if (e.data && e.kind == VV_CHANGE) number = *(const double *)e.data;
    return true;
}

static void frame(Vivid *ui) { vivid_frame(ui, wide, high, 1, now += 0.016); }
static void settle(Vivid *ui) { for (int i = 0; i < 4; ++i) frame(ui); }
static void forget(void) {
    memset(sent, 0, sizeof(sent));
    last = (VividEvent){0};
    *said = 0;
}

static void stage(Vivid *ui, void (*next)(Vivid *, VividId)) {
    scene = NULL;
    vivid_blur(ui);
    vivid_pointer(ui, 1, 1, -1);
    frame(ui);
    scene = next;
    settle(ui);
    forget();
}

static void click(Vivid *ui, float x, float y) {
    for (int down = 1; down >= 0; --down) {
        vivid_mouse(ui, (VividPointer){.kind = down ? VV_POINTER_DOWN : VV_POINTER_UP, .x = x, .y = y,
            .button = VV_PRIMARY, .clicks = 1});
        frame(ui);
    }
}

static VividRect of(Vivid *ui, VividKey key) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, key, &r);
    return r;
}

static bool shown(Vivid *ui, VividKey key) { return of(ui, key).w >= 0; }
static void press(Vivid *ui, VividKey key) {
    const VividRect r = of(ui, key);
    CHECK(r.w > 0);
    click(ui, r.x + r.w / 2, r.y + r.h / 2);
}

static void key(Vivid *ui, VividKeyboardKey k, unsigned modifiers) {
    vivid_keyboard(ui, k, modifiers);
    frame(ui);
}

static void type(Vivid *ui, const char *text) { vivid_text(ui, text); frame(ui); }
static void wheel(Vivid *ui, float x, float y, float dy) { vivid_wheel(ui, x, y, dy); frame(ui); }
static bool idle(const Vivid *ui) { return !vivid_changed(ui) && !isfinite(vivid_deadline(ui)); }
static VividKey sub(const char *name, const char *part) { return vivid_subkey(vivid_key(name), part); }

static bool has(Vivid *ui, const char *text) {
    FILE *file = tmpfile();
    if (!file || !vivid_tree(ui, file)) return false;
    const long size = ftell(file);
    char *tree = calloc((size_t)size + 1, 1);
    rewind(file);
    const bool found = fread(tree, 1, (size_t)size, file) == (size_t)size && strstr(tree, text);
    free(tree);
    fclose(file);
    return found;
}
