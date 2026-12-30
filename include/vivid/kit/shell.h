#ifndef VIVID_KIT_SHELL_H
#define VIVID_KIT_SHELL_H

#include <vivid/kit/base.h>
#include <vivid/window.h>

/* The width class of the window: VV_XS, VV_SM from 640 points, VV_MD from 768, VV_LG from 1024
   and VV_XL from 1280. Compare them with < and >=. */
VividScale vivid_breakpoint(const Vivid *ui);
VividScale vivid_breakpoint_of(float width);
/* A value that changes with the window's width. Each member applies from its width up. Zero keeps
   the value of the member below, and a negative member stands for zero. */
typedef struct { float base, sm, md, lg, xl; } VividResponsive;
float vivid_responsive(const Vivid *ui, VividResponsive value);
float vivid_responsive_at(VividScale breakpoint, VividResponsive value);

/* The frame of an application. The block is the content, which scrolls. The parts below take
   their places around it from anywhere in that block. */
typedef struct {
    VV_BOX;
    const char *label;   /* Names the content for assistive technology. */
    VividColor fill;     /* The body color by default. */
    VividScale padding, gap; /* Of the content. None by default. */
    bool fixed; /* The content fills its place instead of scrolling. */
} VividAppShell;
VividId vivid_appshell(Vivid *ui, VividId parent, VividAppShell p);
#define AppShell(...) VV_MAKE(vivid_appshell, VividAppShell, __VA_ARGS__)

/* The header and footer are rows across the window, 48 and 28 points high by default. The navbar
   and aside are columns between them, 220 points wide. */
typedef struct {
    VV_BOX;
    VividScale padding, gap; /* None by default. A header and a footer pad only their sides. */
    VividColor fill; /* The surface color by default. */
    bool no_border;
    bool closed; /* Slides out, and then skips the block. */
} VividShellPart;
VividId vivid_shellheader(Vivid *ui, VividId parent, VividShellPart p);
VividId vivid_shellnavbar(Vivid *ui, VividId parent, VividShellPart p);
VividId vivid_shellaside(Vivid *ui, VividId parent, VividShellPart p);
VividId vivid_shellfooter(Vivid *ui, VividId parent, VividShellPart p);
#define ShellHeader(...) VV_MAKE(vivid_shellheader, VividShellPart, __VA_ARGS__)
#define ShellNavbar(...) VV_MAKE(vivid_shellnavbar, VividShellPart, __VA_ARGS__)
#define ShellAside(...) VV_MAKE(vivid_shellaside, VividShellPart, __VA_ARGS__)
#define ShellFooter(...) VV_MAKE(vivid_shellfooter, VividShellPart, __VA_ARGS__)

/* A centered column with a greatest width: 540, 720, 960, 1140 or 1320 points. */
typedef struct {
    VV_BOX;
    VividScale size;     /* VV_MD by default. */
    VividScale padding;  /* On the sides. VV_MD by default. */
    VividScale gap;      /* None by default. */
    bool fluid;          /* As wide as its parent. */
} VividContainer;
VividId vivid_container(Vivid *ui, VividId parent, VividContainer p);
#define Container(...) VV_MAKE(vivid_container, VividContainer, __VA_ARGS__)

/* Fills its parent, with its children in the middle. */
typedef struct {
    VV_BOX;
    VividScale gap;      /* None by default. */
    bool hug;            /* Only as large as its children. */
} VividCenter;
VividId vivid_center(Vivid *ui, VividId parent, VividCenter p);
#define Center(...) VV_MAKE(vivid_center, VividCenter, __VA_ARGS__)

/* A row with even gaps, which wraps. */
typedef struct {
    VV_BOX;
    VividScale gap;      /* VV_MD by default. */
    VividSelf align;     /* Centered by default. */
    VividAlign justify;
    bool no_wrap;
    bool equal; /* Gives each child the same share of the width, on one line. */
} VividGroup;
VividId vivid_group(Vivid *ui, VividId parent, VividGroup p);
#define Group(...) VV_MAKE(vivid_group, VividGroup, __VA_ARGS__)

/* A column with even gaps. */
typedef struct {
    VV_BOX;
    VividScale gap;      /* VV_MD by default. */
    VividSelf align;     /* Stretched by default. */
    VividAlign justify;
} VividStack;
VividId vivid_stack(Vivid *ui, VividId parent, VividStack p);
#define Stack(...) VV_MAKE(vivid_stack, VividStack, __VA_ARGS__)

/* Columns of equal width. The members after columns replace it in wider windows. */
typedef struct {
    VV_BOX;
    unsigned columns; /* One by default. */
    unsigned sm, md, lg, xl;
    VividScale gap;      /* VV_MD by default. */
    VividScale row_gap;  /* The same as gap by default. */
} VividSimpleGrid;
VividId vivid_simplegrid(Vivid *ui, VividId parent, VividSimpleGrid p);
#define SimpleGrid(...) VV_MAKE(vivid_simplegrid, VividSimpleGrid, __VA_ARGS__)

/* Empty room along its parent. Without a size it takes all that is free, and so pushes the
   children around it apart. */
typedef struct { VV_BOX; VividScale size; } VividSpace;
VividId vivid_space(Vivid *ui, VividId parent, VividSpace p);
#define Space(...) VV_MAKE(vivid_space, VividSpace, __VA_ARGS__)

/* For a window with VV_FRAME_HIDDEN or VV_FRAME_NONE. Closing sends VV_CLOSE to update first. */
typedef struct {
    VV_BOX;              /* 28 points high by default. */
    float button;        /* The width of one button. 46 by default. */
    bool no_minimize, no_zoom;
} VividWindowControls;
VividId vivid_windowcontrols(Vivid *ui, VividId parent, VividWindowControls p);
#define WindowControls(...) VV_MAKE(vivid_windowcontrols, VividWindowControls, __VA_ARGS__)
/* Whether the window has no buttons of its own. */
bool vivid_windowcontrols_needed(const Vivid *ui);

/* Moves the window, and zooms it on a double click. The block goes after the title. It draws the
   window's buttons where the platform doesn't. */
typedef struct {
    VV_BOX; /* 36 points high by default. */
    const char *title;
    VividScale gap;      /* VV_XS by default. */
    VividColor fill;     /* The surface color by default. */
    bool no_controls, no_border;
} VividTitleBar;
VividId vivid_titlebar(Vivid *ui, VividId parent, VividTitleBar p);
#define TitleBar(...) VV_MAKE(vivid_titlebar, VividTitleBar, __VA_ARGS__)

/* Edges and corners to resize a window with VV_FRAME_NONE. Put it last in the outermost node. It
   is empty where the platform resizes such windows itself. */
typedef struct {
    VV_BOX;
    float edge, corner; /* Their depth. 6 and 12 points by default. */
} VividResizeHandles;
VividId vivid_resizehandles(Vivid *ui, VividId parent, VividResizeHandles p);
#define ResizeHandles(...) VV_MAKE(vivid_resizehandles, VividResizeHandles, __VA_ARGS__)

#endif
