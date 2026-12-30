#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#else
#define _DEFAULT_SOURCE
#endif
#include "check.h"
#include "../src/update/update.h"
#include <vivid/kit/update.h>
#if defined(__APPLE__)
#include <sys/file.h>
#endif

static bool text(char out[65], const char *want) { return !strcmp(out, want); }

static void digests(void) {
    char out[65], again[65];
    VvDigest d;
    vv_digest_open(&d);
    vv_digest_text(&d, out);
    CHECK(text(out, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    vv_digest_open(&d);
    vv_digest_add(&d, "abc", 3);
    vv_digest_text(&d, out);
    CHECK(text(out, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    vv_digest_open(&d);
    vv_digest_add(&d, "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56);
    vv_digest_text(&d, out);
    CHECK(text(out, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
    static uint8_t many[1000000];
    memset(many, 'a', sizeof(many));
    vv_digest_open(&d);
    vv_digest_add(&d, many, sizeof(many));
    vv_digest_text(&d, out);
    CHECK(text(out, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
    for (size_t step = 1; step < 200; step += 7) {
        vv_digest_open(&d);
        for (size_t at = 0; at < 5000; at += step)
            vv_digest_add(&d, many, at + step > 5000 ? 5000 - at : step);
        vv_digest_text(&d, step == 1 ? out : again);
        CHECK(step == 1 || !strcmp(out, again));
    }

    const char *a = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
    const char *b = "BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD";
    char listing[512];
    snprintf(listing, sizeof(listing), "%s  one.dmg\r\n%s *./two.zip\n\n", a, b);
    CHECK(vv_digest_find(listing, "one.dmg", out) && text(out, a));
    CHECK(vv_digest_find(listing, "two.zip", out) && out[0] == 'b' && out[1] == 'a');
    CHECK(!vv_digest_find(listing, "one.dm", out) && !vv_digest_find(listing, "three", out) &&
        !vv_digest_find("", "x", out));
    CHECK(vv_digest_find(a, "anything", out));
    snprintf(listing, sizeof(listing), "%s  other.dmg\n", a);
    CHECK(!vv_digest_find(listing, "one.dmg", out));
    snprintf(listing, sizeof(listing), "%s0  one.dmg\n", a);
    CHECK(!vv_digest_find(listing, "one.dmg", out));
}

static void versions(void) {
    CHECK(vivid_newer("1.10.0", "1.9.9") && vivid_newer("v2.0.0", "1.99.99") &&
        vivid_newer("1.2.4", "v1.2.3"));
    CHECK(!vivid_newer("1.2.3", "1.2.3") && !vivid_newer("1.2.2", "1.2.3"));
    CHECK(!vivid_newer("1.2", "1.1.0") && !vivid_newer("next", "1.0.0") && !vivid_newer("", "") &&
        !vivid_newer(NULL, "1.0.0"));
    CHECK(vivid_newer("1.2.0", "1.2.0-beta") && !vivid_newer("1.2.0-beta", "1.2.0"));
    CHECK(!vivid_newer("99999999999999999999999.0.0", "1.0.0"));
}

static const char body[] =
    "{\"tag_name\":\"v2.1.0\",\"html_url\":\"https://example.com/r\",\"author\":{\"name\":\"x\"},\"assets\":["
    "{\"name\":\"app-2.1.0-x86_64.AppImage\",\"size\":10,\"browser_download_url\":\"https://example.com/x\"},"
    "{\"name\":\"app-2.1.0-aarch64.AppImage\",\"size\":11,\"uploader\":{\"name\":\"no\"},\"browser_download_url\":\"https://example.com/a\"},"
    "{\"name\":\"broken\"},{\"name\":\"app.zip\",\"browser_download_url\":\"https://example.com/z\"},"
    "{\"name\":\"app.dmg\",\"browser_download_url\":\"https://example.com/d\"},"
    "{\"name\":\"SHA256SUMS\",\"browser_download_url\":\"https://example.com/s\"},"
    "{\"name\":\"app.dmg.sha256\",\"browser_download_url\":\"https://example.com/ds\"}]}";

static void releases(void) {
    VvRelease r;
    char error[256];
    bool own;
    CHECK(vv_release_read(body, sizeof(body) - 1, &r, error));
    CHECK(!strcmp(r.version, "2.1.0") && !strcmp(r.page, "https://example.com/r"));
    CHECK(!strcmp(vv_release_asset(&r, VV_PLACE_BUNDLE)->name, "app.dmg") &&
        !vv_release_asset(&r, VV_PLACE_OTHER));
    const VvAsset *image = vv_release_asset(&r, VV_PLACE_APPIMAGE);
    CHECK(image && (image->bytes == 10 || image->bytes == 11));
    CHECK(!strcmp(vv_release_checksum(&r, vv_release_asset(&r, VV_PLACE_BUNDLE), &own)->name,
        "app.dmg.sha256") && own);
    CHECK(!strcmp(vv_release_checksum(&r, image, &own)->name, "SHA256SUMS") && !own);
    vv_release_free(&r);
    static const char *const bad[] = {"", "[]", "{}", "{\"tag_name\":\"1.2.3/../..\"}",
        "{\"tag_name\":\"1..2\"}", "{\"tag_name\":\"v\"}", "{\"tag_name\":7}", "{\"tag_name\":\"1.0.0\"",
        "{\"tag_name\":\"1.0.0\"} x", "{\"tag_name\":\"1.0.0\",\"assets\":[{\"name\":]}"};
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); ++i)
        CHECK(!vv_release_read(bad[i], strlen(bad[i]), &r, error) && !r.assets);
    for (size_t i = 0; i < sizeof(body) - 1; ++i) CHECK(!vv_release_read(body, i, &r, error));
}

static void options(void) {
    VividUpdaterOptions o = {.app = "Test App", .version = "1.0.0"};
    CHECK(!vivid_updater(&o) && !vivid_updater(NULL));
    static const char *const bad[] = {"name", "a/b/c", "/b", "a/", "a/b?x", "../b", "a b/c"};
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); ++i) { o.github = bad[i]; CHECK(!vivid_updater(&o)); }
    o.github = "owner/some.name";
    VividUpdater *u = vivid_updater(&o);
    CHECK(u && !strcmp(u->url, "https://api.github.com/repos/owner/some.name/releases/latest") &&
        !strcmp(u->agent, "test-app-updater"));
    CHECK(!strcmp(u->title, "Software update"));
    static const char *const lines[] = {"a\r\nX-Other: 1", "a\tb", "\x7f", "a\xc2\x85", "a\n"};
    for (size_t i = 0; i < sizeof(lines) / sizeof(*lines); ++i) {
        VividUpdaterOptions agent = o, title = o;
        agent.agent = title.title = lines[i];
        CHECK(!vivid_updater(&agent) && !vivid_updater(&title));
    }
    CHECK(vivid_update_status(u).stage == VV_UPDATE_IDLE && !vivid_update_busy(u) &&
        !vivid_update_install(NULL, u, 1));
    vivid_updater_free(u);
    vivid_updater_free(NULL);
}

#if !defined(_WIN32)
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static char folder[256];
static const char *at(const char *name) {
    static char paths[8][512];
    static unsigned next;
    char *out = paths[next++ % 8];
    snprintf(out, sizeof(paths[0]), "%s/%s", folder, name);
    return out;
}

static void put(const char *name, const char *content) {
    FILE *f = fopen(at(name), "wb");
    CHECK(f);
    if (f) { fputs(content, f); fclose(f); }
}

static bool holds(const char *path, const char *want) {
    char got[256] = "";
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    const size_t n = fread(got, 1, sizeof(got) - 1, f);
    fclose(f);
    got[n] = 0;
    return !strcmp(got, want);
}

static bool count(void *context, const uint8_t *data, size_t bytes) {
    (void)data;
    *(size_t *)context += bytes;
    return true;
}

static bool stop(void *context, const uint8_t *data, size_t bytes) {
    (void)data;
    (void)bytes;
    ++*(unsigned *)context;
    return false;
}

static void processes(void) {
    size_t bytes = 0;
    unsigned calls = 0;
    atomic_bool cancel = true;
    CHECK(vv_process((const char *const[]){"/bin/echo", "a b", "$HOME", NULL}, count, &bytes, NULL) == 0 &&
        bytes == 10);
    CHECK(vv_process((const char *const[]){"/bin/sh", "-c", "exit 3", NULL}, NULL, NULL, NULL) == 3);
    CHECK(vv_process((const char *const[]){"/none/such", NULL}, NULL, NULL, NULL) != 0);
    CHECK(vv_process((const char *const[]){"/bin/sh", "-c", "while :; do echo y; done", NULL}, stop, &calls,
        NULL) == -1 && calls == 1);
    const time_t before = time(NULL);
    CHECK(vv_process((const char *const[]){"/bin/sleep", "20", NULL}, NULL, NULL, &cancel) == -1 &&
        time(NULL) - before < 5);
    CHECK(!vv_fetch("http://example.com", "a", VV_ACCEPT, 10, count, &bytes, NULL) &&
        !vv_fetch("file:///etc/passwd", "a", VV_ACCEPT, 10, count, &bytes, NULL));
}

static void stand_in(void) {
    char script[600];
    snprintf(script, sizeof(script),
        "#!/bin/sh\nfor url; do :; done\ncase $url in */slow) exec sleep 20;; esac\nexec cat \"%s/${url##*/}\"\n",
        folder);
    put("curl", script);
    chmod(at("curl"), 0755);
    static char path[512];
    snprintf(path, sizeof(path), "%s", at("curl"));
    vv_curl = path;
}

static void *fetched(void *input) {
    size_t bytes = 0;
    char *data = vivid_fetch(*(const char **)input, &bytes, NULL);
    if (data && (bytes != 5 || strcmp(data, "hello"))) { free(data); data = NULL; }
    return data;
}

static void ask(Vivid *ui, const void *stage) {
    static const char *const urls[] = {"https://example.com/hello", "https://example.com/none",
        "http://example.com/hello"};
    for (unsigned i = 0; i < 3; ++i)
        ((VividAssetStage *)(uintptr_t)stage)[i] = vivid_asset(ui, vivid_key(urls[i]), fetched, &urls[i],
            sizeof(urls[i]), free).stage;
}

static void fetches(void) {
    VividAssetStage stage[3] = {0};
    put("hello", "hello");
    Vivid *ui = vivid_create(&(VividApp){.view = ask}, stage);
    for (unsigned i = 0; i < 1000 && (!i || ui->loading); ++i) {
        vivid_poll(ui, i);
        vivid_frame(ui, 100, 100, 1, i);
        nanosleep(&(struct timespec){0, 5000000}, NULL);
    }
    CHECK(stage[0] == VV_ASSET_READY && stage[1] == VV_ASSET_FAILED && stage[2] == VV_ASSET_FAILED);
    vivid_destroy(ui);
}

static void view(Vivid *ui, const void *s) { (void)ui; (void)s; }
static bool update(void *state, VividEvent e) { return vivid_update_event(state, e); }

static VividUpdateStatus settle(Vivid *ui, VividUpdater *u) {
    for (unsigned i = 0; i < 1000 && atomic_load(&u->running); ++i)
        nanosleep(&(struct timespec){0, 10000000}, NULL);
    vivid_poll(ui, 1);
    return vivid_update_status(u);
}

static void checks(void) {
    VividUpdater *u = vivid_updater(&(VividUpdaterOptions){.app = "App", .version = "1.0.0",
        .url = "https://example.com/latest"});
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, u);
    put("latest", body);
    CHECK(vivid_update_check(ui, u, 5, true) && !vivid_update_check(ui, u, 5, true));
    VividUpdateStatus s = settle(ui, u);
    CHECK(s.stage == VV_UPDATE_READY && s.asked && !s.installable && !strcmp(s.version, "2.1.0"));
    CHECK(!vivid_update_install(ui, u, 5));
    put("latest", "{\"tag_name\":\"1.0.0\",\"assets\":[]}");
    CHECK(vivid_update_check(ui, u, 5, false));
    CHECK(settle(ui, u).stage == VV_UPDATE_CURRENT);
    put("latest", "{\"tag_name\":\"1.0.1\",\"assets\":[]}");
    vivid_update_check(ui, u, 5, false);
    CHECK(settle(ui, u).stage == VV_UPDATE_PENDING);
    put("latest", "<html>");
    vivid_update_check(ui, u, 5, false);
    s = settle(ui, u);
    CHECK(s.stage == VV_UPDATE_UNREACHABLE && *s.error);
    remove(at("latest"));
    vivid_update_start(ui, u, 6, 60);
    CHECK(settle(ui, u).stage == VV_UPDATE_UNREACHABLE);
    CHECK(vivid_deadline(ui) <= 61);
    vivid_destroy(ui);
    vivid_updater_free(u);
}

typedef struct { VividUpdater *updater; unsigned messages, prompts; } Polled;
static bool polled(void *state, VividEvent e) {
    Polled *p = state;
    if (!vivid_update_event(p->updater, e) || e.kind != VV_MESSAGE) return false;
    p->messages++;
    p->prompts += vivid_update_wanted(p->updater);
    return true;
}

static VividUpdateStatus tick(Vivid *ui, Polled *p, const char *tag) {
    char answer[300];
    snprintf(answer, sizeof(answer), "{\"tag_name\":\"%s\",\"assets\":[%s]}", tag,
             strchr(tag, ' ') ? "" : "{\"name\":\"a.zip\",\"browser_download_url\":\"https://e.com/a\"}");
    if (strchr(tag, ' ')) *strchr(strstr(answer, tag), ' ') = '"';
    if (*tag) put("latest", answer);
    else remove(at("latest"));
    vivid_update_event(p->updater, (VividEvent){.kind = VV_TIMER, .action = p->updater->timer, .ui = ui});
    return settle(ui, p->updater);
}

static void polls(void) {
    Polled p = {.updater = vivid_updater(&(VividUpdaterOptions){.app = "App", .version = "1.0.0",
        .url = "https://example.com/latest", .title = "Neu bei App", .agent = "App/1.0 (test)"})};
    VividUpdater *u = p.updater;
    CHECK(!strcmp(u->agent, "App/1.0 (test)") && !strcmp(u->title, "Neu bei App"));
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = polled}, &p);
    u->timer = 9;
    CHECK(tick(ui, &p, "1.1.0").stage == VV_UPDATE_READY && p.prompts == 1);
    CHECK(tick(ui, &p, "1.1.0").stage == VV_UPDATE_READY && p.prompts == 1 && p.messages == 1);
    CHECK(tick(ui, &p, "").stage == VV_UPDATE_READY && !*vivid_update_status(u).error && p.messages == 1);
    VividUpdateStatus s = tick(ui, &p, "1.2.0");
    CHECK(s.stage == VV_UPDATE_READY && !strcmp(s.version, "1.2.0") && p.prompts == 2);
    CHECK(vivid_update_check(ui, u, 9, true) && settle(ui, u).asked && p.prompts == 3);
    u->status.stage = VV_UPDATE_FAILED;
    snprintf(u->status.error, sizeof(u->status.error), "No space");
    s = tick(ui, &p, "1.2.0");
    CHECK(s.stage == VV_UPDATE_FAILED && !strcmp(s.error, "No space") && p.prompts == 3);
    s = tick(ui, &p, "1.3.0");
    CHECK(s.stage == VV_UPDATE_READY && !*s.error && !strcmp(s.version, "1.3.0") && p.prompts == 4);
    CHECK(tick(ui, &p, "1.0.0").stage == VV_UPDATE_CURRENT && p.prompts == 4);
    CHECK(tick(ui, &p, "1.3.0").stage == VV_UPDATE_READY && p.prompts == 4);
    CHECK(vivid_update_wanted(u));

    char *url = u->url;
    char slow[] = "https://example.com/slow";
    u->url = slow;
    u->status.installable = true;
    const time_t before = time(NULL);
    CHECK(vivid_update_check(ui, u, 9, false) && vivid_update_status(u).stage == VV_UPDATE_READY);
    CHECK(vivid_update_install(ui, u, 9));
    s = settle(ui, u);
    CHECK(s.stage == VV_UPDATE_FAILED && strstr(s.error, "in place") && !strcmp(s.version, "1.3.0") &&
        time(NULL) - before < 5);
    CHECK(vivid_update_check(ui, u, 9, false) && vivid_update_check(ui, u, 9, true) &&
        !vivid_update_check(ui, u, 9, true));
    s = vivid_update_status(u);
    CHECK(s.stage == VV_UPDATE_CHECKING && s.asked && !vivid_update_install(ui, u, 9));
    vv_update_stage(u, VV_UPDATE_INSTALLED);
    CHECK(!vivid_update_check(ui, u, 9, true));
    vivid_destroy(ui);
    atomic_store(&u->cancel, true);
    vv_join(u->thread);
    u->started = false;
    u->url = url;
    vivid_updater_free(u);
}

static VividUpdater *found(const char *version, const char *requirement, bool checksum, const char *release) {
    char error[256];
    VividUpdater *u = vivid_updater(&(VividUpdaterOptions){.app = "App", .version = version,
        .url = "https://example.com/latest", .requirement = requirement, .checksum = checksum});
    CHECK(u && vv_release_read(release, strlen(release), &u->release, error));
    return u;
}

static void digest_of(const char *s, char out[65]) {
    VvDigest d;
    vv_digest_open(&d);
    vv_digest_add(&d, s, strlen(s));
    vv_digest_text(&d, out);
}

static void images(void) {
    const char *release =
        "{\"tag_name\":\"2.0.0\",\"assets\":[{\"name\":\"a-x86_64.AppImage\",\"size\":7,\"browser_download_url\":\"https://e.com/new\"},"
        "{\"name\":\"a-arm64.AppImage\",\"size\":7,\"browser_download_url\":\"https://e.com/new\"},"
        "{\"name\":\"checksums.txt\",\"browser_download_url\":\"https://e.com/sums\"}]}";
    char digest[65], sums[256], target[512];
    struct stat s;
    snprintf(target, sizeof(target), "%s", at("App.AppImage"));
    digest_of("version", digest);
    snprintf(sums, sizeof(sums), "%s  a-x86_64.AppImage\n%s  a-arm64.AppImage\n", digest, digest);
    put("App.AppImage", "old");
    put("sums", sums);
    put("new", "version");
    VividUpdater *u = found("1.0.0", NULL, true, release);
    CHECK(vv_install_appimage(u, target) && holds(target, "version") && !stat(target, &s) &&
        (s.st_mode & 0777) == 0755);
    CHECK(u->status.done == 0 || u->status.done == 7);
    put("App.AppImage", "old");
    put("new", "vErsion");
    CHECK(!vv_install_appimage(u, target) && strstr(u->status.error, "match") && holds(target, "old"));
    put("new", "vers");
    CHECK(!vv_install_appimage(u, target) && strstr(u->status.error, "incomplete") && holds(target, "old"));
    put("new", "versions and more");
    CHECK(!vv_install_appimage(u, target) && holds(target, "old"));
    put("new", "version");
    put("sums", "nothing here\n");
    CHECK(!vv_install_appimage(u, target) && holds(target, "old"));
    u->checksum = false;
    CHECK(vv_install_appimage(u, target) && holds(target, "version"));
    put("App.AppImage", "old");
    put("victim", "safe");
    CHECK(!symlink(at("victim"), at(".App.AppImage.update")));
    CHECK(vv_install_appimage(u, target) && holds(at("victim"), "safe") && holds(target, "version"));
    CHECK(access(at(".App.AppImage.update"), F_OK));
    atomic_store(&u->cancel, true);
    put("App.AppImage", "old");
    CHECK(!vv_install_appimage(u, target) && holds(target, "old"));
    vivid_updater_free(u);
}

#define PUBLIC_KEY "f9f052e63571da14dac85d4689e3b30c39d517251907ea6c313f6e827a9deb47"
#define OTHER_KEY "f29745608cfa930ac8b8607941b9918970d4948b38175de6f80a893dd02d4391"
#define SIGNATURE "7b63e3e545e2ee79b58f1cea9d180fae3471c50c1da24b1b510cd1017b37cdb5" \
    "9dc1975ca0aa52f322e39aa730efc0d76ed1d13bd8181fe5c7f5e722efafb600"
static void signatures(void) {
    const char *release =
        "{\"tag_name\":\"%s\",\"assets\":[{\"name\":\"a-x86_64.AppImage\",\"browser_download_url\":\"https://e.com/new\"},"
        "{\"name\":\"a-arm64.AppImage\",\"browser_download_url\":\"https://e.com/new\"}%s]}";
    const char *signed_ones =
        ",{\"name\":\"a-x86_64.AppImage.sig\",\"browser_download_url\":\"https://e.com/sig\"},"
        "{\"name\":\"a-arm64.AppImage.sig\",\"browser_download_url\":\"https://e.com/sig\"}";
    char body[1024], target[512];
    snprintf(target, sizeof(target), "%s", at("App.AppImage"));
    put("new", "version");
    put("sig", SIGNATURE "\n");
    for (unsigned i = 0; i < 6; ++i) {
        put("App.AppImage", "old");
        if (i == 4) put("new", "vErsion");
        if (i == 5) { put("new", "version"); put("sig", "00"); }
        snprintf(body, sizeof(body), release, i == 1 ? "2.0.1" : "2.0.0", i == 2 ? "" : signed_ones);
        VividUpdater *u = found("1.0.0", NULL, false, body);
        CHECK(vv_unhex(i == 3 ? OTHER_KEY : PUBLIC_KEY, u->key, 32));
        u->signing = true;
        CHECK(vv_install_appimage(u, target) == !i && holds(target, i ? "old" : "version"));
        CHECK(!i || strstr(u->status.error, "sign"));
        vivid_updater_free(u);
    }
    VividUpdaterOptions o = {.app = "App", .version = "1", .github = "a/b", .public_key = PUBLIC_KEY};
    VividUpdater *u = vivid_updater(&o);
    CHECK(u && u->signing);
    vivid_updater_free(u);
    o.public_key = "";
    CHECK(!vivid_updater(&o));
    o.public_key = PUBLIC_KEY "00";
    CHECK(!vivid_updater(&o));
}

#if defined(__APPLE__)
static bool shell(const char *script) {
    return vv_process((const char *const[]){"/bin/sh", "-c", script, "sh", folder, NULL},
        NULL, NULL, NULL) == 0;
}

static void bundles(void) {
    CHECK(shell("cd \"$1\" && for v in 1 2 3; do mkdir -p v$v/App.app/Contents/MacOS v$v/App.app/Contents/Resources && "
        "cp /usr/bin/true v$v/App.app/Contents/MacOS/app && echo $v > v$v/App.app/Contents/Resources/only$v && "
        "mkdir v$v/App.app/Contents/Resources/Icons && echo $v > v$v/App.app/Contents/Resources/Icons/IconA && "
        "/usr/bin/plutil -create xml1 v$v/App.app/Contents/Info.plist && for k in CFBundleIdentifier:io.example.app$([ $v = 3 ] && echo other) "
        "CFBundleExecutable:app CFBundleShortVersionString:$v.0.0 CFBundlePackageType:APPL; do "
        "/usr/bin/plutil -insert ${k%%:*} -string ${k#*:} v$v/App.app/Contents/Info.plist; done && codesign -s - -f v$v/App.app && "
        "/usr/bin/ditto -c -k --keepParent v$v/App.app v$v.zip || exit 1; done; "
        "hdiutil create -quiet -fs HFS+ -srcfolder v2 -volname App v2.dmg"));
    const char *zip =
        "{\"tag_name\":\"2.0.0\",\"assets\":[{\"name\":\"App.zip\",\"browser_download_url\":\"https://e.com/v2.zip\"}]}";
    const char *dmg =
        "{\"tag_name\":\"2.0.0\",\"assets\":[{\"name\":\"App.dmg\",\"browser_download_url\":\"https://e.com/v2.dmg\"}]}";
    const char *other =
        "{\"tag_name\":\"2.0.0\",\"assets\":[{\"name\":\"App.zip\",\"browser_download_url\":\"https://e.com/v3.zip\"}]}";
    const char *false_tag =
        "{\"tag_name\":\"9.0.0\",\"assets\":[{\"name\":\"App.zip\",\"browser_download_url\":\"https://e.com/v2.zip\"}]}";
    const char *id = "identifier \"io.example.app\"";
    struct stat before, after;
    char app[512];
    snprintf(app, sizeof(app), "%s", at("v1/App.app"));
    CHECK(!stat(app, &before));

    VividUpdater *u = found("1.0.0", id, false, other);
    CHECK(!vv_install_bundle(u, app) && strstr(u->status.error, "signed"));
    CHECK(!access(at("v1/App.app/Contents/Resources/only1"), F_OK));
    vivid_updater_free(u);
    u = found("1.0.0", NULL, false, zip);
    CHECK(!vv_install_bundle(u, app));
    vivid_updater_free(u);
    u = found("1.0.0", id, false, false_tag);
    CHECK(!vv_install_bundle(u, app) && strstr(u->status.error, "version 9.0.0"));
    vivid_updater_free(u);
    u = found("1.0.0", id, false, zip);
    const int held = open(app, O_RDONLY);
    CHECK(!flock(held, LOCK_EX) && !vv_install_bundle(u, app) && strstr(u->status.error, "Another update"));
    close(held);
    vivid_updater_free(u);
    CHECK(!access(at("v1/App.app/Contents/Resources/only1"), F_OK));
    CHECK(shell("cd \"$1\" && mkdir -p v1/.App.app.vividupdate/App.app/Contents v1/App.app/.vividupdate && echo x > v1/.App.app.vividupdate/x"));
    u = found("1.0.0", id, false, zip);
    CHECK(vv_install_bundle(u, app));
    if (*u->status.error) fprintf(stderr, "%s\n", u->status.error);
    CHECK(!stat(app, &after) && before.st_ino == after.st_ino);
    CHECK(!access(at("v1/App.app/Contents/Resources/only2"), F_OK) &&
        access(at("v1/App.app/Contents/Resources/only1"), F_OK));
    CHECK(shell("cd \"$1\" && test $(cat v1/App.app/Contents/Resources/Icons/IconA) = 2 && test ! -e v1/.App.app.vividupdate && "
        "test ! -e v1/App.app/.vividupdate && codesign --verify --deep --strict v1/App.app"));
    vivid_updater_free(u);
    CHECK(shell("cd \"$1\" && rm -r v1 && mkdir v1 && /usr/bin/ditto -x -k v1.zip v1 && chmod 555 v1"));
    u = found("1.0.0", id, false, zip);
    CHECK(vv_install_bundle(u, app));
    CHECK(shell("cd \"$1\" && chmod 755 v1 && test -e v1/App.app/Contents/Resources/only2 && test $(ls -A v1/App.app | wc -l) = 1 && "
        "test $(ls -A v1 | wc -l) = 1 && codesign --verify --deep --strict v1/App.app"));
    vivid_updater_free(u);
    CHECK(shell("cd \"$1\" && mkdir big disk && /usr/bin/ditto v2/App.app big/App.app && "
        "dd if=/dev/urandom of=big/App.app/Contents/Resources/much bs=1048576 count=8 2>/dev/null && codesign -s - -f big/App.app 2>/dev/null && "
        "/usr/bin/ditto -c -k --keepParent big/App.app big.zip && hdiutil create -quiet -size 6m -fs HFS+ -volname Full full.dmg && "
        "hdiutil attach -quiet -nobrowse -mountpoint disk full.dmg && /usr/bin/ditto -x -k v1.zip disk"));
    u = found("1.0.0", id, false,
        "{\"tag_name\":\"2.0.0\",\"assets\":[{\"name\":\"App.zip\",\"browser_download_url\":\"https://e.com/big.zip\"}]}");
    CHECK(!vv_install_bundle(u, at("disk/App.app")) && strstr(u->status.error, "copied"));
    CHECK(shell("cd \"$1\" && test -e disk/App.app/Contents/Resources/only1 && test ! -e disk/.App.app.vividupdate && "
        "codesign --verify --deep --strict disk/App.app"));
    CHECK(shell("hdiutil detach -quiet \"$1/disk\""));
    vivid_updater_free(u);
    CHECK(shell("cd \"$1\" && rm -r v1 && mkdir v1 && /usr/bin/ditto -x -k v1.zip v1"));
    u = found("1.0.0", id, false, dmg);
    CHECK(vv_install_bundle(u, app));
    if (*u->status.error) fprintf(stderr, "%s\n", u->status.error);
    CHECK(!access(at("v1/App.app/Contents/Resources/only2"), F_OK));
    vivid_updater_free(u);
}
#endif

static void whole(void) {
    const char *temp = getenv("TMPDIR");
    snprintf(folder, sizeof(folder), "%s/vividtest.XXXXXX", temp && strlen(temp) < 200 ? temp : "/tmp");
    CHECK(mkdtemp(folder));
    stand_in();
    fetches();
    processes();
    checks();
    polls();
    images();
    signatures();
#if defined(__APPLE__)
    bundles();
#endif
    vv_process((const char *const[]){"/bin/rm", "-r", "--", folder, NULL}, NULL, NULL, NULL);
}
#else
static void whole(void) {}
#endif

int main(void) {
    digests();
    versions();
    releases();
    options();
    whole();
    return REPORT("update");
}
