#ifndef VIVID_KIT_DATA_H
#define VIVID_KIT_DATA_H

#include <vivid/kit/base.h>

/* Builds the row at an index under parent. It runs during the view, only for what is near the
   visible part, and may run twice for a row. */
typedef void (*VividRowBuild)(Vivid *ui, VividId parent, size_t index, void *data);

/* A set of row numbers. Zeroed memory is an empty set. It is kept as ranges, so selecting a
   million rows in a line costs the same as selecting one. */
typedef struct { size_t first, end; } VividRowRange;
typedef struct { VividRowRange *ranges; size_t count, capacity; } VividRows;
bool vivid_rows_has(const VividRows *rows, size_t row);
/* Adds or removes the rows from first up to end. Returns false when memory runs out. */
bool vivid_rows_set(VividRows *rows, size_t first, size_t end, bool on);
size_t vivid_rows_count(const VividRows *rows);
/* The first row in the set that is not before from. Returns false when there is none. */
bool vivid_rows_next(const VividRows *rows, size_t from, size_t *row);
void vivid_rows_free(VividRows *rows);

/* The same for keys, such as the open branches of a tree. */
typedef struct { VividKey *keys; size_t count, capacity; } VividKeys;
bool vivid_keys_has(const VividKeys *keys, VividKey key);
bool vivid_keys_set(VividKeys *keys, VividKey key, bool on);
void vivid_keys_free(VividKeys *keys);

/* Moves one item of an array, as an event from a reordered list asks for. Positions outside the
   array change nothing. */
void vivid_reorder(void *items, size_t count, size_t size, size_t from, size_t to);

/* Sections that open and close. It takes a block of AccordionItem. */
typedef struct {
    VV_BOX;
    bool multiple; /* More than one section can be open. */
    VividScale radius, gap; /* VV_SM and 8 points by default. */
    bool disabled;
} VividAccordion;
VividId vivid_accordion(Vivid *ui, VividId parent, VividAccordion p);
#define Accordion(...) VV_MAKE(vivid_accordion, VividAccordion, __VA_ARGS__)

/* Its block runs while the section is open. Sends VV_CHANGE with one or zero in value. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *note, *icon;
    bool open; /* How the section starts. Changing it later opens or closes the section. */
} VividAccordionItem;
VividId vivid_accordionitem(Vivid *ui, VividId parent, VividAccordionItem p);
#define AccordionItem(...) VV_MAKE_TEXT(vivid_accordionitem, VividAccordionItem, label, __VA_ARGS__)

/* A picture of someone, or the initials of their name in a color that the name picks. */
typedef struct {
    VV_BOX;
    const char *name;
    const char *initials; /* Shown instead of the ones from the name. */
    VividImage image;
    const char *file, *url;  /* A picture that loads in the background, as in Picture. The initials
                                show until it is there. */
    const char *icon; /* "user" by default, when there is no name. */
    VividColor color;
    VividVariant variant;    /* VV_LIGHT by default. */
    VividScale size, radius; /* VV_MD and VV_SCALE_FULL by default. */
} VividAvatar;
VividId vivid_avatar(Vivid *ui, VividId parent, VividAvatar p);
#define Avatar(...) VV_MAKE_TEXT(vivid_avatar, VividAvatar, name, __VA_ARGS__)

/* Avatars that overlap. Those beyond the limit become a number at the end. */
typedef struct {
    VV_BOX;
    const VividAvatar *avatars;
    size_t count;
    size_t limit; /* Zero shows them all. */
    size_t total; /* Counts people that are not in the array. */
    VividScale size; /* VV_MD by default. */
    VividColor ring; /* The color behind the group. The body color by default. */
} VividAvatarGroup;
VividId vivid_avatargroup(Vivid *ui, VividId parent, VividAvatarGroup p);
#define AvatarGroup(...) VV_MAKE(vivid_avatargroup, VividAvatarGroup, __VA_ARGS__)

/* Text with bullets, numbers or icons. An item's own icon wins over the list's. */
typedef struct {
    VV_BOX;
    const VividOption *items;
    size_t count;
    bool ordered;
    size_t start; /* The first number, one by default. */
    const char *icon;
    VividColor color;       /* Of the bullets. Dimmed by default. */
    VividScale size, gap;   /* VV_MD and VV_XS by default. */
} VividList;
VividId vivid_list(Vivid *ui, VividId parent, VividList p);
#define List(...) VV_MAKE(vivid_list, VividList, __VA_ARGS__)

typedef struct {
    const char *title, *note, *time, *icon;
    VividColor color;
} VividMoment;
typedef struct {
    VV_BOX;
    const VividMoment *items;
    size_t count;
    int64_t active;   /* The last item that is done. Below zero, none is. */
    VividColor color; /* The primary color by default. */
    VividScale size;  /* VV_SM by default. */
} VividTimeline;
VividId vivid_timeline(Vivid *ui, VividId parent, VividTimeline p);
#define Timeline(...) VV_MAKE(vivid_timeline, VividTimeline, __VA_ARGS__)

typedef struct {
    const char *label, *icon;
    VividColor dot; /* A status, shown before the label. */
    bool disabled;
    bool modified; /* Shows a dot, for unsaved work. */
    bool fixed;    /* Has no close button. */
} VividTab;

/* Tabs above or beside a panel. It takes a block, which is the panel of the active tab. Sends
   VV_CHANGE with the tab's position in index. */
typedef enum { VV_TABS_LINE, VV_TABS_OUTLINE, VV_TABS_PILLS } VividTabStyle;
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label;
    const VividTab *tabs;
    size_t count;
    int64_t active;
    VividTabStyle style;
    VividColor color;
    VividScale size; /* VV_SM by default. */
    VividAlign justify;
    bool vertical;       /* Puts the tabs at the start of the panel. */
    bool full;           /* Tabs share the whole width. */
    bool manual;         /* Arrow keys move the focus, and Enter or Space changes the tab. */
} VividTabs;
VividId vivid_tabs(Vivid *ui, VividId parent, VividTabs p);
#define Tabs(...) VV_MAKE(vivid_tabs, VividTabs, __VA_ARGS__)

/* Sends VV_CHANGE for the tab to show, VV_DISMISS to close one, VV_DROP with the old position in
   index and the new one in value, VV_PRESS to add one, and VV_MENU for a secondary click. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const VividTab *tabs;
    size_t count;
    int64_t active;
    VividScale size; /* VV_SM by default. */
    bool no_close, no_add, no_reorder;
} VividTabBar;
VividId vivid_tabbar(Vivid *ui, VividId parent, VividTabBar p);
#define TabBar(...) VV_MAKE(vivid_tabbar, VividTabBar, __VA_ARGS__)
/* Where the active tab is after one was removed. Count is the number of tabs left. */
int64_t vivid_tab_removed(int64_t active, int64_t removed, size_t count);

/* A scrolling list that builds only the rows in view. Its cost doesn't depend on the count.
   Sends VV_WHEEL when it scrolls, with the first visible row in index. */
typedef struct {
    VV_BOX; /* The height is 240 by default. With only max_height, short lists take less. */
    VV_SEND;
    const char *label;
    size_t count;
    VividRowBuild row;
    uint64_t (*identify)(size_t index, void *data); /* A name for each row that isn't its
        position. With it, the list keeps its place when rows are added or removed above. */
    void *data;
    bool varied;      /* Rows differ in height, and are measured as they appear. */
    float row_height; /* The height of every row, or a guess for varied rows. Zero measures. */
    float gap, padding;
    float overscan;   /* Points to build beyond each edge. Two rows by default. */
    bool follow;      /* Stays at the end as rows arrive, until the user scrolls up. */
    bool bottom;      /* Rows that don't fill the list sit at its bottom. */
    bool no_bar;
} VividVirtualList;
VividId vivid_virtuallist(Vivid *ui, VividId parent, VividVirtualList p);
#define VirtualList(...) VV_MAKE(vivid_virtuallist, VividVirtualList, __VA_ARGS__)

/* Scrolls a VirtualList, TableView or TreeView to a row, now or when it is next on screen. An
   index past the end is the last row. */
typedef enum { VV_SHOW_NEAREST, VV_SHOW_TOP, VV_SHOW_CENTER, VV_SHOW_BOTTOM } VividShow;
void vivid_virtuallist_show(Vivid *ui, VividKey key, size_t index, VividShow how);
typedef struct {
    size_t first, count;
    double offset, limit; /* Points. The limit is a guess until every row was measured. */
    bool end;             /* The last row is in view. */
} VividListView;
VividListView vivid_virtuallist_view(Vivid *ui, VividKey key);

/* A filter and an order that leave the collection alone, so index is always a position in it. Sends
   VV_CHANGE for a selected item, and VV_SUBMIT for Enter and a double click. */
typedef struct {
    VV_BOX; /* With a height, it scrolls and builds only the rows in view. */
    VV_SEND;
    const char *label;
    size_t count;
    VividRowBuild item;
    bool (*filter)(size_t index, void *data);
    int (*compare)(size_t a, size_t b, void *data);
    void *data;
    unsigned revision; /* Change it with the data, and items are only sorted again then. Zero
                          checks the order in every frame. */
    unsigned columns;  /* More than one makes a grid. */
    VividScale gap;    /* VV_SM by default. */
    bool varied;       /* Rows differ in height. */
    bool selectable;
    int64_t selected;  /* VV_NO_OPTION when nothing is. */
    const char *empty; /* "Nothing to show" by default. */
    void (*none)(Vivid *ui, VividId parent, void *data); /* Builds the empty state instead. */
} VividDataView;
VividId vivid_dataview(Vivid *ui, VividId parent, VividDataView p);
#define DataView(...) VV_MAKE(vivid_dataview, VividDataView, __VA_ARGS__)

typedef struct {
    const char *title;
    float width;     /* Fixed. Without it, columns share the space by weight. */
    float weight;    /* One by default. */
    float min_width; /* 60 by default. */
    VividAlign align;
    bool sortable;
    bool fixed; /* Can't be resized. */
} VividColumn;

/* A small table of text. */
typedef struct {
    VV_BOX;
    const VividColumn *columns;
    size_t column_count;
    const char *const *cells;
    size_t rows;
    const char *caption;
    bool caption_top;
    bool striped, hover;
    bool border, column_lines;
    VividScale size, gap; /* The text, VV_SM by default, and the cell padding, VV_SM by default. */
} VividTable;
VividId vivid_table(Vivid *ui, VividId parent, VividTable p);
#define Table(...) VV_MAKE(vivid_table, VividTable, __VA_ARGS__)

/* Index is the row's position in the data. Sends VV_CHANGE with the selection in data, VV_SUBMIT,
   VV_MENU, VV_PRESS for a new sort and VV_DRAG for a resized column, with the column in index. */
typedef enum { VV_SELECT_NONE, VV_SELECT_ONE, VV_SELECT_MANY } VividSelectMode;
typedef struct {
    VV_BOX; /* With a height, rows scroll under the header. Without one, all rows are built. */
    VV_SEND;
    const char *label;
    const VividColumn *columns;
    size_t column_count, rows;
    const char *(*text)(Vivid *ui, size_t row, size_t column, void *data);
    /* Builds a cell. It returns false to use the text instead. */
    bool (*cell)(Vivid *ui, VividId parent, size_t row, size_t column, void *data);
    int (*compare)(size_t a, size_t b, size_t column, void *data);
    void *data;
    unsigned revision; /* As in DataView. */
    int sort;          /* A column counted from one, negative for descending. Zero is unsorted.
                          The user changes it from here on. */
    VividSelectMode select;
    VividRows *selection; /* The selected rows. Without one, the table keeps its own. */
    float row_height;     /* Follows the text size by default. */
    VividScale size;      /* VV_SM by default. */
    bool striped, hover, border, column_lines;
    const char *empty; /* "No data" by default. */
    void (*none)(Vivid *ui, VividId parent, void *data); /* Builds the empty state instead. */
} VividTableView;
VividId vivid_tableview(Vivid *ui, VividId parent, VividTableView p);
#define TableView(...) VV_MAKE(vivid_tableview, VividTableView, __VA_ARGS__)

/* Asks for the children of open branches only. Sends VV_CHANGE for the selected node, VV_PRESS for
   a branch that opened or closed, VV_SUBMIT and VV_MENU, with the node's id in index. */
typedef struct {
    VividKey id; /* Unique in the tree, and not zero. */
    const char *label, *detail, *icon;
    bool branch; /* Has children, or may have some. */
    bool loading, disabled;
} VividTreeNode;
typedef struct {
    VV_BOX; /* With a height, it scrolls and builds only the rows in view. */
    VV_SEND;
    const char *label;
    /* Describes one child of a node, or of the tree when from is zero. Returns false after the
       last child. */
    bool (*child)(Vivid *ui, VividKey from, size_t index, VividTreeNode *node, void *data);
    void *data;
    unsigned revision; /* Change it with the data, and the tree is only read again then. Zero
                          reads the open branches in every frame. */
    VividKey selected;
    VividKeys *open;   /* The open branches. Without one, the tree keeps its own. */
    bool expanded;     /* Starts with every branch open. The set then holds the closed ones. */
    bool lines;        /* Draws a guide for each level. */
    VividScale size;   /* VV_SM by default. */
    const char *empty;
} VividTreeView;
VividId vivid_treeview(Vivid *ui, VividId parent, VividTreeView p);
#define TreeView(...) VV_MAKE(vivid_treeview, VividTreeView, __VA_ARGS__)
/* Scrolls to a node that is not inside a closed branch. */
bool vivid_treeview_show(Vivid *ui, VividKey key, VividKey node, VividShow how);

/* A block that can be dragged onto a DropTarget. From the keyboard, Enter or Space picks it up,
   Tab goes to a target, and Enter drops it there. */
typedef struct {
    VV_BOX;
    const char *kind;  /* What it is. Targets accept kinds. */
    void *payload;     /* Handed to the target. It must outlive the drag. */
    const char *label; /* Follows the pointer. */
    bool disabled;
} VividDraggable;
VividId vivid_draggable(Vivid *ui, VividId parent, VividDraggable p);
#define Draggable(...) VV_MAKE_TEXT(vivid_draggable, VividDraggable, kind, __VA_ARGS__)

/* A block that takes drags. Sends VV_DROP, with the payload in data and the kind in text. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *accept; /* Kinds, separated by spaces. */
    const char *label;
    bool plain; /* Shows nothing while a drag is over it. */
    VividScale radius;
} VividDropTarget;
VividId vivid_droptarget(Vivid *ui, VividId parent, VividDropTarget p);
#define DropTarget(...) VV_MAKE_TEXT(vivid_droptarget, VividDropTarget, accept, __VA_ARGS__)

/* Dragging, or Alt with the arrow keys, sends VV_DROP with the old position in index and the new
   one in value. See vivid_reorder. */
typedef struct {
    VV_BOX; /* With a height or a maximum, it scrolls. */
    VV_SEND;
    const char *label;
    size_t count;
    VividRowBuild row;
    const char *(*name)(size_t index, void *data); /* "Item 1" and so on by default. */
    void *data;
    float gap; /* 4 points by default, and none below zero. */
    bool horizontal;
    bool grip; /* Rows are dragged by a handle, not anywhere. */
} VividSortableList;
VividId vivid_sortablelist(Vivid *ui, VividId parent, VividSortableList p);
#define SortableList(...) VV_MAKE(vivid_sortablelist, VividSortableList, __VA_ARGS__)

#endif
