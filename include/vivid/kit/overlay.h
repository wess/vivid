#ifndef VIVID_KIT_OVERLAY_H
#define VIVID_KIT_OVERLAY_H

#include <vivid/kit/feedback.h>
#include <vivid/system.h>

/* Items send VV_INVOKE with their own action. One without a label is a separator, and one with
   nothing but a label is a heading. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *icon;
    const VividMenuItem *items;
    size_t count;
    VividVariant variant; /* VV_NEUTRAL by default. */
    VividColor color;
    VividScale size, radius; /* VV_SM by default. */
} VividMenu;
VividId vivid_menu(Vivid *ui, VividId parent, VividMenu p);
#define Menu(...) VV_MAKE_TEXT(vivid_menu, VividMenu, label, __VA_ARGS__)

/* Takes a block, and opens a menu over it: a secondary click at the pointer, the menu key and
   Shift+F10 at the focus. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const VividMenuItem *items;
    size_t count;
    VividScale size;  /* VV_SM by default. */
    float menu_width; /* The menu fits its items by default. */
    bool focusable;   /* Adds the block to the Tab order, when nothing in it takes focus. */
} VividContextMenu;
VividId vivid_contextmenu(Vivid *ui, VividId parent, VividContextMenu p);
#define ContextMenu(...) VV_MAKE(vivid_contextmenu, VividContextMenu, __VA_ARGS__)
/* Opens the menu at a point in the window, or closes it. The key is the component's. */
bool vivid_contextmenu_show(Vivid *ui, const char *key, VividPoint point);
bool vivid_contextmenu_close(Vivid *ui, const char *key);
bool vivid_contextmenu_shown(Vivid *ui, const char *key);

/* The application's menus in a row, for platforms where vivid_menus returns false. It draws the
   same list. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const VividMenuItem *items;
    size_t count;
    VividScale size; /* VV_SM by default. */
} VividMenuBar;
VividId vivid_menubar(Vivid *ui, VividId parent, VividMenuBar p);
#define MenuBar(...) VV_MAKE(vivid_menubar, VividMenuBar, __VA_ARGS__)
/* Lets Alt, F10 and Alt with a letter reach the window's MenuBar. Call it first in update, on
   platforms that draw one. Returns true when it used the event. */
bool vivid_menubar_key(Vivid *ui, const VividEvent *event);

/* The block runs only while the panel is open. Sends VV_CHANGE with one in value to open and zero
   to close. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *icon; /* The button's. An icon alone makes a square button. */
    const char *from;         /* The key of a node to open from instead of a button. */
    VividAnchor placement;    /* VV_BELOW_START by default. */
    VividVariant variant;     /* VV_NEUTRAL by default. */
    VividColor color;
    VividScale size, radius;  /* The button's, VV_SM by default. */
    VividScale padding;       /* VV_SM by default. */
    bool controlled;          /* The application holds open. Otherwise the popover does. */
    bool open;                /* The state, or the first state when it isn't controlled. */
} VividPopover;
VividId vivid_popover(Vivid *ui, VividId parent, VividPopover p);
#define Popover(...) VV_MAKE_TEXT(vivid_popover, VividPopover, label, __VA_ARGS__)
/* Opens or closes a popover that isn't controlled. */
bool vivid_popover_show(Vivid *ui, const char *key, bool open);
bool vivid_popover_shown(Vivid *ui, const char *key);
/* A handler for the control that a popover opens from. Context is the popover's key. */
bool vivid_popover_toggle(Vivid *ui, const VividEvent *event, void *key);

/* Opens while the pointer or keyboard focus rests on a node or on the panel. The block runs only
   while it is open. */
typedef struct {
    VV_BOX;
    const char *from;       /* The node's key. The nearest parent with a key by default. */
    VividAnchor placement;  /* VV_BELOW_START by default. */
    VividScale padding;     /* VV_SM by default. */
    float open_delay, close_delay; /* 0.3 and 0.15 seconds by default. Below zero is none. */
    bool disabled;
} VividHoverCard;
VividId vivid_hovercard(Vivid *ui, VividId parent, VividHoverCard p);
#define HoverCard(...) VV_MAKE(vivid_hovercard, VividHoverCard, __VA_ARGS__)
/* Closes a card until the pointer leaves it. The key is the component's. */
bool vivid_hovercard_hide(Vivid *ui, const char *key);
bool vivid_hovercard_shown(Vivid *ui, const char *key);

/* The tooltip member that every node has is enough for plain text. This one has a place, a delay
   and a shortcut, and can take a block. */
typedef struct {
    VV_BOX;
    const char *label, *shortcut;
    const char *from;      /* The node's key. The nearest parent with a key by default. */
    VividAnchor placement; /* VV_BELOW by default. */
    float delay;           /* Half a second by default. Below zero is none. */
    bool disabled;
} VividTooltip;
VividId vivid_tooltip(Vivid *ui, VividId parent, VividTooltip p);
#define Tooltip(...) VV_MAKE_TEXT(vivid_tooltip, VividTooltip, label, __VA_ARGS__)

/* The block runs only while the dialog is open. Sends VV_DISMISS for Escape, its close button and a
   press outside. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *title;
    bool open;
    bool sticky; /* Ignores presses outside. */
    bool no_close;
    VividScale size, radius; /* The width, VV_MD by default. */
    VividScale padding; /* VV_LG by default. */
} VividModal;
VividId vivid_modal(Vivid *ui, VividId parent, VividModal p);
#define Modal(...) VV_MAKE_TEXT(vivid_modal, VividModal, title, __VA_ARGS__)

/* A question with two buttons. It can take a block, which goes under the message. Sends
   VV_SUBMIT to confirm. Cancelling sends VV_DISMISS, as Modal does. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *title, *message;
    const char *confirm, *cancel; /* "Confirm" and "Cancel" by default. */
    bool open;
    bool danger;     /* A red button, and focus starts on the other one. */
    VividScale size; /* The width, VV_MD by default. */
    VividScale padding, radius; /* VV_LG and VV_MD by default. */
} VividConfirmModal;
VividId vivid_confirmmodal(Vivid *ui, VividId parent, VividConfirmModal p);
#define ConfirmModal(...) VV_MAKE_TEXT(vivid_confirmmodal, VividConfirmModal, title, __VA_ARGS__)

typedef enum { VV_DRAWER_RIGHT, VV_DRAWER_LEFT, VV_DRAWER_TOP, VV_DRAWER_BOTTOM } VividDrawerSide;
/* Works as Modal does, but the block also runs while the drawer slides out, so its content must
   still exist then. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *title;
    bool open;
    bool sticky; /* Ignores presses outside. */
    bool no_close;
    VividDrawerSide side;
    VividScale size; /* The width, or the height at the top and bottom. VV_MD, the default, is 360. */
    VividScale padding; /* VV_LG by default. */
} VividDrawer;
VividId vivid_drawer(Vivid *ui, VividId parent, VividDrawer p);
#define Drawer(...) VV_MAKE_TEXT(vivid_drawer, VividDrawer, title, __VA_ARGS__)

/* Dialogs that a call opens, for code that is far from the view. OverlayHost shows them, the
   newest on top. Put one at the end of each window's view. Texts are copied. */
typedef enum {
    VV_DIALOG_MODAL,
    VV_DIALOG_DRAWER, /* The body also runs while it slides out. */
    VV_DIALOG_CONFIRM /* Has two buttons. The action receives VV_SUBMIT to confirm, and it closes. */
} VividDialogKind;
typedef struct {
    const char *title;
    void (*body)(Vivid *ui, VividId parent, void *context); /* Builds the content on each frame. */
    void *context;               /* Must last until the dialog has closed. */
    void (*drop)(void *context); /* Runs once after it has closed. */
    unsigned action;             /* Receives VV_DISMISS when the user closes it. */
    int64_t index;
    bool sticky, no_close; /* As in Modal. */
    VividScale size;
    VividDialogKind kind;
    VividDrawerSide side;
    float width, height;         /* In place of the size. */
    VividScale padding, radius;  /* As in Modal. VV_SCALE_NONE leaves all of the space to the body. */
    const char *message, *confirm, *cancel; /* As in ConfirmModal. */
    bool danger;
} VividDialog;
/* Returns an identifier, or zero without memory. */
uint64_t vivid_dialog(Vivid *ui, VividDialog dialog);
/* Zero closes the newest one. */
bool vivid_dialog_close(Vivid *ui, uint64_t dialog);
size_t vivid_dialog_count(Vivid *ui);
typedef struct { VV_BOX; } VividOverlayHost;
VividId vivid_overlayhost(Vivid *ui, VividId parent, VividOverlayHost p);
#define OverlayHost(...) VV_MAKE(vivid_overlayhost, VividOverlayHost, __VA_ARGS__)

/* Takes a block, and covers it with a loader while visible. The block then ignores the pointer
   and the keyboard. */
typedef struct {
    VV_BOX;
    bool visible;
    const char *label; /* Describes the wait. "Loading" by default. */
    VividLoaderKind loader;
    VividScale size; /* The loader's, VV_MD by default. */
    VividColor color;
    VividScale radius; /* The cover's. Square by default. */
    VividFlow flow;
    VividAlign align, justify;
    float gap;
} VividLoadingOverlay;
VividId vivid_loadingoverlay(Vivid *ui, VividId parent, VividLoadingOverlay p);
#define LoadingOverlay(...) VV_MAKE(vivid_loadingoverlay, VividLoadingOverlay, __VA_ARGS__)

typedef struct {
    const char *label, *detail, *icon;
    const char *group;    /* A heading above the first of the commands that have it. */
    const char *keywords; /* More words to find it by. */
    const char *shortcut; /* NULL shows the action's vivid_bind shortcut. */
    unsigned action;
    int64_t index;
    bool disabled;
} VividSpotlightItem;
/* A search over the commands of an application. A chosen command sends VV_DISMISS with the
   component's action, and then VV_INVOKE with its own. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *placeholder; /* "Type a command" by default. */
    const char *empty;       /* "No commands" by default. */
    bool open;
    const VividSpotlightItem *items;
    size_t count;
    size_t limit; /* Rows to show. 100 by default. */
} VividSpotlight;
VividId vivid_spotlight(Vivid *ui, VividId parent, VividSpotlight p);
#define Spotlight(...) VV_MAKE_TEXT(vivid_spotlight, VividSpotlight, placeholder, __VA_ARGS__)

typedef struct {
    const char *title, *text;
    const char *target;    /* The key of the node to point at. NULL centers the step. */
    VividAnchor placement; /* VV_BELOW_START by default. */
} VividTourStep;
/* Explains a window one step at a time. Sends VV_CHANGE with the next step in index, VV_SUBMIT
   after the last one and VV_DISMISS to skip the rest. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const VividTourStep *steps;
    size_t count;
    int64_t step;
    bool open;
    const char *next, *back, *skip, *finish;
} VividTour;
VividId vivid_tour(Vivid *ui, VividId parent, VividTour p);
#define Tour(...) VV_MAKE(vivid_tour, VividTour, __VA_ARGS__)

#endif
