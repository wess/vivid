#include "check.h"

#include "../src/internal.h"

typedef struct { char *text; uint8_t *metadata; size_t bytes; const char *files; const void *picture;
    size_t picture_bytes; } Board;

static void *copy(const void *from, size_t bytes) {
    void *out = malloc(bytes + 1);
    return out ? memcpy(out, from, bytes) : NULL;
}

static bool set(void *data, const char *text, bool primary) {
    Board *b = data;
    if (primary) return false;
    free(b->text);
    free(b->metadata);
    b->text = copy(text, strlen(text) + 1);
    b->metadata = NULL;
    b->bytes = 0;
    return true;
}

static bool set_with(void *data, const char *text, const void *metadata, size_t bytes) {
    Board *b = data;
    set(data, text, false);
    b->metadata = copy(metadata, bytes);
    b->bytes = bytes;
    return true;
}

static void *metadata(void *data, size_t *bytes) {
    const Board *b = data;
    *bytes = b->bytes;
    return b->metadata ? copy(b->metadata, b->bytes) : NULL;
}

static char *files(void *data) {
    const Board *b = data;
    return b->files ? copy(b->files, strlen(b->files) + 1) : NULL;
}

static bool set_picture(void *data, VividFormat format, const void *bytes, size_t n) {
    (void)data; (void)format; (void)bytes; (void)n;
    return true;
}

static void *picture(void *data, VividFormat *format, size_t *bytes) {
    const Board *b = data;
    *format = VV_FORMAT_GIF;
    *bytes = b->picture_bytes;
    return copy(b->picture ? b->picture : "", b->picture ? 6 : 0);
}

static const VvHost host = {.clipboard_set = set, .clipboard_set_with = set_with,
    .clipboard_metadata = metadata, .clipboard_files = files, .clipboard_set_picture = set_picture,
    .clipboard_picture = picture};
static const VvHost bare = {0};

static void view(Vivid *ui, const void *data) { (void)ui; (void)data; }
static bool same(const char *a, const char *b) { return a && !strcmp(a, b); }

static void kept(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    CHECK(vivid_clipboard_set_with(ui, "one\ntwo", "{\"lines\":2}"));
    CHECK(same(vivid_clipboard(ui), "one\ntwo") && same(vivid_clipboard_metadata(ui, "one\ntwo"),
        "{\"lines\":2}"));
    CHECK(same(vivid_clipboard_metadata(ui, "one\r\ntwo"), "{\"lines\":2}"));
    CHECK(!vivid_clipboard_metadata(ui, "one\rtwo") && !vivid_clipboard_metadata(ui, "one") &&
        !vivid_clipboard_metadata(ui, ""));
    CHECK(vivid_clipboard_set_with(ui, "text", NULL) && !vivid_clipboard_metadata(ui, "text"));
    CHECK(vivid_clipboard_set_with(ui, "text", "") && same(vivid_clipboard_metadata(ui, "text"), ""));
    CHECK(vivid_clipboard_set(ui, "text") && !vivid_clipboard_metadata(ui, "text"));
    CHECK(vivid_clipboard_set_with(ui, "text", "old") && vivid_clipboard_set_secret(ui, "text") &&
        !vivid_clipboard_metadata(ui, "text"));
    CHECK(!vivid_clipboard_set_with(ui, NULL, "a") && !vivid_clipboard_set_with(NULL, "a", "a") &&
        !vivid_clipboard_metadata(NULL, "a"));

    static char large[4 * 1024 * 1024 + 2];
    memset(large, 'x', sizeof(large) - 1);
    CHECK(!vivid_clipboard_set_with(ui, "text", large) && same(vivid_clipboard(ui), "text"));
    large[sizeof(large) - 2] = 0;
    CHECK(vivid_clipboard_set_with(ui, "text", large) && same(vivid_clipboard_metadata(ui, "text"), large));
    vivid_destroy(ui);
}

static void hostile(void) {
    Board b = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    vv_adopt(ui->hub, &host, &b);
    CHECK(vivid_clipboard_set_with(ui, "text", "abcd") && b.bytes == 12 &&
        same(vivid_clipboard_metadata(ui, "text"), "abcd"));
    for (size_t bytes = 0; bytes < 8; ++bytes) {
        b.bytes = bytes;
        CHECK(!vivid_clipboard_metadata(ui, "text"));
    }
    b.bytes = 12;
    b.metadata[9] = 0;
    CHECK(!vivid_clipboard_metadata(ui, "text"));
    b.metadata[9] = 0xc0;
    CHECK(!vivid_clipboard_metadata(ui, "text"));
    memcpy(b.metadata + 8, "\xef\xbf\xbd!", 4);
    CHECK(same(vivid_clipboard_metadata(ui, "text"), "\xef\xbf\xbd!"));
    b.metadata[0] ^= 1;
    CHECK(!vivid_clipboard_metadata(ui, "text"));

    CHECK(!vivid_clipboard_files(ui));
    b.files = "/tmp/a b.txt\n/tmp/c";
    CHECK(same(vivid_clipboard_files(ui), "/tmp/a b.txt\n/tmp/c"));

    size_t bytes = 7;
    VividFormat format = VV_FORMAT_SVG;
    CHECK(!vivid_clipboard_picture(ui, &format, &bytes) && !bytes && format == VV_FORMAT_SVG);
    b.picture = "GIF89a";
    b.picture_bytes = 6;
    const void *found = vivid_clipboard_picture(ui, &format, &bytes);
    CHECK(found && bytes == 6 && format == VV_FORMAT_GIF && !memcmp(found, "GIF89a", 6) &&
        vivid_clipboard_picture(ui, NULL, NULL));
    b.picture_bytes = (size_t)VV_PICTURE_BYTES + 1;
    CHECK(!vivid_clipboard_picture(ui, &format, &bytes) && !bytes);
    CHECK(vivid_clipboard_set_picture(ui, VV_FORMAT_TIFF, "x", 1) &&
        !vivid_clipboard_set_picture(ui, VV_FORMAT_TIFF, "x", 0));
    CHECK(!vivid_clipboard_set_picture(ui, (VividFormat)7, "x", 1) &&
        !vivid_clipboard_set_picture(ui, (VividFormat)-1, "x", 1));
    CHECK(!vivid_clipboard_set_picture(ui, VV_FORMAT_PNG, "x", (size_t)VV_PICTURE_BYTES + 1) &&
        !vivid_clipboard_set_picture(ui, VV_FORMAT_PNG, NULL, 1));

    vv_adopt(ui->hub, &bare, NULL);
    CHECK(!vivid_clipboard_set_with(ui, "a", "b") && !vivid_clipboard_metadata(ui, "a") &&
        !vivid_clipboard_files(ui));
    CHECK(!vivid_clipboard_set_picture(ui, VV_FORMAT_PNG, "x", 1) &&
        !vivid_clipboard_picture(ui, &format, &bytes));
    vivid_destroy(ui);
    free(b.text);
    free(b.metadata);
}

static void formats(void) {
    unsigned seen = 0;
    for (unsigned i = 0; i < VV_FORMATS; ++i) seen |= 1u << vv_formats[i];
    CHECK(seen == (1u << VV_FORMATS) - 1 && vv_formats[0] == VV_FORMAT_SVG &&
        vv_formats[VV_FORMATS - 1] == VV_FORMAT_BMP);
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    size_t bytes = 0;
    VividFormat format = VV_FORMAT_PNG;
    CHECK(vivid_clipboard_set_picture(ui, VV_FORMAT_SVG, "<svg/>", 6));
    const void *found = vivid_clipboard_picture(ui, &format, &bytes);
    CHECK(found && format == VV_FORMAT_SVG && bytes == 6 && !memcmp(found, "<svg/>", 6));
    vivid_destroy(ui);
}

int main(void) {
    kept();
    hostile();
    formats();
    return REPORT("Clipboard");
}
