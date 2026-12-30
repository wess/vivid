#include "check.h"
#if defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define SANITIZED 1
#endif
#elif defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define SANITIZED 1
#endif
#if defined(SANITIZED)
static size_t live(void) { return 0; }
#elif defined(__APPLE__)
#include <malloc/malloc.h>
static size_t live(void) { malloc_statistics_t s; malloc_zone_statistics(NULL, &s); return s.size_in_use; }
#elif defined(__GLIBC__)
#include <malloc.h>
static size_t live(void) { return mallinfo2().uordblks; }
#else
static size_t live(void) { return 0; }
#endif

typedef struct { VividEditor *editor; unsigned step; } State;

static void paint(Vivid *ui, VividRect b, void *context) {
    VividPath *path = vivid_path();
    vivid_path_move(path, 0, 0);
    vivid_path_line(path, 20, (float)*(unsigned *)context);
    vivid_path_line(path, 5, 30);
    vivid_draw_fill(ui, path, (VividPoint){b.x, b.y}, 1, false, VV_COLOR(0xffffff));
    vivid_path_free(path);
}

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    const VividId list = VV_NODE(ui, VV_ROOT, .key = "list", .role = VV_SCROLL, .keep_scroll = true,
        .width = 300, .height = 200);
    for (unsigned i = 0; i < 40 + s->step % 200; ++i) {
        const VividKey key = vivid_indexkey(vivid_key("row"), s->step * 7 + i);
        unsigned *mine = vivid_state(ui, key, sizeof(*mine), NULL);
        if (mine) *mine = i;
        VV_NODE(ui, list, .id = key, .role = VV_BUTTON, .action = 1, .tooltip = "row",
            .ink = VV_COLOR(0xffffff), .x_fraction = vivid_tween(ui, key, (float)(s->step % 2), 0.2f,
            VV_EASE_OUT), .text = vivid_format(ui, "Row %u at step %u", i, s->step));
    }
    VV_NODE(ui, VV_ROOT, .key = "edit", .role = VV_TEXTBOX, .editor = s->editor, .wrap = true, .width = 200,
        .height = 60, .ink = VV_COLOR(0xffffff));
    VV_NODE(ui, VV_ROOT, .paint = paint, .paint_context = (void *)&s->step, .width = 40, .height = 40);
    uint8_t pixels[16 * 16 * 4];
    memset(pixels, (int)(s->step & 255), sizeof(pixels));
    const VividImage image = vivid_image_update(ui, vivid_key("moving"), 16, 16, pixels, 64);
    VV_NODE(ui, VV_ROOT, .role = VV_IMAGE, .image = image, .width = 16, .height = 16);
}

static void run(Vivid *ui, State *s, unsigned frames, double *time) {
    for (unsigned i = 0; i < frames; ++i, ++s->step) {
        *time += 0.016;
        if (s->step % 5 == 0) { vivid_focus(ui, "edit"); vivid_text(ui, "typing "); }
        if (s->step % 300 == 0) vivid_editor_set(s->editor, "");
        vivid_scroll(ui, 20, 20, 0, (float)(s->step % 30), 0);
        vivid_pointer(ui, 20, (float)(s->step % 180), -1);
        vivid_poll(ui, *time);
        vivid_frame(ui, 400, 300 + (float)(s->step % 3), s->step % 50 ? 1 : 2, *time);
    }
}

int main(void) {
    size_t before = 0;
    double time = 1;
    State s = {0};
    for (unsigned i = 0; i < 30; ++i) {
        s = (State){.editor = vivid_editor((VividEditorOptions){.multiline = true})};
        Vivid *ui = vivid_create(&(VividApp){.view = view}, &s);
        run(ui, &s, 60, &time);
        vivid_destroy(ui);
        vivid_editor_free(s.editor);
        if (i == 9) before = live();
    }
    const size_t windows = live();
    printf("windows: %zu then %zu bytes\n", before, windows);
    CHECK(windows <= before + 64 * 1024);
    s = (State){.editor = vivid_editor((VividEditorOptions){.multiline = true})};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &s);
    run(ui, &s, 3000, &time);
    const size_t own = vivid_stats(ui).cpu_bytes, half = live();
    run(ui, &s, 6000, &time);
    printf("frames: %zu then %zu bytes, engine %zu then %zu\n", half, live(), own, vivid_stats(ui).cpu_bytes);
    CHECK(live() <= half + 512 * 1024);
    CHECK(vivid_stats(ui).cpu_bytes <= own + 256 * 1024);
    vivid_destroy(ui);
    vivid_editor_free(s.editor);
    return REPORT("soak");
}
