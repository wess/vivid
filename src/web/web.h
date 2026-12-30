#ifndef VV_WEB_VIEW_H
#define VV_WEB_VIEW_H

#include "../internal.h"
#include <vivid/web.h>

enum { VV_WEB_PARTS = 32, VV_WEB_NEWS = 1024, VV_WEB_ORIGIN = 300 };

typedef struct VvNews {
    struct VvNews *next;
    VividWebNews what;
    unsigned loads;
    size_t bytes;
    char origin[VV_WEB_ORIGIN];
    char text[];
} VvNews;

struct VividWeb {
    VividWeb *next;
    Vivid *ui;
    char *url, *html;
    char *shown;
    char *folder, *script, *title;
    unsigned loads;
    VividWebOptions options;
    VividKey key;
    float radius;
    uint64_t seen;
    void *native;
    VvNews *news, *newest;
    char origin[VV_WEB_ORIGIN];
    size_t news_count, news_bytes;
    bool loading, back, forward, broken;
};

/* Where a page goes, in window points. */
typedef struct {
    VividRect rect;
    VividRect visible;
    VividRect parts[VV_WEB_PARTS]; /* What nothing covers. They don't overlap. */
    unsigned count;
    float radius;
} VvWebPlace;

typedef enum { VV_WEB_GO_BACK, VV_WEB_GO_FORWARD, VV_WEB_RELOAD, VV_WEB_HALT } VvWebStep;

/* All of it runs on the main thread. */
struct VvWebHost {
    bool (*open)(void *host, VividWeb *web);
    void (*close)(VividWeb *web);
    void (*place)(void *host, Vivid *ui, VividWeb *web, const VvWebPlace *place);
    void (*load)(VividWeb *web);
    void (*run)(VividWeb *web, const char *script);
    void (*step)(VividWeb *web, VvWebStep step);
};

void vv_web_news(VividWeb *web, VividWebNews what, const char *text);
void vv_web_message(VividWeb *web, const char *origin, const char *text);
void vv_web_origin(const char *url, char out[VV_WEB_ORIGIN]);
bool vv_web_allowed(const VividWeb *web, const char *url);
/* The caller frees it. */
uint8_t *vv_web_file(const VividWeb *web, const char *path, size_t *bytes, const char **type);
/* The caller frees it. */
char *vv_web_script(const VividWeb *web, const char *send);

unsigned vv_web_cut(VividRect visible, const VividRect *holes, unsigned count, VividRect *parts);

#endif
