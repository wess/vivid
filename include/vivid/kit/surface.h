#ifndef VIVID_KIT_SURFACE_H
#define VIVID_KIT_SURFACE_H

#include <vivid/kit/base.h>

/* A box in the surface color. */
typedef struct {
    VV_BOX;
    VividScale padding; /* VV_MD by default. */
    VividScale gap;     /* None by default. */
    VividScale radius, shadow; /* No shadow by default. */
    bool border;
    VividFlow flow;
    VividAlign align, justify;
} VividPaper;
VividId vivid_paper(Vivid *ui, VividId parent, VividPaper p);
#define Paper(...) VV_MAKE(vivid_paper, VividPaper, __VA_ARGS__)

/* A box with a border and a shadow for one piece of content. */
typedef struct {
    VV_BOX;
    VividScale padding; /* VV_LG by default. */
    VividScale gap;     /* VV_SM by default. */
    VividScale radius;  /* VV_MD by default. */
    VividScale shadow;  /* VV_SM by default. */
    bool no_border;
    VividSelf align; /* Stretched by default. */
} VividCard;
VividId vivid_card(Vivid *ui, VividId parent, VividCard p);
#define Card(...) VV_MAKE(vivid_card, VividCard, __VA_ARGS__)

/* Part of a card that reaches its sides, for pictures and rows with a line between them. The
   first child of the card also reaches the top. */
typedef struct {
    VV_BOX;
    VividScale padding; /* Above and below. The sides then line up with the card's content. */
    VividScale gap;     /* None by default. */
    bool border;        /* Lines above and below, except at the card's edges. */
    bool last;          /* Reaches the bottom of the card. */
    VividColor fill;
    VividFlow flow;
    VividSelf align; /* Stretched by default. */
    VividAlign justify;
} VividCardSection;
VividId vivid_cardsection(Vivid *ui, VividId parent, VividCardSection p);
#define CardSection(...) VV_MAKE(vivid_cardsection, VividCardSection, __VA_ARGS__)

/* A thin line between things, with an optional label in it. */
typedef struct {
    VV_BOX;
    const char *label;
    bool vertical; /* As high as its row. */
    bool dashed;
    VividColor color;
} VividDivider;
VividId vivid_divider(Vivid *ui, VividId parent, VividDivider p);
#define Divider(...) VV_MAKE(vivid_divider, VividDivider, __VA_ARGS__)

/* Takes a block, and puts a dot or a short label on its top right corner. */
typedef struct {
    VV_BOX;
    const char *label;
    VividColor color; /* VV_RED by default. */
    bool hidden;
} VividIndicator;
VividId vivid_indicator(Vivid *ui, VividId parent, VividIndicator p);
#define Indicator(...) VV_MAKE(vivid_indicator, VividIndicator, __VA_ARGS__)

/* An icon on a colored square. It isn't a button. */
typedef struct {
    VV_BOX;
    const char *icon, *label;
    VividVariant variant; /* VV_FILLED by default. */
    VividColor color;
    VividScale size, radius; /* VV_MD by default. */
} VividThemeIcon;
VividId vivid_themeicon(Vivid *ui, VividId parent, VividThemeIcon p);
#define ThemeIcon(...) VV_MAKE_TEXT(vivid_themeicon, VividThemeIcon, icon, __VA_ARGS__)

/* A placeholder for content that is loading. It pulses while it is on screen. */
typedef struct {
    VV_BOX;            /* 16 points high, and as wide as the parent. */
    float circle;      /* The diameter of a round one. */
    VividScale radius; /* VV_SM by default. */
} VividSkeleton;
VividId vivid_skeleton(Vivid *ui, VividId parent, VividSkeleton p);
#define Skeleton(...) VV_MAKE(vivid_skeleton, VividSkeleton, __VA_ARGS__)

/* The link only appears when the block is taller than the limit. Sends VV_CHANGE with the new state
   as its value. */
typedef struct {
    VV_BOX;
    VV_SEND;
    bool expanded;
    float limit;             /* Height while closed. 100 by default. */
    const char *show, *hide; /* "Show more" and "Hide" by default. */
    VividColor color;
    VividScale size; /* The link's. VV_SM by default. */
} VividSpoiler;
VividId vivid_spoiler(Vivid *ui, VividId parent, VividSpoiler p);
#define Spoiler(...) VV_MAKE(vivid_spoiler, VividSpoiler, __VA_ARGS__)

/* The block builds the slide at index. Sends VV_CHANGE with the new position as its index and
   value. */
typedef struct {
    VV_BOX; /* 220 points high by default. */
    VV_SEND;
    int64_t count;
    const char *label;
    float autoplay;    /* Seconds for each slide. It waits while the pointer or focus is inside. */
    bool no_wrap;      /* Stops at both ends. */
    bool no_arrows, no_dots;
    VividScale radius;
} VividCarousel;
VividId vivid_carousel(Vivid *ui, VividId parent, VividCarousel p);
#define Carousel(...) VV_MAKE(vivid_carousel, VividCarousel, __VA_ARGS__)

/* Files, URLs and data load in the background, and animations play while they are on screen. With
   one side it keeps its proportions. The block runs in place of a picture that can't be shown. */
typedef struct {
    VV_BOX;
    const char *file;
    const char *url; /* Needs a fetcher. See vivid_fetcher. */
    const void *data; /* Must stay valid and unchanged while the picture is shown, because it may load
                         again. Other data needs another address, size or key. */
    size_t bytes;
    const char *svg;
    VividImage image;
    float aspect; /* Width over height. With one side it holds the place while the picture loads. */
    const char *label;
    VividFit fit;      /* VV_FIT_COVER by default. */
    bool stretch;      /* Fills the box and ignores the proportions. */
    VividScale radius; /* Square corners by default. */
    bool circle;
    bool still;        /* Shows only the first frame of an animation. */
    VividColor color;  /* Draws an SVG in one color. */
    const char *fallback; /* An icon for a picture that can't be shown. */
    const char *loading;  /* An icon for one that takes long. None by default. */
} VividPicture;
VividId vivid_picture(Vivid *ui, VividId parent, VividPicture p);
#define Picture(...) VV_MAKE(vivid_picture, VividPicture, __VA_ARGS__)

/* The block builds the body, and puts PanelIcon, PanelActions and PanelFooter in their places. It
   runs while the panel is collapsed too. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *title, *note, *icon;
    VividScale padding; /* VV_LG by default. */
    VividScale gap;     /* Between the children of the body. VV_SM by default. */
    VividScale radius;  /* VV_MD by default. */
    VividScale shadow;  /* VV_SM by default. */
    bool no_border;
    bool collapsible; /* Adds a button that sends VV_CHANGE, with one as its value to open. */
    bool collapsed;
} VividPanel;
VividId vivid_panel(Vivid *ui, VividId parent, VividPanel p);
#define Panel(...) VV_MAKE_TEXT(vivid_panel, VividPanel, title, __VA_ARGS__)
typedef struct { VV_BOX; float gap; } VividPanelPart; /* 8 points between children. */
/* Anything in place of the icon, such as an avatar. */
VividId vivid_panelicon(Vivid *ui, VividId parent, VividPanelPart p);
#define PanelIcon(...) VV_MAKE(vivid_panelicon, VividPanelPart, __VA_ARGS__)
VividId vivid_panelactions(Vivid *ui, VividId parent, VividPanelPart p);
#define PanelActions(...) VV_MAKE(vivid_panelactions, VividPanelPart, __VA_ARGS__)
VividId vivid_panelfooter(Vivid *ui, VividId parent, VividPanelPart p);
#define PanelFooter(...) VV_MAKE(vivid_panelfooter, VividPanelPart, __VA_ARGS__)

/* When scrollbars show. The default is whenever there is more to see. */
typedef enum { VV_BARS_OVERFLOW, VV_BARS_ACTIVE, VV_BARS_HIDDEN } VividBars;

/* A box that scrolls, with bars to drag. Give it a height, a max_height or VV_FILL. */
typedef struct {
    VV_BOX;
    VividBars bars;   /* VV_BARS_ACTIVE hides them a moment after the last movement. */
    bool horizontal;  /* Scrolls sideways instead. */
    bool both;
    bool focusable; /* A Tab stop that scrolls with the arrow, page, Home and End keys. */
    const char *label;
    VividScale padding, gap; /* None by default. */
    VividSelf align; /* Stretched by default, and at the top when it scrolls sideways. */
} VividScrollArea;
VividId vivid_scrollarea(Vivid *ui, VividId parent, VividScrollArea p);
#define ScrollArea(...) VV_MAKE(vivid_scrollarea, VividScrollArea, __VA_ARGS__)
/* The key of the part that scrolls, for vivid_scroll_offset and vivid_scroll_set. */
VividKey vivid_scrollarea_view(VividKey key);

/* A bar for a scroll node of your own that has keep_scroll set. Put it after that node, in a
   parent that has the node's bounds. It draws nothing when everything fits. */
typedef struct {
    VV_BOX;
    VividKey target;
    bool horizontal;
    VividBars bars;
    float inset; /* Shortens the far end, where another bar is. */
} VividScrollbar;
VividId vivid_scrollbar(Vivid *ui, VividId parent, VividScrollbar p);
#define Scrollbar(...) VV_MAKE(vivid_scrollbar, VividScrollbar, __VA_ARGS__)

typedef enum { VV_BUILD_DEVELOPMENT, VV_BUILD_RELEASED } VividBuild;
/* What an application is, for its About window. The block adds links in a row. */
typedef struct {
    VV_BOX;
    const char *name, *version, *tagline, *credits;
    const char *icon; /* An icon, an image, or the file of one. */
    VividImage image;
    const char *file;
    VividBuild build;
    const char *date;
} VividAbout;
VividId vivid_about(Vivid *ui, VividId parent, VividAbout p);
#define About(...) VV_MAKE_TEXT(vivid_about, VividAbout, name, __VA_ARGS__)

#endif
