#ifndef VIVID_WEB_H
#define VIVID_WEB_H

#include <vivid/event.h>

/* A page keeps its state while no view shows it. The engine is WebKit on macOS and WebView2 on
   Windows, and starts with the first page. Linux shows a placeholder. */
typedef struct VividWeb VividWeb;

typedef struct {
    const char *url;     /* https, http or file. */
    const char *html;    /* A page in memory, when there is no url. */
    /* Files for vivid://localhost/, where modules and fetch work. Entry is "index.html" by default.
       Links can't leave the folder. */
    const char *folder, *entry;
    const char *script;  /* Runs in every page before its own scripts. */
    unsigned action;     /* The action of its events. */
    bool transparent;    /* The window shows where the page has no background. */
    bool forgetful;      /* Keeps cookies and files in memory only. */
    bool inspect;        /* Allows the engine's developer tools. */
} VividWebOptions;

/* Copies its options. NULL when they name no page that it could load, or without memory. */
VividWeb *vivid_web(VividWebOptions options);
void vivid_web_free(VividWeb *web);
/* False on systems without an engine, and in tests. */
bool vivid_web_available(const Vivid *ui);

/* Each one sends events of the kind VV_WEB. Index is one of these, and data is the VividWeb. */
typedef enum {
    VV_WEB_STARTED, /* A page began to load. Text is its address. */
    VV_WEB_FINISHED,
    VV_WEB_FAILED,   /* Text says why. */
    VV_WEB_URL,      /* Text is the new address. */
    VV_WEB_TITLE,    /* Text is the new title. */
    VV_WEB_MESSAGE,  /* The page called vivid.postMessage(text). Any page can, so look at the
                        origin in the status before you trust it. Frames inside of a page can't. */
    VV_WEB_LINK      /* The page wants to open a window, or a link that no page can show, such as
                        mailto. Nothing happens unless the application calls vivid_open_url. */
} VividWebNews;

bool vivid_web_load(VividWeb *web, const char *url);
bool vivid_web_html(VividWeb *web, const char *html);
/* Runs a script in the page. False while there is no page. */
bool vivid_web_run(VividWeb *web, const char *script);
bool vivid_web_back(VividWeb *web);
bool vivid_web_forward(VividWeb *web);
bool vivid_web_reload(VividWeb *web);
bool vivid_web_stop(VividWeb *web);

typedef struct {
    const char *url, *title;
    /* Where the page that sent a VV_WEB_MESSAGE comes from, such as https://example.com:8080.
       Compare all of it, not the url: the page may have moved on after it spoke. */
    const char *origin;
    bool open, loading, back, forward;
} VividWebStatus;
/* Its text lasts until the next event. */
VividWebStatus vivid_web_status(const VividWeb *web);

/* Puts the page over the node with this key, in the frame that is being built. Menus and dialogs
   still cover it. */
void vivid_web_show(Vivid *ui, VividWeb *web, VividKey key, float radius);

#endif
