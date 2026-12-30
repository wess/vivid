#include "../internal.h"

static const VvHost *host(const Vivid *ui, void **data) {
    *data = ui->hub->host_data;
    return ui->hub->host;
}

#define HOST(ui, member) \
    void *data; \
    if (!(ui)) return 0; \
    const VvHost *h = host((ui), &data); \
    if (!h->member) return 0

static bool safe(const char *url) {
    static const char *const kinds[] = {"https://", "http://", "mailto:"};
    bool known = false;
    for (unsigned i = 0; i < sizeof(kinds) / sizeof(*kinds); ++i) {
        size_t n = 0;
        while (kinds[i][n] && ((unsigned char)url[n] | (url[n] >= 'A' && url[n] <= 'Z' ? 32 : 0)) ==
                (unsigned char)kinds[i][n])
            n++;
        known |= !kinds[i][n] && url[n];
    }
    if (!known || strlen(url) > 8192) return false;
    for (const unsigned char *p = (const unsigned char *)url; *p; ++p)
        if (*p <= ' ' || *p == 127 || *p == '"' || *p == '<' || *p == '>' || *p == '`') return false;
    return true;
}

bool vivid_open_url(Vivid *ui, const char *url) {
    HOST(ui, open);
    return url && safe(url) && h->open(data, url, 0);
}

bool vivid_open_path(Vivid *ui, const char *path) {
    HOST(ui, open);
    return path && *path && h->open(data, path, 1);
}

bool vivid_reveal_path(Vivid *ui, const char *path) {
    HOST(ui, open);
    return path && *path && h->open(data, path, 2);
}

static bool scheme_ok(const char *s) {
    const size_t n = strlen(s);
    if (!n || n > 64 || !((*s | 32) >= 'a' && (*s | 32) <= 'z')) return false;
    for (; *s; ++s)
        if (!((*s | 32) >= 'a' && (*s | 32) <= 'z') && !(*s >= '0' && *s <= '9') && *s != '+' &&
                *s != '-' && *s != '.') return false;
    return true;
}

bool vivid_url_scheme(Vivid *ui, const char *scheme, unsigned action) {
    HOST(ui, url_scheme);
    return scheme && scheme_ok(scheme) && h->url_scheme(data, ui, scheme, action);
}

bool vivid_pick(Vivid *ui, VividPicker picker, unsigned action) {
    HOST(ui, pick);
    if (!picker.target) return h->pick(data, ui, &picker, action);
    const unsigned at = ui->asked.next++ % VV_ASKED;
    ui->asked.all[at] = (VvAsked){picker.target, action};
    return h->pick(data, ui, &picker, VV_TICKET + at);
}

bool vivid_prompt(Vivid *ui, VividPrompt prompt, unsigned action) {
    HOST(ui, prompt);
    return prompt.title && h->prompt(data, ui, &prompt, action);
}

bool vivid_menus(Vivid *ui, const VividMenuItem *menus, size_t count) {
    HOST(ui, menus);
    return (menus || !count) && h->menus(data, ui, menus, count);
}

void vivid_menu_check(Vivid *ui, VividMenuCheck check) { if (ui) ui->hub->menu_check = check; }
bool vv_menu_enabled(Vivid *ui, unsigned action, bool disabled) {
    return ui && action && ui->hub->menu_check ? ui->hub->menu_check(ui, ui->state, action) : !disabled;
}

bool vivid_dock_menu(Vivid *ui, const VividMenuItem *items, size_t count) {
    HOST(ui, dock_menu);
    return (items || !count) && h->dock_menu(data, ui, items, count);
}

bool vivid_recent(Vivid *ui, const char *path) { HOST(ui, recent); return path && h->recent(data, path); }
bool vivid_tray(Vivid *ui, const VividTray *tray) { HOST(ui, tray); return h->tray(data, ui, tray); }
bool vivid_dock(Vivid *ui, bool visible) { HOST(ui, dock); return h->dock(data, visible); }

bool vivid_secret_set(Vivid *ui, const char *service, const char *account, const void *secret, size_t n) {
    HOST(ui, secret_set);
    return service && account && (secret || !n) && h->secret_set(data, service, account, secret, n);
}

void *vivid_secret(Vivid *ui, const char *service, const char *account, size_t *n) {
    HOST(ui, secret);
    size_t bytes = 0;
    void *found = service && account ? h->secret(data, service, account, &bytes) : NULL;
    if (n) *n = found ? bytes : 0;
    return found;
}

bool vivid_secret_delete(Vivid *ui, const char *service, const char *account) {
    HOST(ui, secret_delete);
    return service && account && h->secret_delete(data, service, account);
}

void vivid_secret_free(void *secret, size_t bytes) {
    if (secret) vivid_erase(secret, bytes);
    free(secret);
}

void vivid_erase(void *data, size_t bytes) {
    volatile unsigned char *p = data;
    while (p && bytes--) *p++ = 0;
}

const char *vivid_app_path(Vivid *ui) { HOST(ui, app_path); return vv_keep(ui, h->app_path(data)); }

const char *vivid_helper_path(Vivid *ui, const char *name) {
    if (!ui || !name || !*name || *name == '.' || strpbrk(name, "/\\:")) return NULL;
    const VvHost *h = ui->hub->host;
    return h->helper ? vv_keep(ui, h->helper(ui->hub->host_data, name)) : NULL;
}

bool vivid_gpu(const Vivid *ui, VividGpu *gpu) {
    if (gpu) *gpu = (VividGpu){0};
    return ui && gpu && ui->hub->host->gpu && ui->hub->host->gpu(ui->hub->host_data, gpu);
}
