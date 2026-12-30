#ifndef VIVID_EVENT_H
#define VIVID_EVENT_H

#include <vivid/types.h>

typedef enum {
    /* A control was pressed, by pointer or keyboard. Value is the toggled state. */
    VV_PRESS,
    VV_CHANGE,
    VV_WHEEL,
    VV_TEXT_INPUT,
    VV_KEY_DOWN,
    /* Pointer and keyboard detail. Handlers always see these. Add the kind to a node's
       listen mask to receive one in update. */
    VV_KEY_UP,
    VV_POINTER_DOWN,
    VV_POINTER_UP,
    VV_POINTER_MOVE,
    VV_DRAG,       /* The pointer moved while this node held it. */
    VV_MENU,       /* Secondary click, or the menu key. */
    VV_HOVER,      /* Value is one on entry and zero on exit. */
    VV_FOCUS,      /* Value is one on focus and zero on blur. */
    VV_OUTSIDE,    /* A press landed outside this layer, or outside a node that listens for it. */
    VV_DRAG_OVER,  /* A drag is above this node. */
    VV_DROP,
    VV_SUBMIT,
    VV_DISMISS,
    /* Application events. Update receives them with no key. */
    VV_INVOKE, /* A shortcut or a menu item. */
    VV_TIMER,
    VV_MESSAGE,    /* From vivid_post. */
    VV_READY,      /* The first frame is on screen. */
    VV_RESIZE,
    VV_ACTIVE,     /* Value is one when the window becomes active. */
    VV_APPEARANCE, /* Value is one for dark. Also comes when vivid_scrollbars_hide changes. */
    VV_CLOSE,      /* The window wants to close. Call vivid_keep_open to refuse. */
    VV_QUIT,       /* Call vivid_keep_open to refuse. Value is 1 when it starts again after. */
    VV_REOPEN,     /* The Dock icon was clicked with no window visible. */
    VV_FILES,      /* Paths from a picker or a drop, separated by newlines. */
    VV_URL,        /* Links opened with the application, separated by newlines. */
    VV_REPLY,      /* An answer to vivid_prompt. Index is the button. */
    VV_MODIFIERS,
    VV_WEB, /* From a page. See vivid/web.h. */
    /* Only nodes with these in their listen mask see them. */
    VV_KEY_BEFORE, /* Each key before shortcuts see it. True keeps it from everything else. */
    VV_KEY_AFTER,  /* Each key once it is done. Action is the shortcut that took it, or zero. */
    VV_OUTSIDE_UP, /* A release landed outside this node. */
    VV_FOCUS_LOST, /* The node with focus went away, and no other got it. Target is its key. */
    VV_COMPOSE,    /* Unfinished text, for a node with input. Start and end are its selection. */
    VV_WAITING,    /* The strokes of vivid_waiting changed. Text shows them, or is NULL. */
    VV_KEYBOARD,   /* Another keyboard layout. Text is its identifier. */
    VV_EVENT_KINDS
} VividEventKind;

#define VV_LISTEN(kind) (UINT64_C(1) << (kind))

/* Keys that type a character use its unshifted ASCII code, such as 's'. Others are VV_CHARACTER
   plus the code point. From VV_SHIFT_KEY on, a modifier that is pressed and released alone. */
typedef enum {
    VV_TAB = 1, VV_ENTER, VV_SPACE, VV_ESCAPE, VV_BACKSPACE, VV_DELETE, VV_LEFT,
    VV_RIGHT, VV_UP, VV_DOWN, VV_HOME, VV_END, VV_PAGE_UP, VV_PAGE_DOWN, VV_INSERT, VV_MENU_KEY,
    VV_SHIFT_KEY, VV_CONTROL_KEY, VV_ALT_KEY, VV_SUPER_KEY, VV_FUNCTION_KEY,
    VV_F1 = 256, VV_F2, VV_F3, VV_F4, VV_F5, VV_F6, VV_F7, VV_F8, VV_F9, VV_F10, VV_F11, VV_F12,
    VV_F13, VV_F14, VV_F15, VV_F16, VV_F17, VV_F18, VV_F19, VV_F20, VV_F21, VV_F22, VV_F23, VV_F24,
    VV_CHARACTER = 0x200000
} VividKeyboardKey;

typedef enum {
    VV_SHIFT = 1, VV_CONTROL = 2, VV_ALT = 4, VV_SUPER = 8, VV_CAPS = 16, VV_FUNCTION = 32
} VividModifier;

/* The modifier for application shortcuts: Command on macOS, Control elsewhere. */
#if defined(__APPLE__)
#define VV_COMMAND VV_SUPER
#else
#define VV_COMMAND VV_CONTROL
#endif

typedef enum { VV_PRIMARY = 1, VV_SECONDARY, VV_MIDDLE, VV_BACK, VV_FORWARD } VividButton;

/* Where a movement on a trackpad is, when the system tells it. */
typedef enum {
    VV_PHASE_NONE, VV_PHASE_BEGAN, VV_PHASE_MOVED, VV_PHASE_ENDED,
    VV_PHASE_COASTING /* The fingers are off, and it runs out. */
} VividPhase;

typedef struct {
    VividEventKind kind;
    const char *text; /* Valid during the call. */
    VividKey key;
    unsigned action, modifiers;
    VividKeyboardKey keyboard;
    float value, x, y; /* VV_WHEEL supplies the new scroll offset in value. */
    Vivid *ui;
    float dx, dy;      /* Movement since the last event, or the wheel distance. */
    float value_x;     /* The new horizontal offset for VV_WHEEL. */
    int button, clicks;
    int64_t index;
    void *data;        /* Component payload, message data or drag data. */
    VividKey target;   /* The node an event started from, when it reached a parent. */
    VividKey source;   /* The node a drag started from. */
    bool capture;      /* On its way down to the target. See capture in VividNode. */
    bool repeat;       /* VV_KEY_DOWN from a key that is held. */
    bool first;        /* VV_POINTER_DOWN that also made the window active. X11 doesn't tell. */
    bool precise;      /* VV_WHEEL in points from a trackpad, not in notches of a wheel. */
    bool replace;      /* VV_TEXT_INPUT in place of start to end, for a node with input. It can be empty. */
    VividPhase phase;  /* Of VV_WHEEL. A node that listens for it also gets phases without movement. */
    size_t start, end; /* In bytes. */
    int64_t argument;  /* What a shortcut was bound with. */
} VividEvent;

/* Returns true when it handled the event, which stops it and requests a frame. */
typedef bool (*VividHandler)(Vivid *ui, const VividEvent *event, void *context);

#endif
