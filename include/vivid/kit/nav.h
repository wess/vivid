#ifndef VIVID_KIT_NAV_H
#define VIVID_KIT_NAV_H

#include <vivid/kit/base.h>
#include <vivid/system.h>

/* The way to the current place, which is the last item. The others are links that send VV_PRESS
   with their position in index. A disabled item is plain text. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const VividOption *items;
    size_t count;
    const char *separator; /* Text or an icon's name. "/" by default. */
    VividScale size;       /* VV_SM by default. */
} VividBreadcrumbs;
VividId vivid_breadcrumbs(Vivid *ui, VividId parent, VividBreadcrumbs p);
#define Breadcrumbs(...) VV_MAKE(vivid_breadcrumbs, VividBreadcrumbs, __VA_ARGS__)

/* Sends VV_PRESS. A nested one takes a block of more links, which runs while it is open, and sends
   VV_CHANGE with one in value when it opens. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *note;
    const char *icon, *badge; /* The badge is a short text at the end, such as a count. */
    VividColor color;
    bool active;
    bool nested;
    bool open; /* The first state of a nested link. The component keeps it after that. */
} VividNavLink;
VividId vivid_navlink(Vivid *ui, VividId parent, VividNavLink p);
#define NavLink(...) VV_MAKE_TEXT(vivid_navlink, VividNavLink, label, __VA_ARGS__)

/* Links in a row, some with menus of more links. Each sends VV_INVOKE with its own action. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const VividMenuItem *items;
    size_t count;
    unsigned active; /* The action of the current link. The menu that holds it is lit too. */
    VividScale size; /* VV_SM by default. */
} VividNavigationMenu;
VividId vivid_navigationmenu(Vivid *ui, VividId parent, VividNavigationMenu p);
#define NavigationMenu(...) VV_MAKE(vivid_navigationmenu, VividNavigationMenu, __VA_ARGS__)

/* Buttons for the pages of a long list. Pages count from one. Sends VV_CHANGE with the page in
   index. */
typedef struct {
    VV_BOX;
    VV_SEND;
    int64_t page, total;
    int siblings;    /* Pages beside the current one. One by default, and none below zero. */
    int boundaries;  /* Pages at each end. One by default, and none below zero. */
    bool edges;      /* Adds buttons for the first and the last page. */
    bool no_arrows;  /* Hides the buttons for the page before and after. */
    VividColor color;
    VividScale size, radius; /* VV_SM by default. */
} VividPagination;
VividId vivid_pagination(Vivid *ui, VividId parent, VividPagination p);
#define Pagination(...) VV_MAKE(vivid_pagination, VividPagination, __VA_ARGS__)

/* A thin bar at the bottom of a window. It takes a block of StatusItem and StatusGroup. */
typedef struct {
    VV_BOX;          /* 28 points high by default. */
    bool top;        /* Draws the line below the bar, for one at the top of a window. */
} VividStatusBar;
VividId vivid_statusbar(Vivid *ui, VividId parent, VividStatusBar p);
#define StatusBar(...) VV_MAKE(vivid_statusbar, VividStatusBar, __VA_ARGS__)

typedef enum { VV_STATUS_LEFT, VV_STATUS_CENTER, VV_STATUS_RIGHT } VividStatusSide;
/* One of the three parts of a StatusBar. Add them from left to right. */
typedef struct {
    VV_BOX;
    VividStatusSide side;
} VividStatusGroup;
VividId vivid_statusgroup(Vivid *ui, VividId parent, VividStatusGroup p);
#define StatusGroup(...) VV_MAKE(vivid_statusgroup, VividStatusGroup, __VA_ARGS__)

/* Text and an icon in the bar's style. With an action or a handler it sends VV_PRESS. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *icon;
    VividColor color; /* Dimmed by default. */
} VividStatusItem;
VividId vivid_statusitem(Vivid *ui, VividId parent, VividStatusItem p);
#define StatusItem(...) VV_MAKE_TEXT(vivid_statusitem, VividStatusItem, label, __VA_ARGS__)

/* Progress through ordered steps. Steps before the active one are done. An active step past the
   end means that all of them are. */
typedef struct {
    VV_BOX;
    const VividOption *steps; /* An icon takes the place of the number. */
    size_t count;
    int64_t active;
    VividColor color;
} VividStepper;
VividId vivid_stepper(Vivid *ui, VividId parent, VividStepper p);
#define Stepper(...) VV_MAKE(vivid_stepper, VividStepper, __VA_ARGS__)

#endif
