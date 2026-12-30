#ifndef VIVID_SYSTEM_H
#define VIVID_SYSTEM_H

#include <vivid/types.h>

/* Clipboard. Returned text is frame storage. */
bool vivid_clipboard_set(Vivid *ui, const char *utf8);
const char *vivid_clipboard(Vivid *ui);
/* For passwords and keys. Clipboard histories that follow the custom of the platform don't keep it. */
bool vivid_clipboard_set_secret(Vivid *ui, const char *utf8);
bool vivid_clipboard_set_image(Vivid *ui, unsigned width, unsigned height, const uint8_t *rgba);
/* Registers the clipboard's image under a key. */
VividImage vivid_clipboard_image(Vivid *ui, VividKey key);
/* Pictures as files, for the formats that an image can't hold, such as SVG and moving GIFs. Data is
   frame storage. */
typedef enum {
    VV_FORMAT_PNG, VV_FORMAT_JPEG, VV_FORMAT_WEBP, VV_FORMAT_GIF, VV_FORMAT_SVG, VV_FORMAT_BMP,
    VV_FORMAT_TIFF
} VividFormat;
bool vivid_clipboard_set_picture(Vivid *ui, VividFormat format, const void *data, size_t bytes);
const void *vivid_clipboard_picture(Vivid *ui, VividFormat *format, size_t *bytes);
/* Copies text along with metadata for this application, such as how to paste it. At most 4 MB. */
bool vivid_clipboard_set_with(Vivid *ui, const char *utf8, const char *metadata);
/* The metadata that was copied with this text, or NULL. On macOS and Windows other programs can read
   and write it, so check what it says. */
const char *vivid_clipboard_metadata(Vivid *ui, const char *utf8);
/* The files that were copied, as paths separated by newlines, or NULL. */
const char *vivid_clipboard_files(Vivid *ui);
/* The primary selection on Linux. Other platforms return false and NULL. */
bool vivid_selection_set(Vivid *ui, const char *utf8);
const char *vivid_selection(Vivid *ui);

bool vivid_dark(const Vivid *ui);
/* True when the system shows scrollbars only while something scrolls. */
bool vivid_scrollbars_hide(const Vivid *ui);

/* Links and files. Only http, https and mailto links open. */
bool vivid_open_url(Vivid *ui, const char *url);
bool vivid_open_path(Vivid *ui, const char *path);
bool vivid_reveal_path(Vivid *ui, const char *path);
/* Makes this application open links with a scheme, which arrive as VV_URL. Only a macOS 12 bundle
   that names it in Info.plist. Answers with VV_REPLY, with index zero when it worked. */
bool vivid_url_scheme(Vivid *ui, const char *scheme, unsigned action);

typedef struct {
    const char *title, *button, *directory;
    const char *name;             /* Suggested name when saving. */
    const char *const *types;     /* Extensions without a dot, ending in NULL. */
    bool folders, multiple, save;
    VividKey target;              /* The handler of this node sees the answer before update does. */
    bool mixed;                   /* Files and folders at once, on macOS. Others show files. */
} VividPicker;
/* Answers with VV_FILES and this action. Text is NULL when the user cancels. The dialog's types
   are a suggestion that the user can get around, so check what you open. */
bool vivid_pick(Vivid *ui, VividPicker picker, unsigned action);

typedef enum { VV_INFO, VV_WARNING, VV_CRITICAL } VividLevel;
typedef struct {
    VividLevel level;
    const char *title, *detail;
    const char *const *buttons; /* Ends in NULL. The first is the default. */
} VividPrompt;
/* Answers with VV_REPLY and this action. Index is the button, or -1 when dismissed. */
bool vivid_prompt(Vivid *ui, VividPrompt prompt, unsigned action);

/* Menus. A NULL label is a separator. Items run an action through VV_INVOKE. */
typedef enum {
    VV_MENU_NONE, VV_MENU_UNDO, VV_MENU_REDO, VV_MENU_CUT, VV_MENU_COPY, VV_MENU_PASTE,
    VV_MENU_SELECT_ALL, VV_MENU_SERVICES, VV_MENU_WINDOW, VV_MENU_HIDE, VV_MENU_HIDE_OTHERS,
    VV_MENU_SHOW_ALL, VV_MENU_MINIMIZE, VV_MENU_ZOOM, VV_MENU_FULLSCREEN, VV_MENU_CLOSE,
    VV_MENU_QUIT, VV_MENU_ABOUT
} VividSystemItem;
typedef struct VividMenuItem {
    const char *label;
    unsigned action;
    const char *shortcut;        /* NULL shows the action's vivid_bind shortcut. */
    VividSystemItem system;      /* Uses the platform's behavior. */
    bool disabled, checked;
    const struct VividMenuItem *items;
    size_t count;
    const char *icon;            /* An icon name, for menus that the kit draws. */
    bool danger;                 /* Drawn in red by the kit. */
} VividMenuItem;
/* Vivid copies menus. Call again to replace them. Returns false when the platform has no
   global menu bar, where the kit's MenuBar draws the same items. */
bool vivid_menus(Vivid *ui, const VividMenuItem *menus, size_t count);
/* Asked about each item with an action when a menu opens. False disables the item. NULL stops
   asking. */
typedef bool (*VividMenuCheck)(Vivid *ui, const void *state, unsigned action);
void vivid_menu_check(Vivid *ui, VividMenuCheck check);
/* The menu of the icon in the Dock or the taskbar. Windows starts the program with --action to
   run an item, which vivid_run passes on to the one that is open. */
bool vivid_dock_menu(Vivid *ui, const VividMenuItem *items, size_t count);
bool vivid_recent(Vivid *ui, const char *path);

/* A menu bar or notification area item. */
typedef struct {
    const char *title, *tooltip;
    unsigned width, height;
    const uint8_t *rgba;
    bool template_icon; /* Use only the alpha, tinted by the system. */
    const VividMenuItem *items;
    size_t count;
    unsigned action; /* Sent on click when there are no items. */
} VividTray;
/* Pass NULL to remove the item. */
bool vivid_tray(Vivid *ui, const VividTray *tray);
/* Shows or hides the Dock icon on macOS. */
bool vivid_dock(Vivid *ui, bool visible);

/* The system keychain. Free a secret with vivid_secret_free, which erases it. */
bool vivid_secret_set(Vivid *ui, const char *service, const char *account, const void *secret,
                      size_t bytes);
void *vivid_secret(Vivid *ui, const char *service, const char *account, size_t *bytes);
bool vivid_secret_delete(Vivid *ui, const char *service, const char *account);
void vivid_secret_free(void *secret, size_t bytes);
/* Overwrites memory in a way the compiler keeps. */
void vivid_erase(void *data, size_t bytes);

/* Paths. Text is frame storage. */
const char *vivid_app_path(Vivid *ui);
/* A program that comes with the application, next to its executable, or NULL. */
const char *vivid_helper_path(Vivid *ui, const char *name);
/* Quits, and then starts the application at path. NULL selects this application. Refusing
   VV_QUIT calls it off. */
bool vivid_restart(Vivid *ui, const char *path);

/* The GPU that draws the windows. */
typedef struct {
    char name[128], driver[128], version[64];
    bool software; /* The processor does the work of a GPU. */
} VividGpu;
bool vivid_gpu(const Vivid *ui, VividGpu *gpu);

#endif
