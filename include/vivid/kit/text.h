#ifndef VIVID_KIT_TEXT_H
#define VIVID_KIT_TEXT_H

#include <vivid/kit/language.h>

/* Wrapped text in the theme's font and color. */
typedef struct {
    VV_BOX;
    const char *text;
    VividScale size; /* VV_MD by default. */
    VividColor color;
    unsigned weight, lines; /* Lines beyond the limit end in an ellipsis. */
    bool dimmed, bold, italic, underline, strike, mono;
    bool nowrap;
    VividTextAlign align;
    const VividSpan *spans;
    size_t span_count;
    unsigned action; /* Spans with an action need a key on the label. */
} VividLabel;
VividId vivid_label(Vivid *ui, VividId parent, VividLabel p);
#define Label(...) VV_MAKE_TEXT(vivid_label, VividLabel, text, __VA_ARGS__)

/* A heading. Order runs from one, the default and largest, to six. */
typedef struct {
    VV_BOX;
    const char *text;
    unsigned order, lines;
    VividColor color;
    VividTextAlign align;
} VividTitle;
VividId vivid_title(Vivid *ui, VividId parent, VividTitle p);
#define Title(...) VV_MAKE_TEXT(vivid_title, VividTitle, text, __VA_ARGS__)

/* A link. It opens its URL, which must begin with https, http or mailto, unless the handler
   stops the press. Sends VV_PRESS. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *text, *url;
    VividScale size; /* VV_MD by default. */
    VividColor color;
    bool plain;       /* Underlined only under the pointer. */
    bool external;    /* Adds an arrow, for links that leave the application. */
} VividAnchorLink;
VividId vivid_anchor(Vivid *ui, VividId parent, VividAnchorLink p);
#define Anchor(...) VV_MAKE_TEXT(vivid_anchor, VividAnchorLink, text, __VA_ARGS__)

/* A small label in a pill, such as a status or a count. */
typedef struct {
    VV_BOX;
    const char *label;
    VividVariant variant; /* VV_LIGHT by default. */
    VividColor color;
    VividScale size, radius; /* VV_MD and VV_SCALE_FULL by default. */
    const char *icon;
    bool dot; /* A dot in the color before the label. */
} VividBadge;
VividId vivid_badge(Vivid *ui, VividId parent, VividBadge p);
#define Badge(...) VV_MAKE_TEXT(vivid_badge, VividBadge, label, __VA_ARGS__)

/* Quoted text with a colored edge. A block adds to the quote. */
typedef struct {
    VV_BOX;
    const char *text, *cite, *icon;
    VividColor color;
    VividScale padding, radius; /* VV_LG and the theme's corners by default. */
} VividBlockquote;
VividId vivid_blockquote(Vivid *ui, VividId parent, VividBlockquote p);
#define Blockquote(...) VV_MAKE_TEXT(vivid_blockquote, VividBlockquote, text, __VA_ARGS__)

/* A piece of code inside a line, or a block that keeps its lines. */
typedef struct {
    VV_BOX;
    const char *text;
    VividLanguage language; /* Colors its syntax, in place of color. */
    VividColor color;
    VividScale size; /* VV_SM by default. */
    bool block;      /* Long lines scroll sideways. */
    bool wrap;       /* Wraps the lines of a block instead. */
    bool copy;       /* A button in the corner of a block that copies it. */
} VividCode;
VividId vivid_code(Vivid *ui, VividId parent, VividCode p);
#define Code(...) VV_MAKE_TEXT(vivid_code, VividCode, text, __VA_ARGS__)

/* A key, or several joined with a plus sign: "Ctrl + K". */
typedef struct {
    VV_BOX;
    const char *keys;
    VividScale size; /* VV_XS by default. */
} VividKbd;
VividId vivid_kbd(Vivid *ui, VividId parent, VividKbd p);
#define Kbd(...) VV_MAKE_TEXT(vivid_kbd, VividKbd, keys, __VA_ARGS__)

typedef struct {
    VV_BOX;
    const char *text;
    VividColor color; /* Yellow by default. */
    VividScale size;  /* VV_MD by default. */
} VividMarked;
VividId vivid_mark(Vivid *ui, VividId parent, VividMarked p);
#define Mark(...) VV_MAKE_TEXT(vivid_mark, VividMarked, text, __VA_ARGS__)

/* A name from https://lucide.dev/icons, or short text such as an emoji or "A1". A lower-case word
   is always a name. Without NDEBUG, an unknown one shows a red question mark. */
typedef struct {
    VV_BOX;
    const char *name;
    float size; /* 16 points by default. */
    VividColor color;
    const char *label; /* Describes an icon that stands alone. */
} VividIcon;
VividId vivid_icon(Vivid *ui, VividId parent, VividIcon p);
#define Icon(...) VV_MAKE_TEXT(vivid_icon, VividIcon, name, __VA_ARGS__)
bool vivid_icon_known(const char *name);
/* Calls back with each name in order. */
void vivid_icon_names(void (*each)(const char *name, void *context), void *context);

#endif
