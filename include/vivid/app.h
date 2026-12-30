#ifndef VIVID_APP_H
#define VIVID_APP_H

#include <vivid/node.h>

typedef void (*VividView)(Vivid *ui, const void *state);
typedef bool (*VividUpdate)(void *state, VividEvent event);

typedef enum { VV_WINDOW_NORMAL, VV_WINDOW_POPUP, VV_WINDOW_FLOATING } VividWindowKind;
typedef enum { VV_BACKDROP_OPAQUE, VV_BACKDROP_TRANSPARENT, VV_BACKDROP_BLURRED } VividBackdrop;
typedef enum {
    VV_FRAME_SYSTEM,     /* The platform's title bar. */
    VV_FRAME_HIDDEN,     /* Content fills the title bar. macOS keeps the traffic lights. */
    VV_FRAME_NONE        /* No title bar or window buttons. */
} VividFrame;

typedef struct {
    const char *title;
    unsigned width, height;
    VividColor clear;
    unsigned nodes, instances; /* Upper limits. Zero selects 65,536 and 262,144. */
    VividView view;
    VividUpdate update;

    unsigned min_width, min_height; /* Zero selects 480 by 360. */
    unsigned max_width, max_height;
    const char *id; /* Reverse-DNS application ID, such as "io.example.notes". */
    VividWindowKind kind;
    VividFrame frame;
    VividBackdrop backdrop;
    VividPoint buttons;             /* Traffic light position with VV_FRAME_HIDDEN. */
    VividRect *restore;             /* Opens at this frame, and keeps it up to date. */
    bool fixed_size, no_minimize, hidden, unfocused, maximized, fullscreen;
    bool stay_open;                 /* Closing the last window hides it and keeps running. */
    const char *tab_group;          /* macOS windows with the same name can share tabs. */
    bool no_move;                   /* Wayland ignores this for the system's title bar. */
    const char *display;            /* A VividDisplay.id. Wayland chooses by itself. */
} VividApp;

typedef struct {
    unsigned nodes, instances, glyphs, atlas_bytes;
    size_t cpu_bytes; /* Engine allocations, excluding native services and snapshots. */
    bool overflow;    /* The last frame reached a limit and left something out. */
    unsigned layers, batches, images, shapes, states;
    uint64_t frames;
    double build_time; /* Seconds spent building the last frame. */
} VividStats;

/* Runs the native window loop or the headless command line. */
int vivid_run(const VividApp *app, void *state, int argc, char **argv);

/* A context without a window, for tests and custom hosts. */
Vivid *vivid_create(const VividApp *app, void *state);
void vivid_destroy(Vivid *ui);
/* False while the view or a handler of the same window runs, since both use the last frame. */
bool vivid_frame(Vivid *ui, float width, float height, float scale, double time);
/* True when input or an animation wants a new frame. */
bool vivid_changed(const Vivid *ui);
/* The time of the next timer or scheduled frame. Infinite when there is none. */
double vivid_deadline(const Vivid *ui);
/* Delivers timers and messages that are due. */
bool vivid_poll(Vivid *ui, double time);

bool vivid_pointer(Vivid *ui, float x, float y, int button); /* -1 motion, 1 down, 0 up */
typedef struct {
    VividEventKind kind; /* VV_POINTER_DOWN, VV_POINTER_UP or VV_POINTER_MOVE. */
    float x, y;
    VividButton button;
    unsigned modifiers;
    int clicks; /* Zero counts clicks from their time and distance. */
    bool first; /* The press that made the window active. */
} VividPointer;
bool vivid_mouse(Vivid *ui, VividPointer event);
bool vivid_leave(Vivid *ui);
bool vivid_wheel(Vivid *ui, float x, float y, float delta);
bool vivid_scroll(Vivid *ui, float x, float y, float dx, float dy, unsigned modifiers);
typedef struct {
    float x, y, dx, dy;
    unsigned modifiers;
    bool precise;
    VividPhase phase;
} VividWheel;
bool vivid_scroll_with(Vivid *ui, VividWheel wheel);
/* True when the key was used, or waits for the rest of a shortcut. Otherwise its text follows with
   vivid_text. */
bool vivid_keyboard(Vivid *ui, VividKeyboardKey key, unsigned modifiers);
/* The same, for hosts that know more about a key. */
typedef struct {
    VividKeyboardKey key;
    unsigned modifiers;
    /* What the key types. NULL derives it from an ASCII key. Empty means that an input method
       decides. */
    const char *text;
    bool repeat;
    /* Characters that shortcuts may name it by as well: what it types alone, and what it types with
       the Shift and Alt that are held. */
    uint32_t base, typed;
    VividKeyboardKey position; /* What a US keyboard has in its place. */
} VividKeystroke;
bool vivid_keystroke(Vivid *ui, VividKeystroke stroke);
bool vivid_key_up(Vivid *ui, VividKeyboardKey key, unsigned modifiers);
bool vivid_text(Vivid *ui, const char *utf8);
/* Unfinished text from an input method, with its selection in bytes. Empty text ends it. */
bool vivid_compose(Vivid *ui, const char *utf8, size_t start, size_t end);
bool vivid_modifiers(Vivid *ui, unsigned modifiers);
/* Files dragged from outside the application. Nodes that accept "files" see the drag. */
bool vivid_drag_files(Vivid *ui, float x, float y, bool inside);
bool vivid_drop_files(Vivid *ui, float x, float y, const char *paths);
/* These find a control by its key, or by its label when no key matches. */
bool vivid_activate(Vivid *ui, const char *key);
bool vivid_focus(Vivid *ui, const char *key);
bool vivid_focus_key(Vivid *ui, VividKey key);
void vivid_blur(Vivid *ui);
bool vivid_focus_move(Vivid *ui, bool backward);

/* A sequence is one or more strokes, such as "ctrl-k ctrl-s", and "cmd" is Control outside macOS.
   The scope is NULL or an expression such as "editor && !readonly". See docs/input.md. */
bool vivid_bind(Vivid *ui, const char *sequence, unsigned action, const char *scope);
/* Bound in place of an action, it turns off the bindings that come after it. */
#define VV_NO_ACTION UINT32_MAX
typedef struct {
    const char *keys;
    unsigned action;
    const char *scope;
    int64_t argument; /* Arrives in VividEvent.argument. Binding again with another one changes it. */
    /* Keys are where a US keyboard has them, whatever the user's layout types there. */
    bool position;
} VividBinding;
bool vivid_bind_with(Vivid *ui, VividBinding binding);
void vivid_unbind(Vivid *ui, unsigned action);
void vivid_unbind_all(Vivid *ui);
/* The shortcut text for an action in the platform's style, or NULL. */
const char *vivid_shortcut(Vivid *ui, unsigned action);
/* The same for the strokes of a binding, such as "ctrl-k ctrl-s". */
const char *vivid_keys(Vivid *ui, const char *sequence);
/* Runs an action as a shortcut would. False when nobody handled it. */
bool vivid_invoke(Vivid *ui, unsigned action);
bool vivid_invoke_with(Vivid *ui, unsigned action, int64_t argument);

typedef struct {
    unsigned action;
    const char *keys;
    const char *after;  /* Longer ones that start with these strokes. */
    bool waiting;       /* Longer ones that start with what was typed so far. */
    /* Only those that work now: their scope holds, and no other binding with the same keys comes
       first. */
    bool active;
    VividKey focus;     /* With active, as if this node had focus. A view asks about the last frame. */
    const char *scopes; /* With active, as if focus were inside these, such as "window > editor". */
} VividBindingQuery;
/* Writes up to capacity bindings and returns how many there are. Their texts stay valid until the
   next frame. */
size_t vivid_bindings(Vivid *ui, VividBindingQuery query, VividBinding *out, size_t capacity);
/* The strokes that wait for the rest of a shortcut, as in vivid_shortcut, or NULL. */
const char *vivid_waiting(Vivid *ui);

/* The keyboard layout, such as "com.apple.keylayout.German" and "German". False when the system doesn't
   tell. */
typedef struct { char id[128], name[128]; } VividKeyboardLayout;
bool vivid_keyboard_layout(Vivid *ui, VividKeyboardLayout *out);

VividStats vivid_stats(const Vivid *ui);
bool vivid_tree(const Vivid *ui, FILE *file);
bool vivid_png(const Vivid *ui, const char *path);
const char *vivid_backend(void);

#endif
