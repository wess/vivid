#ifndef VIVID_KIT_DEVTOOLS_H
#define VIVID_KIT_DEVTOOLS_H

#include <vivid/kit/base.h>

/* Reports do nothing until vivid_dev_start or the first inspector. They are copied, and any thread
   may send them while ui exists. Don't report secrets, because the inspector shows what it gets. */

typedef struct { const char *file; int line; } VividDevSource;
#define VV_DEV_HERE ((VividDevSource){__FILE__, __LINE__})
typedef struct { const char *name, *value; } VividDevPair;

/* The most records of each kind, and the bytes that each kind may take. The oldest ones go
   first. Zero selects 1,000 logs, 1,000 requests, 4,000 events and 4 MB. */
typedef struct { unsigned logs, requests, events; size_t bytes; } VividDevLimits;
/* Keeps records from now on, so that an inspector shows what happened before it opened. Call it
   on the UI thread. The limits only count the first time. */
bool vivid_dev_start(Vivid *ui, VividDevLimits limits);
bool vivid_dev_started(const Vivid *ui);
/* Seconds since records are kept. Every time below is on this clock. */
double vivid_dev_time(const Vivid *ui);
/* Removes the logs, requests and events. */
void vivid_dev_clear(Vivid *ui);

/* Logs. A record that repeats the last one adds to its count. */
typedef enum { VV_DEV_LOG, VV_DEV_DEBUG, VV_DEV_INFO, VV_DEV_WARNING, VV_DEV_ERROR, VV_DEV_LEVELS } VividDevLevel;
typedef struct {
    VividDevLevel level;
    const char *message;
    const VividDevPair *details;
    size_t detail_count;
    VividDevSource source;
} VividDevLog;
void vivid_dev_log(Vivid *ui, VividDevLog log);
/* Logs a message with the current line. */
#define VV_DEV_NOTE(ui, severity, text) \
    vivid_dev_log((ui), (VividDevLog){.level = (severity), .message = (text), .source = VV_DEV_HERE})

typedef enum {
    VV_DEV_OTHER, VV_DEV_DOCUMENT, VV_DEV_STYLESHEET, VV_DEV_IMAGE, VV_DEV_FONT, VV_DEV_SCRIPT,
    VV_DEV_FETCH, VV_DEV_SOCKET, VV_DEV_MEDIA, VV_DEV_KINDS
} VividDevKind;
typedef enum { VV_DEV_PENDING, VV_DEV_FINISHED, VV_DEV_FAILED, VV_DEV_CANCELED } VividDevState;
typedef enum {
    VV_DEV_STALLED, VV_DEV_DNS, VV_DEV_CONNECT, VV_DEV_TLS, VV_DEV_WAITING, VV_DEV_RECEIVING, VV_DEV_PHASES
} VividDevPhase;
typedef struct {
    const char *method, *url; /* GET by default. */
    VividDevKind kind;
    VividDevState state;
    int status;
    const char *status_text, *protocol, *address, *priority;
    uint64_t transferred, size; /* Bytes on the network, and after decoding. */
    bool cached;
    const VividDevPair *sent, *received;
    size_t sent_count, received_count;
    const char *body, *reply;
    const char *error;
    VividDevSource source;
    double started;                /* Now by default. */
    double phases[VV_DEV_PHASES];  /* Seconds in each. */
    double duration;               /* The sum of the phases by default, or the time until it ended. */
} VividDevRequest;
/* Adds a request, which may have ended already. Returns its number, or zero. */
uint64_t vivid_dev_begin(Vivid *ui, VividDevRequest request);
/* Sets the members that are given and keeps the others. A state of zero means finished. */
void vivid_dev_finish(Vivid *ui, uint64_t request, VividDevRequest result);

/* Storage. A domain is one table, such as a settings file or a cache. */
typedef enum { VV_DEV_LOCAL, VV_DEV_SESSION, VV_DEV_COOKIES, VV_DEV_DATABASE, VV_DEV_CACHE, VV_DEV_STORES } VividDevStore;
typedef struct {
    const char *key, *value;
    const char *const *extra; /* One for each column of the domain. */
} VividDevEntry;
typedef struct {
    const char *id, *name;
    VividDevStore kind;
    const char *const *columns; /* Headings beside the key and the value. */
    size_t column_count;
    const VividDevEntry *entries;
    size_t count;
} VividDevStorage;
/* Adds a domain, or replaces the one with its id. Ids of more than 256 bytes are cut. */
void vivid_dev_storage(Vivid *ui, VividDevStorage storage);
void vivid_dev_storage_remove(Vivid *ui, const char *id);

typedef enum { VV_DEV_FRAME, VV_DEV_LAYOUT, VV_DEV_PAINT, VV_DEV_WORK, VV_DEV_NETWORK, VV_DEV_BANDS } VividDevBand;
typedef struct {
    VividDevBand band;
    const char *name;
    double start, duration; /* Seconds. */
    VividDevSource source;
} VividDevEvent;
void vivid_dev_event(Vivid *ui, VividDevEvent event);
/* Runs a block once and reports how long it took. Leaving it with break or return reports
   nothing. */
#define VV_DEV_MEASURE(ui, kind, text) \
    for (double vv_from = vivid_dev_time(ui), vv_once = 1; vv_once > 0; \
         vv_once = 0, vivid_dev_event((ui), (VividDevEvent){(kind), (text), vv_from, \
                                      vivid_dev_time(ui) - vv_from, VV_DEV_HERE}))
/* While this is true, an inspector records each frame of the windows that it shows. */
bool vivid_dev_recording(const Vivid *ui);

/* Such as text that is hard to read, or a control without a label. The worst come first, in window
   points. It returns how many there are, and needs no inspector, so tests can use it. */
typedef enum { VV_DEV_NOTICE, VV_DEV_CAUTION, VV_DEV_SEVERE } VividDevSeverity;
typedef struct {
    VividDevSeverity severity;
    const char *rule; /* Such as "Text contrast". */
    char element[48], message[128];
    char text[48]; /* What the element says, if anything. It can end in the middle. */
    VividKey key;
    VividRect rect;
} VividDevFinding;
size_t vivid_dev_audit(Vivid *ui, VividDevFinding *findings, size_t capacity);

/* An attribute that the inspector shows, such as a row's number in a database. Call it after the
   element is added. Texts are copied and cut to 100 bytes. */
void vivid_dev_attribute(Vivid *ui, VividId node, const char *name, const char *value);
bool vivid_dev_watching(const Vivid *ui); /* An inspector shows this window. */
#define VV_DEV_ATTRIBUTE(ui, node, name, ...) \
    ((void)(vivid_dev_watching(ui) ? (vivid_dev_attribute((ui), (node), (name), vivid_format((ui), __VA_ARGS__)), 0) : 0))

/* For tests and tools of your own, on the UI thread. They fill in up to capacity items and return
   how many there are. Texts are frame storage. */
typedef struct { VividDevLog log; double time; unsigned count; } VividDevLogged;
typedef struct { uint64_t id; VividDevRequest request; } VividDevRequested;
size_t vivid_dev_logs(Vivid *ui, VividDevLogged *logs, size_t capacity);
size_t vivid_dev_requests(Vivid *ui, VividDevRequested *requests, size_t capacity);
/* Each element comes after its parent, and the first one is the window. What a text field holds is
   left out. */
typedef struct {
    const char *name, *id, *label, *text;
    size_t parent;
    unsigned depth;
    VividRole role;
    VividKey key;
    VividRect rect;
    VividDevSource source;
    bool shown, disabled, focusable; /* Shown means that some part is in view. */
} VividDevElement;
size_t vivid_dev_elements(Vivid *ui, VividDevElement *elements, size_t capacity);
/* Frames a second, while frames of the window follow each other. Zero while it rests. */
double vivid_dev_rate(Vivid *ui);

typedef enum {
    VV_DEV_ELEMENTS, VV_DEV_REQUESTS, VV_DEV_SOURCES, VV_DEV_TIMELINES, VV_DEV_STORAGE, VV_DEV_LAYERS,
    VV_DEV_LOGS, VV_DEV_AUDIT, VV_DEV_TABS
} VividDevTab;
typedef enum { VV_DEV_RIGHT, VV_DEV_BOTTOM, VV_DEV_WINDOW } VividDevDock;
typedef enum { VV_DEV_STYLES, VV_DEV_BOX, VV_DEV_NODE, VV_DEV_SIDEBARS } VividDevSidebar;
typedef enum {
    VV_DEV_DOCKED, /* The user asked for another place, which is in dock. */
    VV_DEV_OPENED,
    VV_DEV_PICKING, /* Picking an element began or ended. */
    VV_DEV_SHOWN /* A source line was shown. */
} VividDevWhat;
typedef struct {
    VividDevWhat what;
    VividDevDock dock;
    VividDevTab tab;
    bool picking;
    VividDevSource source;
} VividDevChange;

/* Leaves itself out of what it shows. Sends VV_DISMISS for the close button, and VV_CHANGE with a
   VividDevChange in data. Recording stops when it leaves the view. */
typedef struct {
    VV_BOX;
    VV_SEND;
    Vivid *window;         /* The window to inspect. The one that shows it by default. */
    VividDevDock dock;     /* The place it is in, which marks a button. */
    VividDevTab tab;       /* These three say how it starts. */
    VividDevSidebar sidebar;
    bool drawer;           /* The logs show below the other tabs. */
    bool fixed;            /* Has no buttons to move or close it. */
} VividDevTools;
VividId vivid_devtools(Vivid *ui, VividId parent, VividDevTools p);
#define DevTools(...) VV_MAKE(vivid_devtools, VividDevTools, __VA_ARGS__)

/* Opens an inspector for ui in a window of its own. The handler of p gets its events. NULL when the
   host can't open a window. */
Vivid *vivid_devtools_open(Vivid *ui, VividDevTools p);

/* These change an inspector by its key, in the window that shows it. */
void vivid_devtools_tab(Vivid *ui, VividKey key, VividDevTab tab);
void vivid_devtools_drawer(Vivid *ui, VividKey key, bool open);
void vivid_devtools_pick(Vivid *ui, VividKey key, bool on);
void vivid_devtools_record(Vivid *ui, VividKey key, bool on);
/* Selects the element at a point of the inspected window. */
bool vivid_devtools_pick_at(Vivid *ui, VividKey key, float x, float y);
/* Selects the element with a key of its own. */
bool vivid_devtools_select(Vivid *ui, VividKey key, VividKey element);
void vivid_devtools_source(Vivid *ui, VividKey key, VividDevSource source);
typedef struct {
    VividDevTab tab;
    bool drawer, picking, recording, selected;
    char name[48];
    VividKey key; /* Its key, or zero. */
    VividRect rect;
    size_t elements;
} VividDevView;
bool vivid_devtools_view(Vivid *ui, VividKey key, VividDevView *view);

#endif
