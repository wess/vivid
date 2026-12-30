#include "update.h"

#include <stdarg.h>
#include <vivid/system.h>
#include <vivid/task.h>

static char *join(const char *a, const char *b, const char *c) {
    const size_t n = strlen(a) + strlen(b) + strlen(c) + 1;
    char *out = malloc(n);
    if (out) snprintf(out, n, "%s%s%s", a, b, c);
    return out;
}

static char *slug(const char *app) {
    char *out = join(app, "-", "updater");
    for (char *s = out; s && *s; ++s) {
        if (*s >= 'A' && *s <= 'Z') *s = (char)(*s + 32);
        else if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9'))) *s = '-';
    }
    return out;
}

static bool repository(const char *s) {
    unsigned slashes = 0;
    for (const char *p = s; *p; ++p) {
        const bool plain = (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
            (*p >= '0' && *p <= '9') || strchr("-_.", *p);
        if (*p == '/') slashes++;
        else if (!plain) return false;
    }
    return slashes == 1 && *s != '/' && s[strlen(s) - 1] != '/' && !strstr(s, "..");
}

/* No control characters, since it goes into a header or a title bar. */
static bool line(const char *s) {
    enum { LONGEST = 256 };
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)s; p && *p; ++p, ++n)
        if (*p < 32 || *p == 127 || (*p == 0xc2 && p[1] >= 0x80 && p[1] < 0xa0)) return false;
    return n <= LONGEST;
}

VividUpdater *vivid_updater(const VividUpdaterOptions *o) {
    if (!o || !o->app || !o->version || (!o->url && !(o->github && repository(o->github)))) return NULL;
    if (!line(o->agent) || !line(o->title)) return NULL;
    VividUpdater *u = calloc(1, sizeof(*u));
    if (!u) return NULL;
    u->app = vv_strdup(o->app);
    u->version = vv_strdup(o->version);
    u->url = o->url ? vv_strdup(o->url) : join("https://api.github.com/repos/",
        o->github, "/releases/latest");
    u->requirement = o->requirement && *o->requirement ? vv_strdup(o->requirement) : NULL;
    u->agent = o->agent && *o->agent ? vv_strdup(o->agent) : slug(o->app);
    u->title = vv_strdup(o->title && *o->title ? o->title : "Software update");
    u->checksum = o->checksum;
    u->stay = o->stay;
    u->signing = o->public_key != NULL;
    vv_lock_open(&u->lock);
    /* An application that asks for signatures must not run without them because of a typing error. */
    if (u->signing && !vv_unhex(o->public_key, u->key, sizeof(u->key))) {
        vivid_updater_free(u);
        return NULL;
    }
    if (u->app && u->version && u->url && u->agent && u->title &&
            !(o->requirement && *o->requirement && !u->requirement)) return u;
    vivid_updater_free(u);
    return NULL;
}

void vivid_updater_free(VividUpdater *u) {
    if (!u) return;
    atomic_store(&u->cancel, true);
    if (u->started) vv_join(u->thread);
    vivid_sender_free(u->sender);
    vv_lock_close(&u->lock);
    vv_release_free(&u->release);
    free(u->app); free(u->version); free(u->url); free(u->requirement); free(u->agent); free(u->title);
    free(u);
}

const char *vivid_update_app(const VividUpdater *u) { return u ? u->app : ""; }
const char *vivid_update_version(const VividUpdater *u) { return u ? u->version : ""; }

void vv_update_stage(VividUpdater *u, VividUpdateStage stage) {
    vv_lock(&u->lock);
    u->status.stage = stage;
    vv_unlock(&u->lock);
    vivid_send(u->sender, u->action, NULL, NULL);
}

bool vv_update_fail(VividUpdater *u, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    vv_lock(&u->lock);
    vsnprintf(u->status.error, sizeof(u->status.error), format, arguments);
    vv_unlock(&u->lock);
    va_end(arguments);
    return false;
}

typedef struct {
    VividUpdateStage stage;
    VvRelease release;
    bool installable;
    char error[256];
} Answer;

static bool standing(VividUpdateStage s) { return s == VV_UPDATE_READY || s == VV_UPDATE_FAILED; }

static Answer ask(const VividUpdater *u) {
    Answer a = {.stage = VV_UPDATE_UNREACHABLE, .error = "The server could not be reached"};
    size_t bytes = 0;
    char *text = vv_fetch_text(u->url, u->agent, &bytes, &u->cancel);
    const bool ok = text && vv_release_read(text, bytes, &a.release, a.error);
    free(text);
    if (!ok) return a;
    const VvInstalled here = vv_installed();
    /* A release appears before its files do. */
    const bool ready = here.kind == VV_PLACE_OTHER ? a.release.count > 0 :
        vv_release_asset(&a.release, here.kind) != NULL;
    a.installable = ready && here.kind != VV_PLACE_OTHER && (here.kind != VV_PLACE_BUNDLE || u->requirement);
    a.stage = !vivid_newer(a.release.version, u->version) ? VV_UPDATE_CURRENT :
        ready ? VV_UPDATE_READY : VV_UPDATE_PENDING;
    return a;
}

/* Called with the lock held. */
static bool settle(VividUpdater *u, Answer *a) {
    VividUpdateStatus *s = &u->status;
    const bool beside = standing(s->stage);
    const bool same = !strcmp(a->release.version, s->version);
    if (atomic_load(&u->cancel) ||
            (beside && (a->stage == VV_UPDATE_UNREACHABLE || a->stage == VV_UPDATE_PENDING))) return false;
    if (a->stage == VV_UPDATE_UNREACHABLE) snprintf(s->error, sizeof(s->error), "%s", a->error);
    else {
        const VvRelease old = u->release;
        u->release = a->release;
        a->release = old;
        memcpy(s->version, u->release.version, sizeof(s->version));
        memcpy(s->page, u->release.page, sizeof(s->page));
        s->installable = a->installable;
    }
    if (beside && same && a->stage == VV_UPDATE_READY) return false;
    s->stage = a->stage;
    if (beside) *s->error = 0;
    if (a->stage != VV_UPDATE_READY) return true;
    const bool told = !s->asked && !strcmp(u->told, s->version);
    memcpy(u->told, s->version, sizeof(u->told));
    return !told;
}

static void check(VividUpdater *u) {
    Answer a = ask(u);
    vv_lock(&u->lock);
    if (settle(u, &a)) vivid_send(u->sender, u->action, NULL, NULL);
    atomic_store(&u->running, false);
    vv_unlock(&u->lock);
    vv_release_free(&a.release);
}

static void install(VividUpdater *u) {
    const VvInstalled here = vv_installed();
    bool ok = false;
    if (here.kind == VV_PLACE_BUNDLE) ok = vv_install_bundle(u, here.path);
    else if (here.kind == VV_PLACE_APPIMAGE) ok = vv_install_appimage(u, here.path);
    else vv_update_fail(u, "This install can't be updated in place");
    vv_lock(&u->lock);
    u->status.stage = ok ? VV_UPDATE_INSTALLED : VV_UPDATE_FAILED;
    atomic_store(&u->running, false);
    vivid_send(u->sender, u->action, NULL, NULL);
    vv_unlock(&u->lock);
}

static VV_THREAD work(void *data) {
    VividUpdater *u = data;
    if (u->installing) install(u);
    else check(u);
    return VV_THREAD_END;
}

static bool begin(Vivid *ui, VividUpdater *u, unsigned action, bool installing, bool asked) {
    if (!ui || !u || atomic_load(&u->running)) return false;
    if (u->started) vv_join(u->thread);
    u->started = false;
    vivid_sender_free(u->sender);
    u->sender = vivid_sender(ui);
    u->action = action;
    u->installing = installing;
    vv_lock(&u->lock);
    const bool beside = !installing && !asked && standing(u->status.stage);
    u->status.asked = asked;
    if (!beside) {
        u->status.stage = installing ? VV_UPDATE_DOWNLOADING : VV_UPDATE_CHECKING;
        u->status.done = u->status.total = 0;
        *u->status.error = 0;
    }
    vv_unlock(&u->lock);
    atomic_store(&u->running, true);
    u->started = vv_thread(&u->thread, work, u);
    if (u->started) return true;
    atomic_store(&u->running, false);
    if (beside) return false;
    vv_update_fail(u, "No thread could start");
    vv_update_stage(u, installing ? VV_UPDATE_FAILED : VV_UPDATE_UNREACHABLE);
    return false;
}

static bool adopt(Vivid *ui, VividUpdater *u, unsigned action) {
    vv_lock(&u->lock);
    const bool ok = ui && !u->installing && atomic_load(&u->running) && !u->status.asked;
    if (ok) {
        vivid_sender_free(u->sender);
        u->sender = vivid_sender(ui);
        u->action = action;
        u->status.asked = true;
        u->status.stage = VV_UPDATE_CHECKING;
        *u->status.error = 0;
    }
    vv_unlock(&u->lock);
    return ok;
}

bool vivid_update_check(Vivid *ui, VividUpdater *u, unsigned action, bool asked) {
    const VividUpdateStage stage = vivid_update_status(u).stage;
    if (!u || (stage >= VV_UPDATE_DOWNLOADING && stage <= VV_UPDATE_INSTALLED)) return false;
    return (asked && adopt(ui, u, action)) || begin(ui, u, action, false, asked);
}

bool vivid_update_install(Vivid *ui, VividUpdater *u, unsigned action) {
    if (!ui || !u) return false;
    vv_lock(&u->lock);
    const bool offered = u->status.installable && standing(u->status.stage) &&
        !strcmp(u->status.version, u->release.version);
    /* A check by the timer must not swap the release that the user just took. */
    const bool checking = offered && atomic_load(&u->running);
    if (checking) atomic_store(&u->cancel, true);
    vv_unlock(&u->lock);
    if (!offered) return false;
    if (checking) {
        vv_join(u->thread);
        u->started = false;
        atomic_store(&u->cancel, false);
    }
    return begin(ui, u, action, true, true);
}

void vivid_update_start(Vivid *ui, VividUpdater *u, unsigned action, double every) {
    if (!ui || !u) return;
    u->timer = action;
    vivid_timer(ui, action, every > 0 ? every : 3600, true);
    vivid_update_check(ui, u, action, false);
}

VividUpdateStatus vivid_update_status(VividUpdater *u) {
    VividUpdateStatus s = {0};
    if (!u) return s;
    vv_lock(&u->lock);
    s = u->status;
    vv_unlock(&u->lock);
    return s;
}

bool vivid_update_present(Vivid *ui, VividUpdater *u, VividUpdateStatus s) {
    if (!ui || !u || (unsigned)s.stage > VV_UPDATE_FAILED || atomic_load(&u->running)) return false;
    s.version[sizeof(s.version) - 1] = s.page[sizeof(s.page) - 1] = s.error[sizeof(s.error) - 1] = 0;
    vv_lock(&u->lock);
    u->status = s;
    vv_unlock(&u->lock);
    u->installing = false;
    vivid_wake(ui);
    if (u->window && u->window != ui) vivid_wake(u->window);
    return true;
}

bool vivid_update_busy(VividUpdater *u) { return u && u->installing && atomic_load(&u->running); }

bool vivid_update_restart(Vivid *ui, VividUpdater *u) {
    if (vivid_update_status(u).stage != VV_UPDATE_INSTALLED) return false;
    const VvInstalled here = vv_installed();
    return vivid_restart(ui, here.kind == VV_PLACE_APPIMAGE ? here.path : NULL);
}

bool vivid_update_event(VividUpdater *u, VividEvent e) {
    if (!u) return false;
    if (e.kind == VV_TIMER && e.action == u->timer) {
        vivid_update_check(e.ui, u, e.action, false);
        return true;
    }
    if (e.kind != VV_MESSAGE || !u->sender || e.action != u->action) return false;
    if (u->window && u->window != e.ui) vivid_wake(u->window);
    if (!u->stay && u->installing && vivid_update_status(u).stage == VV_UPDATE_INSTALLED)
        vivid_update_restart(e.ui, u);
    return true;
}
