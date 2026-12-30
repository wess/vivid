#ifndef VIVID_LINUX_HOST_H
#define VIVID_LINUX_HOST_H

#include "../../gpu/vulkan.h"

#include <poll.h>

typedef struct LinuxApp LinuxApp;
typedef struct LinuxBus LinuxBus;

typedef struct {
    unsigned references;
    const char *type;
    bool secret;
    size_t bytes, extra; /* The metadata follows the text and its zero byte. */
    uint8_t data[];
} LinuxClip;
#define LINUX_HINT "x-kde-passwordManagerHint"
#define LINUX_TRANSFER 20.0 /* Most seconds that another program may take to hand over the clipboard. */

enum { LINUX_MENU = 1, LINUX_MINIMIZE = 2, LINUX_MAXIMIZE = 4, LINUX_FULLSCREEN = 8 };

/* First in the windows of X11 and Wayland. */
typedef struct LinuxWindow {
    LinuxApp *app;
    Vivid *ui;
    VvVkWindow *surface; /* NULL after the GPU was lost. */
    struct LinuxWindow *parent;
    struct LinuxWindow *prompt;
    char *id;
    unsigned width, height;
    float scale;
    unsigned drawn, losses;
    unsigned grips;
    unsigned edges;
    unsigned tiled;
    unsigned lacks;
    float inset;
    bool framed;
    bool clear;
    bool closed, drawing;
    bool held;
    bool taken;
    bool gone;
    double last, interval, pressed;
    VividPoint press;
    void (*release)(void *state);
} LinuxWindow;

typedef struct {
    const char *extension;
    VvVkSurface surface;
    bool paced;
    bool (*open)(LinuxApp *app);
    void (*close)(LinuxApp *app);
    bool (*prepare)(LinuxApp *app, struct pollfd *poll);
    bool (*dispatch)(LinuxApp *app, short events);
    double (*tick)(LinuxApp *app, double now);
    LinuxWindow *(*window_open)(LinuxApp *app, Vivid *ui, LinuxWindow *parent);
    void (*window_show)(LinuxWindow *window);
    void (*window_close)(LinuxWindow *window);
    bool (*visible)(const LinuxWindow *window);
    bool (*away)(const LinuxWindow *window);
    void (*drawing)(LinuxWindow *window);
    void (*drew)(LinuxWindow *window, bool submitted);
    bool (*command)(LinuxWindow *window, VividCommand command);
    bool (*grip)(LinuxWindow *window, unsigned edges);
    bool (*frame)(LinuxWindow *window, const VividRect *frame, bool move, bool resize);
    void (*title)(LinuxWindow *window, const char *title);
    void (*decorate)(LinuxWindow *window);
    void (*refit)(LinuxWindow *window);
    bool (*menu)(LinuxWindow *window, VividPoint at);
    bool (*backdrop)(LinuxWindow *window);
    void (*native)(const LinuxWindow *window, VividNative *out);
    bool (*display)(const LinuxWindow *window, VividDisplay *out);
    void (*named)(LinuxWindow *window);
    LinuxWindow *(*focus)(LinuxApp *app);
    size_t (*order)(LinuxApp *app, Vivid **out, size_t capacity);
    size_t (*displays)(LinuxApp *app, VividDisplay *out, size_t capacity);
    void (*cursor)(LinuxWindow *window, VividCursor cursor);
    void (*caret)(LinuxWindow *window, bool active, VividRect caret);
    bool (*keyboard)(LinuxApp *app, VividKeyboardLayout *out);
    uint32_t (*key_at)(LinuxApp *app, uint32_t code);
    bool (*offer)(LinuxApp *app, LinuxClip *clip, bool primary);
    LinuxClip *(*offered)(LinuxApp *app, bool primary);
    /* The caller frees it. */
    uint8_t *(*receive)(LinuxApp *app, const char *const *types, bool primary,
        size_t *bytes, unsigned *which);
    char *(*handle)(LinuxWindow *window);
    const VvCaptureHost *(*capture)(LinuxApp *app);
} LinuxBackend;

typedef void (*LinuxReady)(void *data, short events);
typedef struct { int fd; short events; LinuxReady ready; void *data; } LinuxWatch;

struct LinuxApp {
    VvHost host;
    VvHub *hub;
    Vivid *main;
    const LinuxBackend *back;
    void *link;
    LinuxBus *bus;
    VvVk *vk;
    LinuxWindow **windows;
    unsigned count, capacity;
    LinuxWatch *watches;
    struct pollfd *polls;
    unsigned watch_count, watch_capacity, poll_capacity;
    int wake;
    unsigned limit, frames;
    double retry;
    int result;
    bool quitting, stopped;
};

extern const LinuxBackend linux_x11, linux_wayland;

void linux_wake(void *app);
void linux_stop(LinuxApp *app);
bool linux_quit(LinuxApp *app);
LinuxWindow *linux_place(LinuxApp *app, Vivid *ui, LinuxWindow *parent);
bool linux_watch(LinuxApp *app, int fd, short events, LinuxReady ready, void *data);
void linux_unwatch(LinuxApp *app, int fd);

bool linux_gpu_ready(LinuxWindow *window);
void linux_gpu_lost(LinuxWindow *window);
void linux_gpu_shrink(LinuxWindow *window);

LinuxWindow *linux_find(const LinuxApp *app, const Vivid *ui);
Vivid *linux_live(const LinuxWindow *window);
void linux_ask(LinuxWindow *window);
void linux_active(LinuxWindow *window, bool active);
void linux_state(LinuxWindow *window, VividWindowState state);
void linux_resized(LinuxWindow *window, unsigned width, unsigned height, float scale);
void linux_render(LinuxWindow *window);
bool linux_command(void *app, Vivid *ui, VividCommand command);
VividSize linux_least(const VividApp *app);
VividSize linux_most(const VividApp *app);
bool linux_resizable(const LinuxWindow *window);
bool linux_undecorated(const VividApp *app);

bool linux_own(const LinuxWindow *window);
float linux_shadow(const LinuxWindow *window, unsigned edge);
void linux_window_decorations(void *app, const Vivid *ui, VividDecorations *out);
bool linux_window_decorate(void *app, Vivid *ui);
bool linux_window_inset(void *app, Vivid *ui, float points);
bool linux_window_menu(void *app, Vivid *ui, VividPoint at);
bool linux_window_backdrop(void *app, Vivid *ui);
bool linux_window_native(void *app, const Vivid *ui, VividNative *out);
bool linux_window_display(void *app, const Vivid *ui, VividDisplay *out);
size_t linux_windows(void *app, Vivid **out, size_t capacity);
Vivid *linux_window_active(void *app);
bool linux_window_app_id(void *app, Vivid *ui, const char *id);
const char *linux_id(const LinuxWindow *window);
bool linux_gpu(void *app, VividGpu *out);

bool linux_marking(Vivid *ui);
void linux_pointer(LinuxWindow *window, VividPointer event);
void linux_route(LinuxWindow *window, Vivid *ui, VividPointer event);
void linux_left(LinuxWindow *window);
void linux_gone(LinuxWindow *window);
void linux_release(LinuxWindow *window);
void linux_wheel(LinuxWindow *window, VividWheel wheel);
/* Text without a key comes from an input method. */
void linux_key_down(LinuxWindow *window, VividKeystroke stroke);
void linux_cursor(void *app, Vivid *ui, VividCursor cursor);
VividCursor linux_edge_cursor(unsigned edges, VividCursor other);

VividKeyboardKey linux_key(uint32_t keysym);
VividKeyboardKey linux_key_place(uint32_t code); /* Counts from 8, like X11 and XKB. */

const char *linux_cursor_name(VividCursor cursor);
const char *linux_cursor_old(VividCursor cursor);

LinuxClip *linux_clip(const void *data, size_t bytes, const char *type);
LinuxClip *linux_clip_hold(LinuxClip *clip);
void linux_clip_drop(LinuxClip *clip);
bool linux_clipboard_set(void *app, const char *text, bool primary);
bool linux_clipboard_set_secret(void *app, const char *text);
char *linux_clipboard(void *app, bool primary);
bool linux_clipboard_set_image(void *app, unsigned w, unsigned h, const uint8_t *rgba);
uint8_t *linux_clipboard_image(void *app, unsigned *w, unsigned *h);

bool linux_clipboard_set_with(void *app, const char *text, const void *metadata, size_t bytes);
void *linux_clipboard_metadata(void *app, size_t *bytes);
char *linux_clipboard_files(void *app);
bool linux_clipboard_set_picture(void *app, VividFormat format, const void *bytes, size_t n);
void *linux_clipboard_picture(void *app, VividFormat *format, size_t *bytes);

char *linux_paths(const char *uris); /* The caller frees it. */
char *linux_uri(const char *path);   /* The caller frees it. */
char *linux_clean(const char *text);

bool linux_open(void *app, const char *target, int how);
char *linux_app_path(void *app);
char *linux_helper(void *app, const char *name);

void linux_bus_open(LinuxApp *app);
void linux_bus_close(LinuxApp *app);
void linux_bus_poll(LinuxApp *app);
bool linux_bus_present(void);
void linux_settings(LinuxApp *app);
bool linux_pick(void *app, Vivid *ui, const VividPicker *picker, unsigned action);
bool linux_reveal(LinuxApp *app, const char *path);

bool linux_prompt(void *app, Vivid *ui, const VividPrompt *prompt, unsigned action);

bool linux_secret_set(void *app, const char *service, const char *account, const void *data, size_t n);
void *linux_secret(void *app, const char *service, const char *account, size_t *n);
bool linux_secret_delete(void *app, const char *service, const char *account);

#endif
