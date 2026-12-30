#ifndef VIVID_WINDOW_H
#define VIVID_WINDOW_H

#include <vivid/app.h>

/* Opens another window. Its state must outlive it. Returns NULL when the host can't. */
Vivid *vivid_open(Vivid *ui, const VividApp *window, void *state);

typedef enum {
    VV_WINDOW_CLOSE, VV_WINDOW_HIDE, VV_WINDOW_SHOW, VV_WINDOW_RAISE, VV_WINDOW_MINIMIZE,
    VV_WINDOW_ZOOM, VV_WINDOW_FULLSCREEN,
    VV_WINDOW_DRAG, /* Moves the window with the pointer until release. */
    VV_APP_HIDE, VV_APP_HIDE_OTHERS, VV_APP_SHOW_ALL, VV_APP_QUIT,
    VV_WINDOW_MERGE_TABS, VV_WINDOW_MOVE_TAB, VV_WINDOW_TAB_OVERVIEW,
    VV_WINDOW_CHARACTERS, /* The system's emoji and symbol picker. */
    VV_WINDOW_NEXT_TAB, VV_WINDOW_PREVIOUS_TAB,
    VV_WINDOW_SELECT_TAB, /* Shows this window's tab, without taking the focus from another program. */
    VV_WINDOW_TAB_BAR     /* Shows or hides the tab bar. */
} VividCommand;
bool vivid_window(Vivid *ui, VividCommand command);
/* Refuses the VV_CLOSE or VV_QUIT being handled. */
void vivid_keep_open(Vivid *ui);

typedef struct {
    VividRect frame; /* In screen points, from the top left of the primary display. */
    bool active, hidden, minimized, maximized, fullscreen, edited;
} VividWindowState;
VividWindowState vivid_window_state(const Vivid *ui);
bool vivid_window_resize(Vivid *ui, float width, float height);
bool vivid_window_move(Vivid *ui, float x, float y);
bool vivid_window_title(Vivid *ui, const char *title);
/* Changes the application ID of one open window, by which the desktop groups windows and finds their
   icon. Linux only. At most 255 bytes. */
bool vivid_window_app_id(Vivid *ui, const char *id);
/* Shows the unsaved mark where the platform has one. */
bool vivid_edited(Vivid *ui, bool edited);

typedef struct {
    VividRect bounds, work; /* Work excludes the menu bar and the Dock or taskbar. */
    float scale;
    bool primary;
    char name[64];
    char id[40]; /* The same each time this display is there. Empty when the system can't tell. */
} VividDisplay;
size_t vivid_displays(const Vivid *ui, VividDisplay *displays, size_t capacity);
/* The display that the window is on. */
bool vivid_window_display(const Vivid *ui, VividDisplay *display);

/* The application's open windows, the front one first. Returns how many there are, and zero where
   the system doesn't tell their order, as on Wayland. */
size_t vivid_windows(const Vivid *ui, Vivid **windows, size_t capacity);
/* The application's window that has the keyboard, or NULL while another program has it. */
Vivid *vivid_window_active(const Vivid *ui);

/* Starts an interactive resize from an edge, for windows without a frame. */
typedef enum {
    VV_EDGE_TOP = 1, VV_EDGE_BOTTOM = 2, VV_EDGE_LEFT = 4, VV_EDGE_RIGHT = 8
} VividEdge;
bool vivid_window_grip(Vivid *ui, unsigned edges);

/* Who draws the title bar and the edges. On Linux both the system and the application can. */
typedef struct {
    bool own; /* The application draws them. */
    unsigned tiled; /* VividEdge bits of the sides that touch another window or the end of the screen.
                       These need no shadow, round corners or resize edge. */
    float inset; /* From vivid_window_inset. */
    bool menu, minimize, maximize, fullscreen; /* What the system can do. Leave out the other buttons. */
} VividDecorations;
VividDecorations vivid_window_decorations(const Vivid *ui);
/* Changes VividApp.frame while the window is open. Linux only. The compositor has the last word,
   which vivid_window_decorations tells. */
bool vivid_window_decorate(Vivid *ui, VividFrame frame);
/* The border that the application draws its own shadow in, so that the system aligns the window by
   what is inside. Linux only. */
bool vivid_window_inset(Vivid *ui, float points);
/* Opens the window manager's menu at a point of the window. Linux only. */
bool vivid_window_menu(Vivid *ui, float x, float y);

/* Changes VividApp.backdrop and VividApp.clear while the window is open. On Windows and X11, only a
   window that opened transparent or blurred can become so again. */
bool vivid_window_backdrop(Vivid *ui, VividBackdrop backdrop, VividColor clear);

/* The system's own objects, for libraries that need them. They belong to Vivid, and last as long as
   the window is open. */
typedef enum {
    VV_NATIVE_NONE, VV_NATIVE_MAC, VV_NATIVE_WINDOWS, VV_NATIVE_X11, VV_NATIVE_WAYLAND
} VividNativeKind;
typedef struct {
    VividNativeKind kind;
    void *window;           /* NSWindow, HWND or wl_surface. */
    void *view;             /* NSView. */
    void *display;          /* HINSTANCE, Xlib Display or wl_display. */
    unsigned long id;       /* X11 window. */
    unsigned long visual;   /* X11 visual. */
    int screen;             /* X11 screen. */
    const char *compositor; /* "Wayland" or "X11" on Linux, and "" elsewhere. */
} VividNative;
VividNative vivid_window_native(const Vivid *ui);

/* macOS tabs. A window has none while its tab bar is hidden. */
typedef struct {
    Vivid *ui;
    const char *title; /* Frame storage. */
    bool selected;
} VividWindowTab;
size_t vivid_window_tabs(Vivid *ui, VividWindowTab *tabs, size_t capacity);
/* Changes VividApp.tab_group while the window is open. NULL keeps it out of tabs. */
bool vivid_window_tab_group(Vivid *ui, const char *name);

#endif
