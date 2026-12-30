#ifndef VIVID_MAC_H
#define VIVID_MAC_H

#include "../../internal.h"
#include "objc.h"

enum { MAC_FRAMES = 3 };

typedef struct { id texture; uint64_t version, revision; } MacTexture;

typedef struct {
    id device, queue, pipeline;
    MacTexture *textures;
    unsigned count, capacity;
    uint64_t generation;
} MacMetal;

typedef struct {
    id layer, buffers[MAC_FRAMES], submitted[MAC_FRAMES];
    size_t sizes[MAC_FRAMES];
    unsigned index;
} MacSurface;

typedef struct MacApp MacApp;

typedef struct {
    MacApp *app;
    Vivid *ui;
    id window, view, tracking;
    MacSurface surface;
    unsigned drawn;
    bool closed, ready, tried, held_secondary, drawing, shrunk;
    bool marked, command;
    double tried_at, last, first_at;
    VividRect *restore;
} MacWindow;

struct MacApp {
    VvHub *hub;
    id delegate, tray, dock_menu, menu;
    id releases;
    unsigned tray_action;
    MacMetal metal;
    MacWindow **windows;
    unsigned count, capacity;
    CFRunLoopSourceRef source;
    CFRunLoopObserverRef observer;
    CFRunLoopTimerRef timer;
    CFRunLoopRef loop;
    unsigned limit, frames;
    Vivid *main;
    int result;
    bool pumping, quitting, stopped;
    bool secure;
    bool method;
    uint64_t source_id;
    unsigned losses;
    double retry;
};

bool mac_metal_open(MacMetal *metal);
void mac_metal_close(MacApp *app);
bool mac_surface_open(MacMetal *metal, MacSurface *surface, bool opaque);
bool mac_surface_close(MacSurface *surface);
/* One when a frame was submitted, zero when no drawable was free, and below zero on failure. */
int mac_metal_draw(MacApp *app, MacWindow *window, bool resizing);

bool mac_metal_recover(MacApp *app);
void mac_surface_shrink(MacWindow *window);

bool mac_view_register(void);
id mac_view_create(MacWindow *window, CGRect frame);
char *mac_paths(id pasteboard);
MacWindow *mac_view_window(id view);
Vivid *mac_view_ui(id view); /* NULL once the window is closed. */
bool mac_offered(const MacWindow *window, id event);

VividKeystroke mac_stroke(const MacApp *app, id event); /* Its text lasts as long as the event. */
unsigned mac_modifiers(Ulong flags);
uint32_t mac_key_at(void *data, VividKeyboardKey us);
bool mac_keyboard(void *data, VividKeyboardLayout *out);
void mac_keyboard_changed(MacApp *app);
void mac_set_cursor(VividCursor cursor);
void mac_show_cursor(void);
void mac_releases(MacApp *app, bool watch);

bool mac_method_register(Class view);
void mac_settle(MacWindow *window);

bool mac_window_register(void);
MacWindow *mac_window_owner(id window);
MacWindow *mac_window_open(MacApp *app, Vivid *ui, MacWindow *parent);
void mac_window_close(MacApp *app, MacWindow *window);
bool mac_window_ask(MacWindow *window);
void mac_window_state(MacWindow *window);
bool mac_window_visible(const MacWindow *window);
bool mac_window_render(MacWindow *window, bool resizing);
bool mac_window_command(void *data, Vivid *ui, VividCommand command);
bool mac_window_frame(void *data, Vivid *ui, const VividRect *frame, bool move, bool resize);
bool mac_window_title(void *data, Vivid *ui, const char *title);
bool mac_window_edited(void *data, Vivid *ui, bool edited);
void mac_window_twice(MacWindow *window);
VividRect mac_flipped(CGRect r);

size_t mac_displays(void *data, VividDisplay *displays, size_t capacity);
bool mac_window_display(void *data, const Vivid *ui, VividDisplay *out);
bool mac_display_center(id window, const char *display);

void mac_backdrop(MacWindow *window);
bool mac_window_backdrop(void *data, Vivid *ui);

void mac_tab_group(MacWindow *window, const char *name);
bool mac_tab_select(MacWindow *window, VividCommand command);
bool mac_window_tab_group(void *data, Vivid *ui, const char *name);
size_t mac_window_tabs(void *data, Vivid *ui, VividWindowTab *tabs, size_t capacity);
size_t mac_windows(void *data, Vivid **windows, size_t capacity);

bool mac_clipboard_set_with(void *data, const char *text, const void *metadata, size_t bytes);
void *mac_clipboard_metadata(void *data, size_t *bytes);
char *mac_clipboard_files(void *data);
bool mac_clipboard_set_picture(void *data, VividFormat format, const void *bytes, size_t n);
void *mac_clipboard_picture(void *data, VividFormat *format, size_t *bytes);

void mac_line(char **list, const char *item);
MacWindow *mac_find(const MacApp *app, const Vivid *ui);
MacWindow *mac_front(const MacApp *app);
MacApp *mac_current(void);
void mac_wake(void *data);
bool mac_quit(MacApp *app);
void mac_stop(MacApp *app);

void mac_menu_default(MacApp *app, const char *name);
bool mac_menus(void *data, Vivid *ui, const VividMenuItem *items, size_t count);
bool mac_dock_menu(void *data, Vivid *ui, const VividMenuItem *items, size_t count);
bool mac_tray(void *data, Vivid *ui, const VividTray *tray);
void mac_tray_close(MacApp *app);
void mac_menu_update(MacApp *app, id menu);

bool mac_clipboard_set(void *data, const char *text, bool primary);
bool mac_clipboard_set_secret(void *data, const char *text);
char *mac_clipboard(void *data, bool primary);
bool mac_clipboard_set_image(void *data, unsigned w, unsigned h, const uint8_t *rgba);
uint8_t *mac_clipboard_image(void *data, unsigned *w, unsigned *h);
bool mac_open(void *data, const char *target, int how);
bool mac_pick(void *data, Vivid *ui, const VividPicker *picker, unsigned action);
bool mac_prompt(void *data, Vivid *ui, const VividPrompt *prompt, unsigned action);
bool mac_recent(void *data, const char *path);
bool mac_dock(void *data, bool visible);
char *mac_app_path(void *data);
char *mac_helper(void *data, const char *name);
bool mac_url_scheme(void *data, Vivid *ui, const char *scheme, unsigned action);
id mac_image(unsigned w, unsigned h, const uint8_t *rgba); /* An NSImage. The caller releases it. */

extern const VvWebHost mac_web;

extern const VvCaptureHost mac_capture;

bool mac_secret_set(void *data, const char *service, const char *account, const void *bytes, size_t n);
void *mac_secret(void *data, const char *service, const char *account, size_t *n);
bool mac_secret_delete(void *data, const char *service, const char *account);

#endif
