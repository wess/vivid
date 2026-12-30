#include "web.h"

char *vv_web_script(const VividWeb *w, const char *send) {
    static const char bridge[] =
        "Object.defineProperty(window,'vivid',{value:Object.freeze({postMessage(m){%s(String(m))}})});\n%s";
    const char *own = w->script ? w->script : "";
    const size_t n = sizeof(bridge) + strlen(send) + strlen(own);
    char *out = malloc(n);
    if (out) snprintf(out, n, bridge, send, own);
    return out;
}

static const VvWebHost *host(const VividWeb *w) {
    return w && w->native && w->ui ? w->ui->hub->host->web : NULL;
}

static bool starts(const char *text, const char *with) {
    for (; *with; ++text, ++with)
        if ((*text >= 'A' && *text <= 'Z' ? *text + 32 : *text) != *with) return false;
    return true;
}

static bool clean(const char *url) {
    if (!url || !*url || strlen(url) > 1 << 20) return false;
    for (const unsigned char *p = (const unsigned char *)url; *p; ++p)
        if (*p <= ' ' || *p == 127) return false;
    return true;
}

/* A page itself can't go to a file unless it came from one. */
static bool loadable(const char *url) {
    return clean(url) && (starts(url, "https://") || starts(url, "http://") || starts(url, "file:///") ||
                          starts(url, "vivid://localhost/") || !strcmp(url, "about:blank"));
}

bool vv_web_allowed(const VividWeb *w, const char *url) {
    if (!clean(url)) return false;
    if (starts(url, "https://") || starts(url, "http://") || starts(url, "about:") ||
            starts(url, "blob:") || starts(url, "data:")) return true;
    if (starts(url, "vivid://localhost/")) return w->folder != NULL;
    return starts(url, "file:///") && w->url && starts(w->url, "file:///");
}

static bool swap(char **to, const char *text) {
    char *next = vv_strdup(text);
    if (text && !next) return false;
    free(*to);
    *to = next;
    return true;
}

static void discard(VividWeb *w) {
    while (w->news) { VvNews *n = w->news; w->news = n->next; free(n); }
    w->newest = NULL;
    w->news_count = w->news_bytes = 0;
}

static void clear(VividWeb *w) {
    discard(w);
    free(w->url);
    free(w->html);
    free(w->folder);
    free(w->script);
    free(w->title);
    free(w->shown);
    free(w);
}

VividWeb *vivid_web(VividWebOptions o) {
    const char *entry = o.entry ? o.entry : "index.html";
    while (*entry == '/') ++entry;
    if (o.url ? !loadable(o.url) : o.folder ? !*o.folder || !clean(entry) : !o.html) return NULL;
    VividWeb *w = calloc(1, sizeof(*w));
    if (!w) return NULL;
    w->options = o;
    bool ok = swap(&w->folder, o.folder) && swap(&w->script, o.script);
    if (o.url) ok = ok && swap(&w->url, o.url);
    else if (o.folder) {
        const size_t n = strlen(entry) + sizeof("vivid://localhost/");
        ok = ok && (w->url = malloc(n)) != NULL;
        if (ok) snprintf(w->url, n, "vivid://localhost/%s", entry);
    } else ok = ok && swap(&w->html, o.html);
    if (!ok) { clear(w); return NULL; }
    w->options.url = w->options.html = w->options.folder = w->options.entry = w->options.script = NULL;
    return w;
}

static void detach(VividWeb *w) {
    if (!w->ui) return;
    for (VividWeb **p = &w->ui->webs; *p; p = &(*p)->next) if (*p == w) { *p = w->next; break; }
    w->next = NULL;
    w->ui = NULL;
}

static void shut(VividWeb *w) {
    if (host(w)) host(w)->close(w);
    w->native = NULL;
    w->loading = w->back = w->forward = false;
}

void vivid_web_free(VividWeb *w) {
    if (!w) return;
    shut(w);
    detach(w);
    clear(w);
}

void vv_webs_close(Vivid *ui) {
    while (ui->webs) { VividWeb *w = ui->webs; shut(w); detach(w); }
}

bool vivid_web_available(const Vivid *ui) { return ui && ui->hub->host->web; }

void vivid_web_show(Vivid *ui, VividWeb *w, VividKey key, float radius) {
    if (!ui || !w || !key) return;
    if (w->ui != ui) {
        if (w->ui && w->ui->hub != ui->hub) shut(w);
        detach(w);
        w->ui = ui;
        w->next = ui->webs;
        ui->webs = w;
    }
    w->key = key;
    w->radius = radius;
    w->seen = ui->frame;
}

void vv_web_origin(const char *url, char out[VV_WEB_ORIGIN]) {
    const char *mark = url ? strstr(url, "://") : NULL;
    *out = 0;
    if (!mark || !(starts(url, "http://") || starts(url, "https://") || starts(url, "vivid://") ||
            starts(url, "file://"))) return;
    const size_t scheme = (size_t)(mark - url) + 3;
    const char *server = url + scheme, *end = server + strcspn(server, "/?#\\");
    for (const char *p = server; p < end; ++p) if (*p == '@') server = p + 1;
    if (scheme + (size_t)(end - server) >= VV_WEB_ORIGIN) return;
    snprintf(out, VV_WEB_ORIGIN, "%.*s%.*s", (int)scheme, url, (int)(end - server), server);
    for (char *p = out; *p; ++p) if (*p >= 'A' && *p <= 'Z') *p += 32;
}

static void note(VividWeb *w, VividWebNews what, const char *text, const char *origin) {
    const size_t n = text ? strlen(text) : 0;
    if (what == VV_WEB_STARTED) w->loading = true;
    if (what == VV_WEB_FINISHED || what == VV_WEB_FAILED) w->loading = false;
    /* A page that never stops talking loses messages and not the application's memory. */
    if (!w->ui || n > 32u << 20 ||
            (what == VV_WEB_MESSAGE && (w->news_count >= VV_WEB_NEWS || w->news_bytes + n > 64u << 20)))
        return;
    VvNews *item = malloc(sizeof(*item) + n + 1);
    if (!item) return;
    *item = (VvNews){.what = what, .loads = w->loads, .bytes = n};
    memcpy(item->text, text ? text : "", n + 1);
    vv_web_origin(origin, item->origin);
    if (w->newest) w->newest->next = item;
    else w->news = item;
    w->newest = item;
    w->news_count++;
    w->news_bytes += n;
    vivid_wake(w->ui);
}

void vv_web_news(VividWeb *w, VividWebNews what, const char *text) { note(w, what, text, NULL); }

void vv_web_message(VividWeb *w, const char *origin, const char *text) {
    note(w, VV_WEB_MESSAGE, text, origin);
}

static void apply(VividWeb *w, const VvNews *n) {
    if (n->what == VV_WEB_TITLE) swap(&w->title, n->text);
    if (n->what == VV_WEB_URL && n->bytes) {
        swap(&w->shown, n->text);
        if (n->loads == w->loads && swap(&w->url, n->text)) { free(w->html); w->html = NULL; }
    }
    memcpy(w->origin, n->origin, sizeof(w->origin));
}

/* A handler may free the page, so nothing is kept across a call. */
void vv_webs_poll(Vivid *ui) {
    for (unsigned guard = 0; guard < VV_WEB_NEWS; ++guard) {
        VividWeb *w = ui->webs;
        while (w && !w->news) w = w->next;
        if (!w) return;
        VvNews *n = w->news;
        w->news = n->next;
        if (!w->news) w->newest = NULL;
        w->news_count--;
        w->news_bytes -= n->bytes;
        ui->dirty = true;
        apply(w, n);
        vv_app_event(ui, (VividEvent){.kind = VV_WEB, .action = w->options.action, .index = n->what,
            .text = n->text, .data = w});
        free(n);
    }
}

static bool go(VividWeb *w) {
    w->broken = false;
    w->loads++;
    swap(&w->shown, NULL);
    if (host(w)) host(w)->load(w);
    if (w->ui) w->ui->dirty = true;
    return true;
}

bool vivid_web_load(VividWeb *w, const char *url) {
    if (!w || !loadable(url) || !swap(&w->url, url)) return false;
    free(w->html);
    w->html = NULL;
    return go(w);
}

bool vivid_web_html(VividWeb *w, const char *html) {
    if (!w || !html || !swap(&w->html, html)) return false;
    free(w->url);
    w->url = NULL;
    return go(w);
}

bool vivid_web_run(VividWeb *w, const char *script) {
    if (!host(w) || !script) return false;
    host(w)->run(w, script);
    return true;
}

static bool step(VividWeb *w, VvWebStep s) {
    if (!host(w)) return false;
    host(w)->step(w, s);
    return true;
}

bool vivid_web_back(VividWeb *w) { return w && w->back && step(w, VV_WEB_GO_BACK); }
bool vivid_web_forward(VividWeb *w) { return w && w->forward && step(w, VV_WEB_GO_FORWARD); }
bool vivid_web_reload(VividWeb *w) { return step(w, VV_WEB_RELOAD); }
bool vivid_web_stop(VividWeb *w) { return step(w, VV_WEB_HALT); }

VividWebStatus vivid_web_status(const VividWeb *w) {
    if (!w) return (VividWebStatus){0};
    return (VividWebStatus){.url = w->shown ? w->shown : w->url, .title = w->title, .origin = w->origin,
        .open = w->native != NULL, .loading = w->loading, .back = w->back, .forward = w->forward};
}
