#ifndef VIVID_KIT_BUTTON_H
#define VIVID_KIT_BUTTON_H

#include <vivid/kit/base.h>

/* Sends VV_PRESS. A block adds content after the label. Text and icons in it have the button's
   color, unless they set their own. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label;
    VividVariant variant; /* VV_FILLED by default. */
    VividColor color;
    VividScale size, radius; /* VV_SM by default. */
    const char *icon, *trailing; /* Names or short text. See Icon. */
    bool loading; /* Shows a spinner and stops presses. */
    bool full;    /* Fills the width of the parent. */
    bool autofocus;
} VividPushButton;
VividId vivid_pushbutton(Vivid *ui, VividId parent, VividPushButton p);
#define PushButton(...) VV_MAKE_TEXT(vivid_pushbutton, VividPushButton, label, __VA_ARGS__)

/* A square button with an icon. The label describes it and is its tooltip. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *icon, *label;
    VividVariant variant; /* VV_SUBTLE by default. */
    VividColor color;     /* VV_GRAY by default. */
    VividScale size, radius; /* VV_MD by default. */
    bool selected, loading;
} VividActionIcon;
VividId vivid_actionicon(Vivid *ui, VividId parent, VividActionIcon p);
#define ActionIcon(...) VV_MAKE_TEXT(vivid_actionicon, VividActionIcon, icon, __VA_ARGS__)

/* Closes something. Sends VV_PRESS. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label; /* "Close" by default. */
    VividScale size;   /* VV_MD by default. */
    VividScale radius;
} VividCloseButton;
VividId vivid_closebutton(Vivid *ui, VividId parent, VividCloseButton p);
#define CloseButton(...) VV_MAKE(vivid_closebutton, VividCloseButton, __VA_ARGS__)

/* Copies its value to the clipboard, and shows a check for a moment. Then it sends VV_PRESS. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *value;
    const char *label, *copied; /* "Copy" and "Copied" by default. */
    VividScale size, radius;    /* VV_SM by default. */
    float seconds;              /* How long the check shows. 1.2 by default. */
    bool compact;
} VividCopyButton;
VividId vivid_copybutton(Vivid *ui, VividId parent, VividCopyButton p);
#define CopyButton(...) VV_MAKE_TEXT(vivid_copybutton, VividCopyButton, value, __VA_ARGS__)

#endif
