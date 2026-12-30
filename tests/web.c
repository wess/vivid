#include "temp.h"
#if defined(_WIN32)
#define mkdir(path, mode) _mkdir(path)
/* Links need a right that few accounts have. Without one the path is just missing. */
static bool linked(const char *target, const char *path) {
    CreateSymbolicLinkA(path, target, 2);
    return true;
}
#else
static bool linked(const char *target, const char *path) { return !symlink(target, path); }
#endif
#include "check.h"
#include <vivid/layout.h>
#include "../src/internal.h"
#include "../src/web/web.h"

typedef struct { unsigned opened, closed, placed, hidden, loaded, ran, steps;
    VvWebPlace place; bool refuse; } Fake;
static Fake fake;
static VividWeb *web;
static bool shown = true, menu, scrim, toast, free_in_handler;
static char heard[4096], origin[300];

static bool open_page(void *host, VividWeb *w) {
    (void)host;
    if (fake.refuse) return false;
    fake.opened++;
    w->native = &fake;
    return true;
}

static void close_page(VividWeb *w) { fake.closed++; w->native = NULL; }
static void place(void *host, Vivid *ui, VividWeb *w, const VvWebPlace *p) {
    (void)host; (void)ui; (void)w;
    if (p) { fake.placed++; fake.place = *p; } else fake.hidden++;
}

static void load(VividWeb *w) { (void)w; fake.loaded++; }
static void run(VividWeb *w, const char *script) { (void)w; (void)script; fake.ran++; }
static void step(VividWeb *w, VvWebStep s) { (void)w; fake.steps |= 1u << s; }
static const VvWebHost pages = {open_page, close_page, place, load, run, step};
static VvHost host;

static void view(Vivid *ui, const void *state) {
    (void)state;
    Column(.width = 400, .height = 300) {
        Scroll(.key = "scroll", .height = 200, .width = 400)
            VV_NODE(ui, parent, .key = "page", .width = 300, .height = 260, .rigid = true);
        if (shown) vivid_web_show(ui, web, vivid_key("page"), 6);
    }
    if (menu)
        VV_NODE(ui, VV_ROOT, .key = "menu", .layer = 3, .anchor = VV_AT_POINT, .x = 100, .y = 50, .width = 80,
            .height = 60, .fill = VV_COLOR(0xffffff));
    if (scrim)
        VV_NODE(ui, VV_ROOT, .layer = 4, .anchor = VV_AT_POINT, .width = 400, .height = 300,
            .fill = ((VividColor){0, 0, 0, 0.5f}));
    if (toast) VV_NODE(ui, VV_ROOT, .layer = 5, .anchor = VV_AT_POINT, .width = 400, .height = 300);
}

static bool update(void *state, VividEvent e) {
    (void)state;
    if (e.kind != VV_WEB) return false;
    const size_t n = strlen(heard);
    snprintf(heard + n, sizeof(heard) - n, "%d:%s;", (int)e.index, e.text);
    CHECK(e.action == 9 && e.data == web);
    if (e.index == VV_WEB_MESSAGE) snprintf(origin, sizeof(origin), "%s", vivid_web_status(web).origin);
    if (free_in_handler) { vivid_web_free(web); web = NULL; }
    return false;
}

static void frame(Vivid *ui) { CHECK(vivid_frame(ui, 400, 300, 1, 0)); }

static float area(const VvWebPlace *p) {
    float sum = 0;
    for (unsigned i = 0; i < p->count; ++i) sum += p->parts[i].w * p->parts[i].h;
    return sum;
}

static void options(void) {
    static const char *const bad[] = {"javascript:alert(1)", "ftp://x", "", "https://a b", "data:text/html,x",
        "mailto:a@example.com", "vivid://other/x"};
    for (unsigned i = 0; i < sizeof(bad) / sizeof(*bad); ++i)
        CHECK(!vivid_web((VividWebOptions){.url = bad[i]}));
    CHECK(!vivid_web((VividWebOptions){0}) && !vivid_web((VividWebOptions){.folder = ""}));
    VividWeb *w = vivid_web((VividWebOptions){.folder = "/tmp", .entry = "/a.html", .script = "x()"});
    CHECK(w && !strcmp(vivid_web_status(w).url, "vivid://localhost/a.html"));
    CHECK(vv_web_allowed(w, "vivid://localhost/b") && vv_web_allowed(w, "https://a") &&
        !vv_web_allowed(w, "file:///etc/hosts") && !vv_web_allowed(w, "mailto:x") &&
        !vv_web_allowed(w, "vivid://other/"));
    char *script = vv_web_script(w, "send");
    CHECK(script && strstr(script, "send(String(m))") && strstr(script, "\nx()"));
    free(script);
    vivid_web_free(w);
    w = vivid_web((VividWebOptions){.url = "FILE:///a/b.html"});
    CHECK(w && vv_web_allowed(w, "file:///a/c.html"));
    vivid_web_free(w);
}

static void put(const char *folder, const char *name, const char *text) {
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", folder, name);
    FILE *file = fopen(path, "wb");
    if (file) { fputs(text, file); fclose(file); }
}

static void files(void) {
    char base[230], folder[256], other[256], link[300];
    if (!temp_folder(base, sizeof(base))) { CHECK(!"temporary folder"); return; }
    snprintf(folder, sizeof(folder), "%s/site", base);
    snprintf(other, sizeof(other), "%s/site2", base);
    CHECK(!mkdir(folder, 0700) && !mkdir(other, 0700));
    put(folder, "index.html", "home");
    put(folder, "a b.css", "blue");
    put(folder, ".env", "key");
    put(other, "x.txt", "other");
    snprintf(link, sizeof(link), "%s/out.txt", folder);
    char target[300];
    snprintf(target, sizeof(target), "%s/x.txt", other);
    CHECK(linked(target, link));
    VividWeb *w = vivid_web((VividWebOptions){.folder = folder});
    size_t n = 0;
    const char *type = NULL;
    uint8_t *data = vv_web_file(w, "/index.html?v=1#top", &n, &type);
    CHECK(data && n == 4 && !memcmp(data, "home", 4) && !strcmp(type, "text/html"));
    free(data);
    data = vv_web_file(w, "/a%20b.css", &n, &type);
    CHECK(data && n == 4 && !strcmp(type, "text/css"));
    free(data);
    static const char *const refused[] = {"/", "/.env", "/out.txt", "/../site2/x.txt", "/%2e%2e/site2/x.txt",
        "/..%2fsite2/x.txt", "/a//b", "/%00", "/%", "/%4", "/none", "/a\\b", "//etc/hosts",
        "/index.html/", "/%2findex.html"};
    for (unsigned i = 0; i < sizeof(refused) / sizeof(*refused); ++i) {
        data = vv_web_file(w, refused[i], &n, &type);
        CHECK(!data);
        free(data);
    }
    char longest[4096];
    memset(longest, 'a', sizeof(longest) - 1);
    longest[0] = '/';
    longest[sizeof(longest) - 1] = 0;
    CHECK(!vv_web_file(w, longest, &n, &type));
    vivid_web_free(w);
    unlink(link);
    const char *const names[] = {"site/index.html", "site/a b.css", "site/.env", "site2/x.txt"};
    char path[300];
    for (unsigned i = 0; i < 4; ++i) { snprintf(path, sizeof(path), "%s/%s", base, names[i]); unlink(path); }
    CHECK(!rmdir(folder) && !rmdir(other) && !rmdir(base));
}

static void origins(void) {
    static const char *const all[][2] = {
        {"https://example.com/a?b#c", "https://example.com"}, {"HTTPS://Example.com:8443/",
            "https://example.com:8443"}, {"https://bank.example@evil.example/", "https://evil.example"},
            {"https://a:b@c@evil.example", "https://evil.example"}, {"https://evil.example\\@bank.example/",
            "https://evil.example"}, {"https://evil.example?@bank.example", "https://evil.example"},
            {"vivid://localhost/index.html", "vivid://localhost"}, {"file:///a/b.html", "file://"},
            {"about:blank", ""}, {"data:text/html,https://bank.example", ""},
            {"blob:https://bank.example/1", ""}, {"", ""}};
    char out[VV_WEB_ORIGIN], longest[1000] = "https://";
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        vv_web_origin(all[i][0], out);
        CHECK(!strcmp(out, all[i][1]));
    }
    memset(longest + 8, 'a', sizeof(longest) - 9);
    vv_web_origin(longest, out);
    CHECK(!*out);
    vv_web_origin(NULL, out);
    CHECK(!*out);
}

static void senders(Vivid *ui) {
    heard[0] = 0;
    vv_web_message(web, "https://evil.example/x", "pay");
    vv_web_news(web, VV_WEB_URL, "https://bank.example/");
    CHECK(vivid_web_load(web, "https://mine.example/start"));
    vivid_poll(ui, 0);
    CHECK(!strcmp(heard, "5:pay;3:https://bank.example/;") && !strcmp(origin, "https://evil.example"));
    CHECK(!strcmp(vivid_web_status(web).url, "https://bank.example/") &&
        !strcmp(web->url, "https://mine.example/start"));
    vv_web_news(web, VV_WEB_URL, "https://late.example/");
    CHECK(vivid_web_html(web, "<p>Mine") && !vivid_web_status(web).url);
    vivid_poll(ui, 0);
    CHECK(web->html && !strcmp(vivid_web_status(web).url, "https://late.example/"));
    vv_web_news(web, VV_WEB_URL, "https://next.example/");
    CHECK(web->html);
    vivid_poll(ui, 0);
    CHECK(!web->html && !strcmp(web->url, "https://next.example/") && !*vivid_web_status(web).origin);
    heard[0] = 0;
}

static void cuts(void) {
    VividRect parts[VV_WEB_PARTS];
    const VividRect all = {0, 0, 100, 100}, middle = {40, 40, 20, 20},
        holes[] = {{10, 10, 30, 30}, {20, 20, 40, 40}};
    CHECK(vv_web_cut(all, NULL, 0, parts) == 1 && vv_web_cut(all, &all, 1, parts) == 0);
    CHECK(vv_web_cut(all, &middle, 1, parts) == 4);
    VvWebPlace p = {.count = vv_web_cut(all, holes, 2, parts)};
    memcpy(p.parts, parts, p.count * sizeof(*parts));
    NEAR(area(&p), 10000 - 900 - 1600 + 400);
    VividRect many[24];
    for (int i = 0; i < 24; ++i)
        many[i] = (VividRect){(float)(i % 6) * 16 + 2, (float)(i / 6) * 24 + 2, 8, 8};
    CHECK(vv_web_cut(all, many, 24, parts) <= VV_WEB_PARTS);
}

int main(void) {
    options();
    files();
    origins();
    cuts();
    web = vivid_web((VividWebOptions){.html = "<p>Hi", .action = 9});
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, NULL);
    CHECK(!vivid_web_available(ui) && !vivid_web_run(web, "x"));
    frame(ui);
    host = *ui->hub->host;
    host.web = &pages;
    ui->hub->host = &host;

    CHECK(vivid_web_available(ui));
    frame(ui);
    CHECK(fake.opened == 1 && fake.place.count == 1 && vivid_web_status(web).open);
    NEAR(fake.place.rect.h, 260);
    NEAR(fake.place.visible.h, 200);
    CHECK(fake.place.radius == 6);
    menu = true;
    frame(ui);
    NEAR(area(&fake.place), 300 * 200 - 80 * 60);
    toast = true;
    frame(ui);
    NEAR(area(&fake.place), 300 * 200 - 80 * 60);
    const unsigned hidden = fake.hidden;
    scrim = true;
    frame(ui);
    CHECK(fake.hidden == hidden + 1);
    menu = scrim = toast = shown = false;
    frame(ui);
    CHECK(fake.hidden == hidden + 2 && fake.opened == 1 && fake.closed == 0);
    shown = true;
    frame(ui);
    CHECK(fake.opened == 1);

    CHECK(vivid_web_run(web, "x") && fake.ran == 1 && !vivid_web_back(web) && vivid_web_reload(web) &&
        fake.steps == 1u << VV_WEB_RELOAD);
    CHECK(!vivid_web_load(web, "javascript:x") && vivid_web_load(web, "https://example.com/") &&
        fake.loaded == 1);
    vv_web_news(web, VV_WEB_STARTED, "u");
    vv_web_news(web, VV_WEB_TITLE, "Title");
    CHECK(!heard[0] && vivid_web_status(web).loading);
    vivid_poll(ui, 0);
    CHECK(!strcmp(heard, "0:u;4:Title;") && !strcmp(vivid_web_status(web).title, "Title") &&
        vivid_changed(ui));
    senders(ui);
    for (int i = 0; i < 5000; ++i) vv_web_message(web, "https://a", "flood");
    CHECK(web->news_count <= VV_WEB_NEWS);
    vv_web_news(web, VV_WEB_FINISHED, NULL);
    CHECK(!vivid_web_status(web).loading && web->newest->what == VV_WEB_FINISHED);
    free_in_handler = true;
    vivid_poll(ui, 0);
    CHECK(!web && fake.closed == 1 && !ui->webs);
    free_in_handler = false;
    frame(ui);

    heard[0] = 0;
    fake.refuse = true;
    web = vivid_web((VividWebOptions){.html = "", .action = 9});
    frame(ui);
    frame(ui);
    vivid_poll(ui, 0);
    CHECK(!strncmp(heard, "2:", 2) && !strchr(heard + 2, ':'));
    fake.refuse = false;
    CHECK(vivid_web_html(web, "again"));
    frame(ui);
    CHECK(fake.opened == 2);
    vivid_destroy(ui);
    CHECK(fake.closed == 2 && !vivid_web_status(web).open);
    vivid_web_free(web);
    vivid_web_free(NULL);
    return REPORT("Web");
}
