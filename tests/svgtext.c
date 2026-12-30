#include "blocks.h"
#include "pace.h"
#include "../src/paint/svg/letter/letter.h"

#define HEAD "<svg xmlns='http://www.w3.org/2000/svg' xmlns:xlink='http://www.w3.org/1999/xlink' viewBox='0 0 100 100' font-family='Blocks' font-size='20' fill='#f00'>"
#define LOOK(body, x, y, color) look(__LINE__, HEAD body "</svg>", x, y, color)
#define TEXT(more, body, x, y, color) LOOK("<text x='10' y='50' " more ">" body "</text>", x, y, color)
#define RED 0xff0000ff
#define GREEN 0x00ff00ff
#define BLUE 0x0000ffff

static Vivid *ui;
static uint64_t serial;
static void view(Vivid *window, const void *state) { (void)window; (void)state; }

static const uint8_t *pixels(const VvPicture *p) {
    return p->pixels ? p->pixels : ui->hub->textures[p->slot].pixels;
}

static void look(int line, const char *svg, unsigned x, unsigned y, uint32_t wanted) {
    const VividKey key = vivid_indexkey(1, ++serial);
    const VvPicture *p = vv_picture(ui, vivid_svg(ui, key, svg, strlen(svg), 100, 100));
    uint32_t color = 0xdeadbeef;
    if (p) {
        const uint8_t *from = pixels(p);
        const size_t at = (size_t)y * 100 + x;
        color = p->mask ? from[at] : (uint32_t)from[at * 4] << 24 | (uint32_t)from[at * 4 + 1] << 16 |
            (uint32_t)from[at * 4 + 2] << 8 | from[at * 4 + 3];
    }
    vivid_image_drop(ui, key);
    bool same = true;
    for (unsigned i = 0; i < 32; i += 8) same &= abs((int)(color >> i & 255) - (int)(wanted >> i & 255)) <= 4;
    vv_checks++;
    if (same) return;
    vv_failures++;
    fprintf(stderr, "%s:%d: %08x at %u, %u, and not %08x\n", __FILE__, line, (unsigned)color,
        x, y, (unsigned)wanted);
}

static void places(void) {
    TEXT("", "a", 11, 48, RED);
    TEXT("", "a", 28, 35, RED);
    TEXT("", "a", 8, 42, 0);
    TEXT("", "a", 32, 42, 0);
    TEXT("", "a", 20, 32, 0);
    TEXT("", "a", 20, 51, 0);
    TEXT("", "ai", 38, 42, RED);
    TEXT("", "ai", 42, 42, 0);
    TEXT("text-anchor='middle'", "a", 1, 42, RED);
    TEXT("text-anchor='middle'", "a", 21, 42, 0);
    LOOK("<text x='50%' y='5em' text-anchor='end'>ab</text>", 12, 98, RED);
    LOOK("<text x='50%' y='50' direction='rtl'>a</text>", 32, 48, RED);
    TEXT("dx='5 10' dy='0 10'", "ab", 42, 42, 0);
    TEXT("dx='5 10' dy='0 10'", "ab", 47, 58, RED);
    LOOK("<text x='10 70' y='50 90'>abc</text>", 12, 48, RED);
    LOOK("<text x='10 70' y='50 90'>abc</text>", 72, 88, RED);
    LOOK("<text x='10 70' y='50 90'>abc</text>", 95, 88, RED);
    TEXT("rotate='90'", "a", 12, 52, RED);
    TEXT("rotate='90'", "a", 12, 48, 0);
    TEXT("rotate='90 0'", "ab", 32, 48, RED);
    TEXT("rotate='90'", "ab", 32, 52, RED);
    TEXT("letter-spacing='5'", "ab", 32, 42, 0);
    TEXT("letter-spacing='5'", "ab", 53, 42, RED);
    TEXT("word-spacing='10'", "a b", 47, 42, 0);
    TEXT("word-spacing='10'", "a b", 52, 42, RED);
    TEXT("textLength='60'", "ab", 45, 42, 0);
    TEXT("textLength='60'", "ab", 68, 42, RED);
    TEXT("textLength='60' lengthAdjust='spacingAndGlyphs'", "ab", 45, 42, RED);
    TEXT("textLength='60' lengthAdjust='spacingAndGlyphs'", "ab", 72, 42, 0);
    TEXT("transform='translate(0 20)'", "a", 20, 68, RED);
    TEXT("writing-mode='tb'", "a", 6, 60, RED);
    TEXT("writing-mode='tb'", "a", 6, 48, 0);
    TEXT("writing-mode='tb'", "ab", 6, 88, RED);
}

static void spaces(void) {
    TEXT("", " \n a \t b ", 42, 42, RED);
    TEXT("", " \n a \t b ", 35, 42, 0);
    TEXT("", " \n a \t b ", 62, 42, 0);
    TEXT("text-anchor='end'", " a ", 8, 42, RED);
    TEXT("", "a <tspan> b</tspan>", 42, 42, RED);
    TEXT("", "a<tspan> </tspan>\n<tspan>b</tspan>", 42, 42, RED);
    TEXT("xml:space='preserve'", "a  b", 47, 42, 0);
    TEXT("xml:space='preserve'", "a  b", 52, 42, RED);
    TEXT("style='white-space:pre'", "a  b", 47, 42, 0);
    LOOK("<g xml:space='preserve'><text x='10' y='50'> a</text></g>", 15, 42, 0);
    LOOK("<g xml:space='preserve'><text x='10' y='50' xml:space='default'> a</text></g>", 15, 42, RED);
    TEXT("", "&#97;<![CDATA[b]]><!-- cc -->", 48, 42, RED);
    TEXT("", "&#97;<![CDATA[b]]><!-- cc -->", 52, 42, 0);
}

static void styles(void) {
    TEXT("", "a<tspan fill='#0f0'>b</tspan>", 40, 42, GREEN);
    TEXT("", "a<tspan dy='20'>b</tspan>c", 60, 62, RED);
    TEXT("", "a<tspan x='10' y='90' fill='#0f0'>b</tspan>", 12, 88, GREEN);
    TEXT("", "a<tspan font-size='40'>b</tspan>", 40, 22, RED);
    TEXT("", "a<tspan visibility='hidden'>b</tspan>c", 40, 42, 0);
    TEXT("", "a<tspan visibility='hidden'>b</tspan>c", 52, 42, RED);
    TEXT("", "a<tspan display='none'>b</tspan>c", 48, 42, RED);
    TEXT("", "a<tspan display='none'>b</tspan>c", 52, 42, 0);
    TEXT("", "a<a href='x' fill='#0f0'>b</a>", 40, 42, GREEN);
    TEXT("", "a<g>b</g>c", 48, 42, RED);
    TEXT("", "a<g>b</g>c", 52, 42, 0);
    LOOK("<defs><text id='t'>b<tspan>c</tspan></text></defs><text x='10' y='50'>a<tref xlink:href='#t' fill='#0f0'/></text>",
        68, 42, GREEN);
    LOOK("<style>text{font:italic bold 40px/1.5 Blocks,serif}</style><text x='10' y='50'>a</text>", 48, 20,
        RED);
    LOOK("<style>text>tspan{fill:#0f0}</style><text x='10' y='50'>a<tspan>b</tspan></text>", 40, 42, GREEN);
    LOOK("<style>tspan:first-child{fill:#0f0}</style><text x='10' y='50'>a<tspan>b</tspan></text>", 40, 42,
        GREEN);
    LOOK("<style>tspan+tspan{fill:#0f0}</style><text x='10' y='50'><tspan>a</tspan> <tspan>b</tspan></text>",
        50, 42, GREEN);
    LOOK("<text x='10' y='50' font-family='No Such Font, Blocks'>a</text>", 28, 35, RED);
    LOOK("<text x='10' y='50' stroke='#0f0' stroke-width='4'>a</text>", 9, 42, GREEN);
    LOOK("<text x='10' y='50' fill='none' stroke='#0f0' stroke-width='4'>a</text>", 20, 42, 0);
    LOOK("<text x='10' y='50' letter-spacing='-10' opacity='.5'>ab</text>", 25, 42, 0x80000080);
    LOOK("<text x='10' y='50' fill='none'>a</text>", 20, 42, 0);
}

static void lines(void) {
    TEXT("text-decoration='underline'", "a b", 35, 51, RED);
    TEXT("text-decoration='underline'", "a b", 35, 45, 0);
    TEXT("text-decoration='overline'", "a b", 35, 34, RED);
    TEXT("text-decoration='line-through'", "a b", 35, 43, RED);
    TEXT("text-decoration='underline overline'", "a b", 35, 34, RED);
    TEXT("text-decoration='underline'", "<tspan fill='#0f0'>a b</tspan>", 35, 51, RED);
    TEXT("", "a<tspan fill='#0f0' text-decoration='underline'> b</tspan>", 35, 51, GREEN);
    TEXT("", "a<tspan fill='#0f0' text-decoration='underline'> b</tspan>", 20, 51, 0);
    LOOK("<g text-decoration='underline'><text x='10' y='50'>a b</text></g>", 35, 51, RED);
}

static void baselines(void) {
    TEXT("dominant-baseline='middle'", "a", 20, 53, RED);
    TEXT("dominant-baseline='middle'", "a", 20, 37, 0);
    TEXT("dominant-baseline='central'", "a", 20, 54, RED);
    TEXT("dominant-baseline='hanging'", "a", 20, 61, RED);
    TEXT("dominant-baseline='text-before-edge'", "a", 20, 64, RED);
    TEXT("dominant-baseline='text-after-edge'", "a", 20, 48, 0);
    TEXT("", "a<tspan alignment-baseline='middle'>b</tspan>", 40, 53, RED);
    TEXT("", "a<tspan baseline-shift='10'>b</tspan>", 40, 26, RED);
    TEXT("", "a<tspan baseline-shift='-50%'>b</tspan>", 40, 58, RED);
    TEXT("", "a<tspan baseline-shift='super'>b</tspan>", 40, 28, RED);
    TEXT("", "a<tspan baseline-shift='super'>b</tspan>", 40, 44, 0);
    TEXT("", "a<tspan baseline-shift='sub'>b</tspan>", 40, 51, RED);
}

#define ALONG(d, path, body, x, y, color) LOOK("<defs><path id='p' d='" d "'/></defs><text><textPath href='#p' " path ">" body "</textPath></text>", x, y, color)
static void paths(void) {
    ALONG("M10 50H90", "", "ab", 48, 42, RED);
    ALONG("M10 50H90", "startOffset='50%'", "a", 48, 42, 0);
    ALONG("M10 50H90", "startOffset='50%'", "a", 52, 42, RED);
    ALONG("M10 50H90", "startOffset='40' text-anchor='middle'", "a", 42, 42, RED);
    ALONG("M10 50H35", "", "abc", 45, 42, 0);
    ALONG("M10 50H35", "", "abc", 28, 42, RED);
    ALONG("M50 10V90", "", "a", 64, 20, RED);
    ALONG("M50 10V90", "", "a", 48, 20, 0);
    ALONG("M10 50H90", "", "a<tspan dy='10'>b</tspan>", 40, 58, RED);
    LOOK("<defs><path id='p' d='M10 50H90'/></defs><text x='5' dy='10'><textPath href='#p'>a</textPath></text>",
        16, 58, RED);
    LOOK("<defs><circle id='p' cx='50' cy='50' r='30'/></defs><text><textPath href='#p'>abcde</textPath></text>",
        84, 58, RED);
    LOOK("<text x='10' y='50'>a<textPath href='#none'>b</textPath></text>", 20, 42, RED);
}

#define TWO "<stop stop-color='#f00'/><stop offset='1' stop-color='#00f'/>"
static void paints(void) {
    LOOK("<linearGradient id='g'>" TWO "</linearGradient><text x='10' y='50' fill='url(#g)'>a<tspan>b</tspan></text>",
        11, 42, 0xf90006ff);
    LOOK("<linearGradient id='g'>" TWO "</linearGradient><text x='10' y='50' fill='url(#g)'>a<tspan>b</tspan></text>",
        48, 42, 0x0a00f5ff);
    LOOK("<clipPath id='c'><text x='10' y='50'>a</text></clipPath><rect width='100' height='100' fill='#0f0' clip-path='url(#c)'/>",
        20, 42, GREEN);
    LOOK("<clipPath id='c'><text x='10' y='50'>a</text></clipPath><rect width='100' height='100' fill='#0f0' clip-path='url(#c)'/>",
        35, 42, 0);
    LOOK("<mask id='c'><text x='10' y='50' fill='#fff'>a</text></mask><rect width='100' height='100' fill='#0f0' mask='url(#c)'/>",
        20, 42, GREEN);
    LOOK("<pattern id='c' width='50' height='50' patternUnits='userSpaceOnUse'><text y='20' fill='#0f0'>a</text></pattern><rect width='100' height='100' fill='url(#c)'/>",
        60, 60, GREEN);
    LOOK("<defs><text id='t'>a</text></defs><use href='#t' x='50' y='50' fill='#0f0'/>", 60, 42, GREEN);
    static const char plain[] =
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 9 9'><text y='9'>a</text></svg>";
    const VvPicture *p = vv_picture(ui, vivid_svg(ui, 5, plain, sizeof(plain) - 1, 9, 9));
    CHECK(p && p->mask);
}

static double limit;
static void hostile(const char *name, const char *start, const char *part, unsigned times, const char *end) {
    const size_t a = strlen(start), b = strlen(part), c = strlen(end), bytes = a + b * times + c;
    char *text = malloc(bytes);
    if (!text) return;
    memcpy(text, start, a);
    for (unsigned i = 0; i < times; ++i) memcpy(text + a + b * i, part, b);
    memcpy(text + a + b * times, end, c);
    const clock_t from = clock();
    vivid_svg(ui, 7, text, bytes, 2046, 2046);
    const double seconds = (double)(clock() - from) / CLOCKS_PER_SEC;
    vivid_image_drop(ui, 7);
    if (seconds > limit) fprintf(stderr, "%s took %.2f seconds, and may take %.2f\n", name, seconds, limit);
    CHECK(seconds <= limit);
    free(text);
}

static void limits(void) {
    limit = 1.5 * SLOW * pace();
    hostile("words", HEAD "<text>", "word ", 200000, "</text></svg>");
    hostile("spans", HEAD "<text>", "<tspan font-size='3' fill='red'>a</tspan>", 50000, "</text></svg>");
    hostile("deep spans", HEAD "<text>", "<tspan text-decoration='underline' baseline-shift='super'>a",
        50000, "</text></svg>");
    hostile("unknown fonts", HEAD,
        "<text font-family='a1,b2,c3,d4,e5,f6'>a</text><text font-family='z1,b2,c3,d4,e5,f6'>a</text>", 20000,
        "</svg>");
    hostile("marks", HEAD "<text>", "e\xcc\x81\xcc\x82\xcc\x83", 60000, "</text></svg>");
    hostile("scripts", HEAD "<text>", "a\xe0\xa4\xa8\xe0\xa5\x8d\xe6\x97\xa5\xd8\xb9",
        60000, "</text></svg>");
    hostile("positions", HEAD "<text x='", "1 ", 200000,
        "'>abcabcabcabcabcabcabcabcabcabcabcabcabcabcabcabcabcabcabc</text></svg>");
    hostile("paths", HEAD "<path id='p' d='M0 0C100 0 0 100 100 100'/><text>",
        "<textPath href='#p'>a</textPath>b", 50000, "</text></svg>");
    hostile("references", HEAD "<text id='t'>", "<tref href='#t'/>a", 50000, "</text></svg>");
    hostile("large letters",
        HEAD "<text font-size='900' y='90' stroke='#0f0' stroke-dasharray='1' text-decoration='underline'>",
        "@", 20000, "</text></svg>");
    hostile("lines", HEAD "<text rotate='7' text-decoration='underline overline line-through'>", "a",
        200000, "</text></svg>");
    struct VvDrawnFonts *d = ui->hub->drawn_fonts;
    const unsigned before = d->count;
    CHECK(before && before < VV_DRAWN_FACES);
    d->count = VV_DRAWN_FACES;
    TEXT("", "a", 28, 35, RED);
    TEXT("font-weight='900' font-family='monospace' fill='none' stroke='#0f0' stroke-width='30'", "M", 15, 45,
        GREEN);
    CHECK(d->count <= VV_DRAWN_FACES + 1);
    d->count = before;
}

static void split(void) {
    static const char svg[] =
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><text x='%u' y='60' font-size='24' font-family='sans-serif'>%s</text></svg>";
    unsigned ink[3] = {0};
    static const char *const parts[] = {"\xe0\xae\x95\xe0\xaf\x8a", "\xe0\xae\x95",
        "\xe0\xaf\x86\xe0\xae\xbe"};
    for (unsigned i = 0; i < 3; ++i) {
        char text[300];
        const int n = snprintf(text, sizeof(text), svg, 10u, parts[i]);
        const VvPicture *p = vv_picture(ui, vivid_svg(ui, 3, text, (size_t)n, 100, 100));
        for (unsigned k = 0; p && p->mask && k < 10000; ++k) ink[i] += pixels(p)[k];
        vivid_image_drop(ui, 3);
    }
    CHECK(ink[1] && ink[0] > ink[1] * 1.7);
}

static void late(void) {
    static const char svg[] =
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><text x='10' y='50' font-size='50' font-family='Blocks'>i</text></svg>";
    const VvPicture *before = vv_picture(ui, vivid_svg(ui, 1, svg, sizeof(svg) - 1, 100, 100));
    CHECK(before && before->mask && pixels(before)[40 * 100 + 11] < 200);
    CHECK(blocks_add(ui) && vivid_font_exists(ui, "Blocks"));
    vivid_image_drop(ui, 1);
    const VvPicture *after = vv_picture(ui, vivid_svg(ui, 1, svg, sizeof(svg) - 1, 100, 100));
    CHECK(after && after->mask && pixels(after)[40 * 100 + 11] > 250);
}

int main(void) {
    ui = vivid_create(&(VividApp){.title = "Text", .view = view}, NULL);
    if (!ui) return 1;
    late();
    places();
    spaces();
    styles();
    lines();
    baselines();
    paths();
    paints();
    split();
    limits();
    vivid_destroy(ui);
    return REPORT("SVG text");
}
