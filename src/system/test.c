#include "../internal.h"

typedef struct Secret {
    struct Secret *next;
    char *service, *account;
    void *data;
    size_t bytes;
} Secret;

typedef struct {
    char *clipboard, *primary;
    void *metadata, *picture;
    size_t metadata_bytes, picture_bytes;
    VividFormat format;
    uint8_t *image;
    unsigned image_width, image_height;
    Secret *secrets;
    float inset;
} Host;

void *vv_test_create(void) { return calloc(1, sizeof(Host)); }

static void discard(Secret *s) {
    vivid_secret_free(s->data, s->bytes);
    free(s->service);
    free(s->account);
    free(s);
}

static void destroy(void *data) {
    Host *h = data;
    if (!h) return;
    while (h->secrets) {
        Secret *next = h->secrets->next;
        discard(h->secrets);
        h->secrets = next;
    }
    free(h->clipboard);
    free(h->primary);
    free(h->image);
    free(h->metadata);
    free(h->picture);
    free(h);
}

static bool clipboard_set(void *data, const char *text, bool primary) {
    Host *h = data;
    char **slot = primary ? &h->primary : &h->clipboard, *next = vv_strdup(text);
    if (!next) return false;
    free(*slot);
    *slot = next;
    if (!primary) { free(h->metadata); h->metadata = NULL; }
    return true;
}

static bool store(void **slot, size_t *size, const void *data, size_t bytes) {
    void *next = malloc(bytes);
    if (!next) return false;
    free(*slot);
    *slot = memcpy(next, data, bytes);
    *size = bytes;
    return true;
}

static void *load(const void *from, size_t size, size_t *bytes) {
    void *out = from ? malloc(size) : NULL;
    if (!out) return NULL;
    *bytes = size;
    return memcpy(out, from, size);
}

static bool clipboard_set_with(void *data, const char *text, const void *metadata, size_t bytes) {
    Host *h = data;
    return clipboard_set(data, text, false) && store(&h->metadata, &h->metadata_bytes, metadata, bytes);
}

static void *clipboard_metadata(void *data, size_t *bytes) {
    const Host *h = data;
    return load(h->metadata, h->metadata_bytes, bytes);
}

static bool clipboard_set_picture(void *data, VividFormat format, const void *bytes, size_t n) {
    Host *h = data;
    h->format = format;
    return store(&h->picture, &h->picture_bytes, bytes, n);
}

static void *clipboard_picture(void *data, VividFormat *format, size_t *bytes) {
    const Host *h = data;
    *format = h->format;
    return load(h->picture, h->picture_bytes, bytes);
}

static char *clipboard(void *data, bool primary) {
    Host *h = data;
    const char *text = primary ? h->primary : h->clipboard;
    return text ? vv_strdup(text) : NULL;
}

static bool clipboard_set_image(void *data, unsigned w, unsigned height, const uint8_t *rgba) {
    Host *h = data;
    const size_t bytes = (size_t)w * height * 4;
    uint8_t *next = malloc(bytes);
    if (!next) return false;
    memcpy(next, rgba, bytes);
    free(h->image);
    h->image = next;
    h->image_width = w;
    h->image_height = height;
    return true;
}

static uint8_t *clipboard_image(void *data, unsigned *w, unsigned *height) {
    const Host *h = data;
    const size_t bytes = (size_t)h->image_width * h->image_height * 4;
    uint8_t *out = h->image ? malloc(bytes) : NULL;
    if (!out) return NULL;
    memcpy(out, h->image, bytes);
    *w = h->image_width;
    *height = h->image_height;
    return out;
}

static Secret **find(Host *h, const char *service, const char *account) {
    Secret **s = &h->secrets;
    while (*s && (strcmp((*s)->service, service) || strcmp((*s)->account, account))) s = &(*s)->next;
    return s;
}

static bool secret_delete(void *data, const char *service, const char *account) {
    Secret **slot = find(data, service, account), *s = *slot;
    if (!s) return false;
    *slot = s->next;
    discard(s);
    return true;
}

static bool secret_set(void *data, const char *service, const char *account, const void *bytes, size_t n) {
    Host *h = data;
    Secret *s = calloc(1, sizeof(*s));
    if (!s) return false;
    *s = (Secret){.service = vv_strdup(service), .account = vv_strdup(account),
        .data = malloc(n + 1), .bytes = n};
    if (!s->service || !s->account || !s->data) { discard(s); return false; }
    if (n) memcpy(s->data, bytes, n);
    secret_delete(data, service, account);
    s->next = h->secrets;
    h->secrets = s;
    return true;
}

static void *secret(void *data, const char *service, const char *account, size_t *n) {
    const Secret *s = *find(data, service, account);
    void *out = s ? malloc(s->bytes + 1) : NULL;
    if (!out) return NULL;
    memcpy(out, s->data, s->bytes);
    *n = s->bytes;
    return out;
}

static Vivid *window_open(void *data, Vivid *parent, const VividApp *app, void *state) {
    (void)data;
    return vv_window(parent->hub, app, state);
}

static bool window(void *data, Vivid *ui, VividCommand command) {
    (void)data;
    switch (command) {
        case VV_WINDOW_CLOSE: if (vv_close_window(ui)) ui->shown.hidden = true; return ui->shown.hidden;
        case VV_WINDOW_HIDE: ui->shown.hidden = true; return true;
        case VV_WINDOW_SHOW: case VV_WINDOW_RAISE: ui->shown.hidden = false; return true;
        case VV_WINDOW_MINIMIZE: ui->shown.minimized = true; return true;
        case VV_WINDOW_ZOOM: ui->shown.maximized = !ui->shown.maximized; return true;
        case VV_WINDOW_FULLSCREEN: ui->shown.fullscreen = !ui->shown.fullscreen; return true;
        default: return false;
    }
}

static bool window_frame(void *data, Vivid *ui, const VividRect *frame, bool move, bool resize) {
    (void)data;
    if (move) { ui->shown.frame.x = frame->x; ui->shown.frame.y = frame->y; }
    if (resize) { ui->shown.frame.w = frame->w; ui->shown.frame.h = frame->h; }
    return true;
}

static bool title(void *data, Vivid *ui, const char *text) { (void)data; (void)ui; (void)text; return true; }
static bool edited(void *data, Vivid *ui, bool on) { (void)data; (void)ui; (void)on; return true; }

static bool changed(void *data, Vivid *ui) { (void)data; (void)ui; return true; }

static bool window_inset(void *data, Vivid *ui, float points) {
    (void)ui;
    ((Host *)data)->inset = points;
    return true;
}

static void window_decorations(void *data, const Vivid *ui, VividDecorations *out) {
    out->tiled = ui->shown.fullscreen || ui->shown.maximized ? 15 : 0;
    out->inset = ((const Host *)data)->inset;
}

static size_t displays(void *data, VividDisplay *out, size_t capacity) {
    (void)data;
    if (capacity && out) out[0] = (VividDisplay){.bounds = {0, 0, 1440, 900}, .work = {0, 24, 1440, 876},
                                                 .scale = 1, .primary = true, .name = "Test"};
    if (capacity && out) vv_display_id(out[0].id, "Test");
    return 1;
}

static bool window_display(void *data, const Vivid *ui, VividDisplay *out) {
    (void)ui;
    return displays(data, out, 1);
}

const VvHost vv_test_host = {
    .close = destroy,
    .clipboard_set = clipboard_set, .clipboard = clipboard, .clipboard_set_image = clipboard_set_image,
    .clipboard_image = clipboard_image, .secret_set = secret_set, .secret = secret,
    .secret_delete = secret_delete, .window_open = window_open, .window = window,
    .window_frame = window_frame, .title = title, .edited = edited, .displays = displays,
    .clipboard_set_with = clipboard_set_with, .clipboard_metadata = clipboard_metadata,
    .clipboard_set_picture = clipboard_set_picture, .clipboard_picture = clipboard_picture,
    .window_decorate = changed, .window_backdrop = changed, .window_inset = window_inset,
    .window_decorations = window_decorations, .window_display = window_display,
};
