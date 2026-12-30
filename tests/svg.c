#include "check.h"
#include "pace.h"
#include "../src/paint/path.h"

#define HEAD "<svg xmlns='http://www.w3.org/2000/svg' xmlns:xlink='http://www.w3.org/1999/xlink' viewBox='0 0 100 100'>"
#define BOX "<rect width='100' height='100' fill='#f00'/>"
#define PNG "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVQI12P4z8AAAAMBAQAY3Y2wAAAAAElFTkSuQmCC"

static Vivid *ui;
static uint64_t serial;

static void view(Vivid *window, const void *state) { (void)window; (void)state; }

static uint32_t pixel(const char *svg, size_t bytes, unsigned x, unsigned y) {
    const VividKey key = vivid_indexkey(1, ++serial);
    const VvPicture *p = vv_picture(ui, vivid_svg(ui, key, svg, bytes, 100, 100));
    if (!p) return 0xdeadbeef;
    const uint8_t *from = p->pixels ? p->pixels : ui->hub->textures[p->slot].pixels;
    const size_t at = (size_t)y * 100 + x;
    const uint32_t color = p->mask ? from[at] : (uint32_t)from[at * 4] << 24 | (uint32_t)from[at * 4 + 1] <<
        16 | (uint32_t)from[at * 4 + 2] << 8 | from[at * 4 + 3];
    vivid_image_drop(ui, key);
    return color;
}

static void look(int line, const char *svg, size_t bytes, unsigned x, unsigned y, uint32_t wanted) {
    const uint32_t color = pixel(svg, bytes, x, y);
    bool same = true;
    for (unsigned i = 0; i < 32; i += 8) same &= abs((int)(color >> i & 255) - (int)(wanted >> i & 255)) <= 3;
    vv_checks++;
    if (same) return;
    vv_failures++;
    fprintf(stderr, "%s:%d: %08x at %u, %u, and not %08x\n", __FILE__, line, (unsigned)color,
        x, y, (unsigned)wanted);
}

#define RAW(svg, x, y, color) look(__LINE__, svg, sizeof(svg) - 1, x, y, color)
#define LOOK(body, x, y, color) RAW(HEAD body "</svg>", x, y, color)
#define RED 0xff0000ff
#define GREEN 0x00ff00ff
#define BLUE 0x0000ffff

static void strokes(void) {
#define LINE(more) "<path d='M30 50H60' stroke='#f00' stroke-width='20' " more "/>"
    LOOK(LINE(""), 28, 50, 0);
    LOOK(LINE("stroke-linecap='square'"), 22, 42, RED);
    LOOK(LINE("stroke-linecap='round'"), 22, 50, RED);
    LOOK(LINE("stroke-linecap='round'"), 21, 42, 0);
#define ANGLE(more) "<path d='M20 80L50 40L80 80' fill='none' stroke='#f00' stroke-width='20' " more "/>"
    LOOK(ANGLE(""), 50, 26, RED);
    LOOK(ANGLE("stroke-miterlimit='1'"), 50, 30, 0);
    LOOK(ANGLE("stroke-linejoin='bevel'"), 50, 31, 0);
    LOOK(ANGLE("stroke-linejoin='round'"), 50, 32, RED);
    LOOK(ANGLE("stroke-linejoin='round'"), 50, 27, 0);
    LOOK("<path d='M20 20H80V80H20Z' fill='none' stroke='#f00' stroke-width='10'/>", 16, 16, RED);
    LOOK("<path d='M0 50H100' stroke='#f00' stroke-width='10' stroke-dasharray='20 10'/>", 25, 50, 0);
    LOOK("<path d='M0 50H100' stroke='#f00' stroke-width='10' stroke-dasharray='20 10' stroke-dashoffset='10'/>",
        25, 50, RED);
    LOOK("<path d='M0 50H100' stroke='#f00' stroke-width='10' stroke-dasharray='10'/>", 15, 50, 0);
    LOOK("<path d='M0 50H100' stroke='#f00' stroke-width='10' stroke-dasharray='-1 5'/>", 15, 50, RED);
    LOOK("<path d='M0 5L10 5' stroke='#f00' transform='scale(10 1)' stroke-width='4'/>", 95, 5, RED);
}

static void outlines(void) {
    VvPoint points[] = {{.x = 20, .y = 20, .move = true},
        {.x = 60, .y = 20, .move = true}, {.x = 80, .y = 20}};
    VvOutline out = {0};
    VividRect box;
    vv_stroke_outline(&(VvOutline){points, 3, 3}, 10, &out);
    CHECK(vv_outline_bounds(&out, &box) && fabsf(box.x - 15) < 0.1f && fabsf(box.x + box.w - 85) < 0.1f);
    out.count = 0;
    CHECK(vv_stroke(&(VvOutline){points, 3, 3}, (VvPen){.width = 10, .miter = 4}, &out));
    CHECK(vv_outline_bounds(&out, &box) && fabsf(box.x - 60) < 0.1f && fabsf(box.x + box.w - 80) < 0.1f);
    free(out.points);

    VividPath *path = vivid_path();
    CHECK(!vivid_path_svg(path, "M4 5a1 1 0 0 1 2e32 1"));
    vivid_path_clear(path);
    CHECK(vivid_path_svg(path, "M0 0a1e12 1e12 0 0 1 10 0") && vv_path_bounds(path, &box) && box.h < 0.01f &&
          fabsf(box.w - 10) < 0.01f);
    vivid_path_clear(path);
    CHECK(vivid_path_svg(path, "M0 0a1 1 0 1 1 1e-24 0") && vv_path_bounds(path, &box) && box.w < 2.01f);
    vivid_path_clear(path);
    CHECK(vivid_path_svg(path, "M0 0a1e4 1e4 0 0 1 10 0h5") && vv_path_bounds(path, &box) &&
        fabsf(box.w - 15) < 0.01f);
    vivid_path_clear(path);
    vivid_path_arc(path, 1, INFINITY, 0, false, true, 5, NAN);
    CHECK(path->failed);
    vivid_path_free(path);
}

static void paints(void) {
#define TWO "<stop offset='0' stop-color='#f00'/><stop offset='1' stop-color='#00f'/>"
    LOOK("<linearGradient id='g'>" TWO "</linearGradient><rect width='100' height='100' fill='url(#g)'/>", 50,
        50, 0x7f0080ff);
    LOOK("<rect width='100' height='100' fill='url(#g)'/><linearGradient id='g' x2='.5' spreadMethod='reflect'>" TWO "</linearGradient>",
        99, 9, RED);
    LOOK("<linearGradient id='a'>" TWO "</linearGradient><linearGradient id='g' xlink:href='#a' gradientTransform='rotate(90)'/><rect width='100' height='100' fill='url(#g)'/>",
        50, 98, 0x0400fbff);
    LOOK("<radialGradient id='g' gradientUnits='userSpaceOnUse' cx='50' cy='50' r='20'>" TWO "</radialGradient><rect width='100' height='100' fill='url(#g)'/>",
        50, 80, BLUE);
    LOOK("<radialGradient id='g' fx='.2' fr='.1'>" TWO "</radialGradient><rect width='100' height='100' fill='url(#g)'/>",
        20, 50, RED);
    LOOK("<linearGradient id='g'><stop style='stop-color:#0f0;stop-opacity:.5'/></linearGradient>" BOX "<rect width='100' height='100' fill='url(#g)'/>",
        5, 5, 0x7f8000ff);
    LOOK("<rect width='100' height='100' fill='url(#none) lime'/>", 5, 5, GREEN);
    LOOK("<rect width='100' height='100' fill='url(#none)'/><path fill='red' d='M0 0h1v1z'/>", 5, 5, 0);
    LOOK("<pattern id='p' width='20' height='20' patternUnits='userSpaceOnUse'><rect width='10' height='10' fill='#0f0'/></pattern><rect width='100' height='100' fill='url(#p)'/>",
        45, 85, GREEN);
    LOOK("<pattern id='p' width='.2' height='.2' viewBox='0 0 2 2'><rect width='1' height='1' fill='#0f0'/></pattern><rect width='100' height='100' fill='url(#p)'/>",
        55, 85, 0);
    LOOK("<pattern id='p' width='9' height='9'><rect width='9' height='9' fill='url(#p)'/></pattern>" BOX "<rect width='50' height='50' fill='url(#p)'/>",
        5, 5, RED);
}

static void structure(void) {
    LOOK("<defs><g id='a'><rect width='10' height='10'/></g></defs><use href='#a' x='50' y='50' fill='#0f0'/>",
        55, 55, GREEN);
    LOOK("<symbol id='a' viewBox='0 0 1 1'><rect width='9' height='9' fill='#0f0'/></symbol><use href='#a' x='50' width='20' height='20'/>",
        65, 15, GREEN);
    LOOK("<symbol id='a' viewBox='0 0 1 1'><rect width='9' height='9' fill='#0f0'/></symbol><use href='#a' x='50' width='20' height='20'/>",
        75, 15, 0);
    LOOK("<symbol id='a'>" BOX "</symbol><path fill='#0f0' d='M0 0h9v9z'/>", 50, 50, 0);
    LOOK("<svg x='50' width='50' height='100' viewBox='0 0 10 10'><rect width='10' height='10' fill='#0f0'/></svg>",
        75, 20, 0);
    LOOK("<svg x='50' width='50' height='100' viewBox='0 0 10 10' preserveAspectRatio='xMidYMin slice'><rect width='10' height='10' fill='#0f0'/></svg>",
        45, 90, 0);
    LOOK("<svg x='50' width='50' height='100' viewBox='0 0 10 10' preserveAspectRatio='none'><rect width='10' height='10' fill='#0f0'/></svg>",
        75, 95, GREEN);
    LOOK("<g opacity='.5'>" BOX "<rect width='100' height='100' fill='#0f0'/></g>", 50, 50, 0x00800080);
    LOOK("<switch><g requiredExtensions='x'>" BOX "</g><rect width='100' height='100' fill='#0f0'/></switch>",
        5, 5, GREEN);
    LOOK("<clipPath id='c'><circle cx='50' cy='50' r='20'/></clipPath><g clip-path='url(#c)'>" BOX "</g>", 50,
        25, 0);
    LOOK("<clipPath id='c' clipPathUnits='objectBoundingBox'><rect width='.5' height='1'/></clipPath><g clip-path='url(#c)'>" BOX "</g>",
        45, 25, RED);
    LOOK("<clipPath id='d'><rect width='50' height='50'/></clipPath><clipPath id='c' clip-path='url(#d)'><rect width='30' height='90'/></clipPath><g clip-path='url(#c)'>" BOX "</g>",
        25, 60, 0);
    LOOK("<mask id='m'><rect width='100' height='50' fill='#fff'/><rect y='50' width='100' height='50' fill='#000'/></mask><g mask='url(#m)'>" BOX "</g>",
        50, 40, RED);
    LOOK("<mask id='m'><rect width='100' height='50' fill='#fff'/><rect y='50' width='100' height='50' fill='#000'/></mask><g mask='url(#m)'>" BOX "</g>",
        50, 60, 0);
    LOOK("<mask id='m' mask-type='alpha'><rect width='100' height='100' fill-opacity='.5'/></mask><g mask='url(#m)'>" BOX "</g>",
        50, 60, 0x80000080);
    LOOK("<image width='50' height='50' href='data:image/png;base64," PNG "'/>", 25, 25, RED);
    LOOK("<image width='50' height='50' href='data:image/svg+xml,%3Csvg xmlns=%22http://www.w3.org/2000/svg%22 viewBox=%220 0 1 1%22>%3Cpath fill=%22lime%22 d=%22M0 0h1v1H0z%22/>%3C/svg>'/>",
        25, 25, GREEN);
}

static void styles(void) {
    LOOK("<style>rect{fill:#0f0}</style>" BOX, 5, 5, GREEN);
    LOOK("<style>.a{fill:#0f0} rect{fill:#00f}</style><rect class='b a' width='100' height='100'/>", 5, 5,
        GREEN);
    LOOK("<style>#i{fill:#00f}</style><rect id='i' width='100' height='100' style='fill:#0f0'/>", 5, 5,
        GREEN);
    LOOK("<style>#i{fill:#0f0!important}</style><rect id='i' width='100' height='100' style='fill:#00f'/>", 5,
        5, GREEN);
    LOOK("<style><![CDATA[ g > .a, .z { fill : #0f0 } svg svg rect{fill:#00f} ]]></style><g><rect class='a' width='100' height='100'/></g>",
        5, 5, GREEN);
    LOOK("<style>@media print{rect{fill:#00f}} /* } */ *{fill:#0f0} rect:hover{fill:#00f}</style><rect width='100' height='100'/>", 5, 5, GREEN);
    LOOK("<g fill='#0f0' color='#00f'><rect width='100' height='100' style='fill:inherit'/></g>", 5, 5,
        GREEN);
    LOOK("<g color='#0f0'><rect width='100' height='100' fill='currentColor'/></g>"
        "<path fill='red' d='M0 0h1v1z'/>", 5, 5, GREEN);
    LOOK("<rect x='.5in' width='1cm' height='100%' fill='#0f0'/>", 80, 95, GREEN);
    LOOK("<g font-size='20'><rect width='2em' height='30pt' fill='#0f0'/></g>", 39, 39, GREEN);
    RAW("\xef\xbb\xbf<?xml version='1.0'?><!DOCTYPE svg [<!ENTITY a '>'>]><s:svg xmlns:s='http://www.w3.org/2000/svg' viewBox='0 0 100 100'>"
        "<!-- > --><s:path d='M0&#32;0h1&#x30;0v100H0z' s:fill='&#35;0f0'/></s:svg>", 50, 50, GREEN);
}

static char *repeat(const char *start, const char *part, unsigned times, const char *end, size_t *bytes) {
    const size_t a = strlen(start), b = strlen(part), c = strlen(end);
    char *text = malloc(*bytes = a + b * times + c);
    if (!text) abort();
    memcpy(text, start, a);
    for (unsigned i = 0; i < times; ++i) memcpy(text + a + b * i, part, b);
    memcpy(text + a + b * times, end, c);
    return text;
}

static void photo(void) {
    size_t bytes;
    char *text = repeat(HEAD "<image width='100' height='100' href='data:image/jpeg;base64,/9j/4Twg", "AAAA",
        5130, "/9sAQwD//////////////////////////////////////////////////////////////////////////////////////8AACwgAAQABAQERAP/E"
        "ABQAAQAAAAAAAAAAAAAAAAAAAAP/xAAUEAEAAAAAAAAAAAAAAAAAAAAA/9oACAEBAAA/ADf/2Q=='/></svg>", &bytes);
    look(__LINE__, text, bytes, 50, 50, 0x000000ff);
    free(text);
}

static const VvPicture *shown(const char *body, VividKey key) {
    return vv_picture(ui, vivid_svg(ui, key, body, strlen(body), 100, 100));
}

static void images(void) {
    photo();
    CHECK(shown(HEAD "<rect width='9' height='9'/><path stroke='currentColor' d='M0 0h9'/></svg>", 2)->mask);
    CHECK(shown(HEAD "<mask id='m'><rect width='9' height='9' fill='#fff'/></mask><rect mask='url(#m)' width='9' height='9'/></svg>",
        3)->mask);
    CHECK(!shown(HEAD "<rect width='9' height='9' fill='#000'/></svg>", 4)->mask);
    const VividImage a = vivid_svg(ui, 5, HEAD BOX "</svg>", sizeof(HEAD BOX "</svg>") - 1, 20, 20),
        b = vivid_svg(ui, 5, NULL, 0, 20, 20);
    CHECK(a.index && a.index == b.index && a.generation == b.generation);
    vivid_image_drop(ui, 5);
    CHECK(!vivid_svg(ui, 5, NULL, 0, 20, 20).index);
    static const char *const outside[] = {"/etc/hosts", "file:///etc/hosts", "http://localhost/a.png",
        "a.png", "data:,", "data:image/png;base64", "data:image/png;base64,AAAA"};
    for (unsigned i = 0; i < sizeof(outside) / sizeof(*outside); ++i) {
        char text[400];
        const int n = snprintf(text, sizeof(text), HEAD "<image width='99' height='99' href='%s'/></svg>",
            outside[i]);
        CHECK(pixel(text, (size_t)n, 50, 50) == 0);
    }
    static const char *const broken[] = {"", " ", "<svg", "<svg>", "<g></g>", "text", HEAD "<g a=",
        HEAD "<g a='", HEAD "<!--", HEAD "<![CDATA[", "<!DOCTYPE [", "<?", "</svg>"};
    for (unsigned i = 0; i < sizeof(broken) / sizeof(*broken); ++i)
        CHECK(!vivid_svg(ui, 6, broken[i], strlen(broken[i]), 100, 100).index);
}

static double limit;

static void hostile(const char *name, const char *start, const char *part, unsigned times, const char *end) {
    size_t bytes;
    char *text = repeat(start, part, times, end, &bytes);
    double seconds = INFINITY;
    /* Windows counts the time that a computer sleeps, too, so a slow one gets another try. */
    for (unsigned tries = 0; tries < 3 && seconds > limit; ++tries) {
        const clock_t from = clock();
        vivid_svg(ui, 7, text, bytes, 2046, 2046);
        seconds = (double)(clock() - from) / CLOCKS_PER_SEC;
        vivid_image_drop(ui, 7);
    }
    if (seconds > limit) fprintf(stderr, "%s took %.2f seconds, and may take %.2f\n", name, seconds, limit);
    CHECK(seconds <= limit);
    free(text);
}

static void limits(void) {
    limit = 1.5 * SLOW * pace();
#define FULL "<rect width='100' height='100' fill='#f00' fill-opacity='.5'/>"
    hostile("rectangles", HEAD, FULL, 20000, "</svg>");
    hostile("strokes", HEAD,
        "<circle cx='50' cy='50' r='50' stroke='red' stroke-width='30' stroke-dasharray='.01'/>", 20000,
        "</svg>");
    hostile("gradients",
        HEAD "<radialGradient id='g' fx='.1' spreadMethod='repeat' r='.01'>" TWO "</radialGradient>",
        "<rect width='100' height='100' fill='url(#g)'/>", 20000, "</svg>");
    hostile("patterns", HEAD "<pattern id='g' width='.01' height='.01'>" FULL "</pattern>",
        "<rect width='100' height='100' fill='url(#g)'/>", 20000, "</svg>");
    hostile("masks", HEAD "<mask id='g'>" FULL "</mask>", "<g mask='url(#g)'>" FULL "</g>", 20000, "</svg>");
    hostile("clips", HEAD "<clipPath id='g'>" FULL "</clipPath>",
        "<g clip-path='url(#g)'>" FULL "</g>", 20000, "</svg>");
    hostile("layers", HEAD, "<g opacity='.5'>" FULL, 20000, "</svg>");
    hostile("points", HEAD "<path d='M0 0", "L0 100 100 0 3 99 98 1", 60000, "'/></svg>");
    hostile("pictures", HEAD, "<image width='100' height='100' href='data:image/png;base64," PNG "'/>", 20000,
        "</svg>");
#define DAMAGED "<image id='i' width='1' height='1' href='data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAAB4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHh4'/>"
    hostile("damaged pictures", HEAD, DAMAGED, 20000, "</svg>");
    hostile("one damaged picture", HEAD DAMAGED, "<use href='#i'/>", 100000, "</svg>");
    hostile("elements", HEAD, "<g>", 400000, "</svg>");
    hostile("rules", HEAD "<style>", ".a .b .c g rect,.a .b .c .d,rect{fill:red}", 20000,
        "</style><g class='a b c d'>" FULL "</g></svg>");
    char laughs[4000] = HEAD "<g id='l0'>" FULL "</g>";
    for (unsigned i = 1; i < 20; ++i) {
        const size_t n = strlen(laughs);
        snprintf(laughs + n, sizeof(laughs) - n, "<g id='l%u'>%s", i, "");
        for (unsigned k = 0; k < 5; ++k) {
            const size_t m = strlen(laughs);
            snprintf(laughs + m, sizeof(laughs) - m, "<use href='#l%u'/>", i - 1);
        }
        strcat(laughs, "</g>");
    }
    hostile("use", laughs, "", 0, "</svg>");
    LOOK("<g id='a'><use href='#a'/><use href='#b'/></g><g id='b'><use href='#a'/></g><mask id='m' mask='url(#m)'><g mask='url(#m)'>" BOX "</g></mask>"
         "<clipPath id='c' clip-path='url(#c)'><rect width='9' height='9' clip-path='url(#c)'/></clipPath><g mask='url(#m)' clip-path='url(#c)'>" BOX "</g>"
         "<linearGradient id='x' href='#y'/><linearGradient id='y' href='#x'/><rect width='9' height='9' fill='url(#x)'/><rect y='50' width='50' height='50' fill='#0f0'/>",
             25, 75, GREEN);
    LOOK("<rect width='1e38' height='1e38' transform='scale(1e30) translate(1e38)'/><path stroke='red' stroke-width='1e30' d='M1e30 0L-1e30 nan'/>"
         "<circle r='1e300'/><rect y='50' width='50' height='50' fill='#0f0' transform='matrix(1 0 0 1 0 0)'/>",
             25, 75, GREEN);
}

static void unreadable(void) {
    size_t bytes;
    char *text = repeat(HEAD, "<g x='1' y='2'>", 50000, "", &bytes);
    CHECK(!vivid_svg(ui, 9, text, bytes, 40, 40).index);
    const clock_t from = clock();
    unsigned shown = 0;
    for (unsigned i = 0; i < 2000; ++i) shown += vivid_svg(ui, 9, text, bytes, 40 + i % 100, 40).index != 0;
    CHECK(!shown);
    CHECK((double)(clock() - from) / CLOCKS_PER_SEC <= .1 * SLOW);
    CHECK(vivid_image_drop(ui, 9));
    static const char whole[] = HEAD BOX "</svg>";
    CHECK(vivid_svg(ui, 9, whole, sizeof(whole) - 1, 40, 40).index);
    CHECK(vivid_image_drop(ui, 9));
    free(text);
}

int main(void) {
    ui = vivid_create(&(VividApp){.view = view}, NULL);
    if (!ui) return 1;
    strokes();
    outlines();
    paints();
    structure();
    styles();
    images();
    limits();
    unreadable();
    vivid_destroy(ui);
    return REPORT("svg");
}
