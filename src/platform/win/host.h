#ifndef VIVID_WIN_HOST_H
#define VIVID_WIN_HOST_H

#include "../../gpu/d3d.h"

#include <dwmapi.h>

#define WIN_SERVICE L"VividService"
enum { WIN_WAKE = WM_APP + 1, WIN_TRAY };

typedef struct WinApp WinApp;
typedef struct WinDrop WinDrop;
typedef struct WinAsk WinAsk;
typedef struct WinTray WinTray;
typedef struct WinEngine WinEngine;
typedef struct WinJump WinJump;

typedef struct {
    WinApp *app;
    Vivid *ui;
    HWND hwnd;
    D3dSurface surface;
    WinDrop *drop;
    VividRect *restore;
    DWORD style, extended;
    unsigned dpi, drawn;
    bool closed, ready, opening, drawing, waiting, clear, shrunk;
    double hold;
    WINDOWPLACEMENT placement;
    bool fullscreen;

    unsigned held;
    VividArea area;
    unsigned commands;
    POINT at, click;
    LONG click_time;
    int click_button, clicks;
    bool inside, typing;
    bool composing, marked, dropping;
    WCHAR high;
    bool accent;
    bool waking;
} WinWindow;

struct WinApp {
    VvHub *hub;
    Vivid *main;
    D3d gpu;
    WinWindow **windows;
    unsigned count, capacity;
    HWND service;
    HANDLE wake;
    HWINEVENTHOOK hook;
    atomic_uint modal; /* Above zero inside a loop that the system runs. */
    WinAsk *asks;
    WinTray *tray;
    WinJump *jump;
    WinEngine *engine;
    unsigned limit, frames, losses;
    double lost;
    HKL layout;
    int result;
    bool pumping, quitting, stopped, settings, ole;
};

WinWindow *win_find(const WinApp *app, const Vivid *ui);
Vivid *win_front(const WinApp *app);
void win_wake(void *data);
bool win_quit(WinApp *app);
double win_pump(WinApp *app);

LRESULT win_modal(WinApp *app, HWND hwnd, UINT message, WPARAM wp, LPARAM lp);
void win_modal_begin(WinApp *app);
void win_modal_end(WinApp *app);
bool win_service_open(WinApp *app);
void win_service_close(WinApp *app);

bool win_surface(WinWindow *window);
bool win_recover(WinApp *app);

WinWindow *win_window_open(WinApp *app, Vivid *ui, WinWindow *parent);
void win_window_close(WinWindow *window);
bool win_window_ask(WinWindow *window);
bool win_window_visible(const WinWindow *window);
void win_window_render(WinWindow *window);
void win_window_shrink(WinWindow *window);
void win_window_state(WinWindow *window);

bool win_command(void *data, Vivid *ui, VividCommand command);
bool win_grip(void *data, Vivid *ui, unsigned edges);
bool win_place(void *data, Vivid *ui, const VividRect *frame, bool move, bool resize);
bool win_title(void *data, Vivid *ui, const char *title);
void win_fullscreen(WinWindow *window, bool on);

extern const WCHAR win_class[];
bool win_class_open(void);

DWORD win_style(const VividApp *app);
DWORD win_extended(const VividApp *app);
RECT win_margins(const WinWindow *window, unsigned dpi);
VividArea win_area(const WinWindow *window, POINT screen);
bool win_frame(WinWindow *window, UINT message, WPARAM wp, LPARAM lp, LRESULT *out);

bool win_mouse(WinWindow *window, UINT message, WPARAM wp, LPARAM lp, LRESULT *out);
void win_move(WinWindow *window, POINT client, bool frame);
void win_press(WinWindow *window, VividButton button, POINT client);
void win_release(WinWindow *window);

bool win_key(WinApp *app, const MSG *message);
bool win_type(WinWindow *window, UINT message, WPARAM wp, LPARAM lp);
unsigned win_modifiers(void);
uint32_t win_key_at(void *data, VividKeyboardKey us);
bool win_keyboard(void *data, VividKeyboardLayout *out);

bool win_ime(WinWindow *window, UINT message, WPARAM wp, LPARAM lp, LRESULT *out);
void win_ime_commit(WinWindow *window);
bool win_ime_settle(WinWindow *window);
void win_caret(void *data, Vivid *ui, bool active, VividRect caret);

void win_cursor(void *data, Vivid *ui, VividCursor cursor);
void win_cursor_set(VividCursor cursor);

WinDrop *win_drop_open(WinWindow *window);
char *win_paths(void *drop); /* One path in each line. The caller frees it. */
void win_drop_close(WinDrop *drop, HWND hwnd);

VividRect win_points(const RECT *pixels);
RECT win_pixels(VividRect points, unsigned *dpi);
unsigned win_dpi(HMONITOR monitor);
size_t win_displays(void *data, VividDisplay *displays, size_t capacity);
bool win_window_display(void *data, const Vivid *ui, VividDisplay *out);
HMONITOR win_display_find(const char *id);
bool win_display_name(unsigned index, WCHAR name[CCHDEVICENAME]);

void win_theme_read(WinApp *app);
void win_theme_apply(const WinWindow *window);
bool win_window_backdrop(void *data, Vivid *ui);
bool win_light_taskbar(void);
bool win_blurs(void);

bool win_clipboard_open(void *data);
bool win_clipboard_put(unsigned format, const void *bytes, size_t n);
bool win_clipboard_set(void *data, const char *text, bool primary);
bool win_clipboard_set_secret(void *data, const char *text);
bool win_clipboard_set_with(void *data, const char *text, const void *metadata, size_t bytes);
char *win_clipboard(void *data, bool primary);
bool win_clipboard_set_image(void *data, unsigned w, unsigned h, const uint8_t *rgba);
uint8_t *win_clipboard_image(void *data, unsigned *w, unsigned *h);

size_t win_bitmap_start(const uint8_t *dib, size_t bytes);
uint8_t *win_bitmap_file(const uint8_t *dib, size_t bytes);

/* The caller frees what these return. */
bool win_clipboard_put_metadata(const void *metadata, size_t bytes);
void *win_clipboard_metadata(void *data, size_t *bytes);
char *win_clipboard_files(void *data);
bool win_clipboard_set_picture(void *data, VividFormat format, const void *bytes, size_t n);
void *win_clipboard_picture(void *data, VividFormat *format, size_t *bytes);

size_t win_windows(void *data, Vivid **out, size_t capacity);
bool win_window_native(void *data, const Vivid *ui, VividNative *out);
bool win_gpu(void *data, VividGpu *out);

char *win_helper(void *data, const char *name);
bool win_open(void *data, const char *target, int how);
bool win_recent(void *data, const char *path);
char *win_app_path(void *data);
bool win_characters(void);

/* Dialogs run on their own threads, so windows keep drawing. */
struct WinAsk {
    WinAsk *next;
    WinApp *app;
    Vivid *ui;
    HWND owner;
    HANDLE thread;
    DWORD id;
    unsigned action;
    bool prompt, folders, multiple, save;
    VividLevel level;
    WCHAR *title, *button, *directory, *name, *detail;
    WCHAR **list;
    unsigned count;
    char *files;
    int64_t answer;
    atomic_int state;
};
bool win_pick(void *data, Vivid *ui, const VividPicker *picker, unsigned action);
bool win_prompt(void *data, Vivid *ui, const VividPrompt *prompt, unsigned action);
void win_asks(WinApp *app);
void win_asks_cancel(WinApp *app, const Vivid *ui);
bool win_prompt_ready(void);
void win_dialog(WinAsk *ask);

bool win_tray(void *data, Vivid *ui, const VividTray *tray);
void win_tray_event(WinApp *app, WPARAM wp, LPARAM lp);
void win_tray_refresh(WinApp *app, bool lost);
void win_tray_close(WinApp *app);
typedef struct { unsigned action; VividSystemItem system; bool disabled; } WinChoice;
typedef struct { HMENU menu; WinChoice *choices; unsigned count, capacity; } WinMenu;
bool win_menu_open(WinMenu *menu, const VividMenuItem *items, size_t count);
void win_menu_check(const WinMenu *menu, Vivid *ui);
void win_menu_close(WinMenu *menu);
void win_menu_run(WinApp *app, const WinMenu *menu, unsigned id);

WCHAR *win_identity(const Vivid *ui);
bool win_dock_menu(void *data, Vivid *ui, const VividMenuItem *items, size_t count);
bool win_jump_send(const Vivid *ui, unsigned action);
bool win_jump_take(WinApp *app, UINT message, WPARAM action);
void win_jump_run(WinApp *app);

extern const VvWebHost win_web;
void win_webs_moved(const WinWindow *window);
void win_webs_focus(const WinWindow *window, bool leaves);
void win_engine_lost(WinApp *app);
void win_engine_close(WinApp *app);

extern const VvCaptureHost win_capture;

bool win_secret_set(void *data, const char *service, const char *account, const void *bytes, size_t n);
void *win_secret(void *data, const char *service, const char *account, size_t *n);
bool win_secret_delete(void *data, const char *service, const char *account);

#endif
