#include "update.h"
#include "../core/json/json.h"

enum { ASSETS = 512 };

static bool says(char error[256], const char *why) { snprintf(error, 256, "%s", why); return false; }

static bool plain(const char *version) {
    bool digit = false;
    for (const char *s = version; *s; ++s) {
        if (*s == '.' && !digit) return false;
        if (*s != '.' && (*s < '0' || *s > '9')) return false;
        digit = *s != '.';
    }
    return digit;
}

static bool asset(VvJson *j, VvRelease *r) {
    VvAsset a = {0};
    while (vv_json_next(j) == VV_JSON_KEY) {
        const bool name = vv_json_is(j, "name"), url = vv_json_is(j, "browser_download_url"),
            size = vv_json_is(j, "size");
        if (!name && !url && !size) { vv_json_skip(j); continue; }
        const VvJsonKind kind = vv_json_next(j);
        int64_t bytes;
        if (kind == VV_JSON_STRING && name && !a.name) a.name = vv_json_copy(j, NULL);
        else if (kind == VV_JSON_STRING && url && !a.url) a.url = vv_json_copy(j, NULL);
        else if (kind == VV_JSON_NUMBER && size && vv_json_integer(j, &bytes) && bytes > 0)
            a.bytes = (uint64_t)bytes;
        else vv_json_skip(j);
    }
    /* A name is compared and shown, never used as a path. */
    if (j->kind == VV_JSON_CLOSE && a.name && a.url && r->count < ASSETS) {
        VvAsset *more = realloc(r->assets, (r->count + 1) * sizeof(*more));
        if (more) { r->assets = more; r->assets[r->count++] = a; return true; }
    }
    free(a.name);
    free(a.url);
    return j->kind == VV_JSON_CLOSE;
}

bool vv_release_read(const char *text, size_t bytes, VvRelease *r, char error[256]) {
    VvJson j;
    char tag[sizeof(r->version) + 1] = "";
    *r = (VvRelease){0};
    vv_json_open(&j, text, bytes);
    if (vv_json_next(&j) != VV_JSON_OBJECT) return says(error, "The answer isn't a release");
    while (vv_json_next(&j) == VV_JSON_KEY) {
        const bool name = vv_json_is(&j, "tag_name"), page = vv_json_is(&j, "html_url");
        if (!name && !page && !vv_json_is(&j, "assets")) { vv_json_skip(&j); continue; }
        const VvJsonKind kind = vv_json_next(&j);
        if (kind == VV_JSON_STRING && name) {
            if (vv_json_text(&j, tag, sizeof(tag)) >= sizeof(tag)) *tag = 0;
        } else if (kind == VV_JSON_STRING && page) {
            if (vv_json_text(&j, r->page, sizeof(r->page)) >= sizeof(r->page)) *r->page = 0;
        } else if (kind == VV_JSON_ARRAY && !name && !page) {
            while (vv_json_next(&j) == VV_JSON_OBJECT) if (!asset(&j, r)) break;
        } else vv_json_skip(&j);
    }
    if (j.kind != VV_JSON_CLOSE || vv_json_next(&j) != VV_JSON_END) {
        vv_release_free(r);
        return says(error, "The answer isn't a release");
    }
    const char *version = tag + (*tag == 'v');
    if (!plain(version) || strlen(version) >= sizeof(r->version)) {
        vv_release_free(r);
        return says(error, "The release has no usable version");
    }
    memcpy(r->version, version, strlen(version) + 1);
    return true;
}

void vv_release_free(VvRelease *r) {
    for (size_t i = 0; i < r->count; ++i) { free(r->assets[i].name); free(r->assets[i].url); }
    free(r->assets);
    *r = (VvRelease){0};
}

static bool ends(const char *s, const char *with) {
    const size_t a = strlen(s), b = strlen(with);
    return a > b && !strcmp(s + a - b, with);
}

static bool letter(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/* The word must stand alone, so that arm64 isn't found in charm64. */
static bool contains(const char *name, const char *word) {
    for (const char *at = name; (at = strstr(at, word)); ++at) {
        const char after = at[strlen(word)];
        if ((at == name || !letter(at[-1])) && !letter(after) && after != '_') return true;
    }
    return false;
}

static bool ours(const char *name) {
#if defined(__aarch64__) || defined(_M_ARM64)
    return contains(name, "aarch64") || contains(name, "arm64");
#elif defined(__x86_64__) || defined(_M_X64)
    return contains(name, "x86_64") || contains(name, "amd64");
#else
    (void)name;
    return false;
#endif
}

static bool foreign(const char *name) {
    const char *const all[] = {"aarch64", "arm64", "x86_64", "amd64"};
    for (unsigned i = 0; i < 4; ++i) if (contains(name, all[i])) return !ours(name);
    return false;
}

const VvAsset *vv_release_asset(const VvRelease *r, VvInstall kind) {
    const char *const types[] = {kind == VV_PLACE_APPIMAGE ? ".AppImage" : ".dmg", ".zip"};
    for (unsigned t = 0; kind != VV_PLACE_OTHER && t < (kind == VV_PLACE_APPIMAGE ? 1 : 2); ++t)
        for (size_t i = 0; i < r->count; ++i) {
            const char *name = r->assets[i].name;
            /* A disk image is usually universal, but one that names another processor isn't ours. */
            if (ends(name, types[t]) && (kind == VV_PLACE_APPIMAGE ? ours(name) : !foreign(name)))
                return &r->assets[i];
        }
    return NULL;
}

const VvAsset *vv_release_checksum(const VvRelease *r, const VvAsset *asset, bool *exclusive) {
    static const char *const own[] = {".sha256", ".sha256sum", ".SHA256"};
    static const char *const shared[] = {"sha256sums", "sha256sums.txt", "checksums.txt", "checksums.sha256"};
    const size_t n = strlen(asset->name);
    *exclusive = true;
    for (size_t i = 0; i < r->count; ++i) for (unsigned k = 0; k < 3; ++k)
        if (!strncmp(r->assets[i].name, asset->name, n) && !strcmp(r->assets[i].name + n, own[k]))
            return &r->assets[i];
    *exclusive = false;
    for (size_t i = 0; i < r->count; ++i) {
        char low[24] = "";
        const size_t length = strlen(r->assets[i].name);
        for (size_t c = 0; length < sizeof(low) && c < length; ++c) {
            const char l = r->assets[i].name[c];
            low[c] = l >= 'A' && l <= 'Z' ? (char)(l + 32) : l;
        }
        for (unsigned k = 0; k < 4; ++k) if (!strcmp(low, shared[k])) return &r->assets[i];
    }
    return NULL;
}
