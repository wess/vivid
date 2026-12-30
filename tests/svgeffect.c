#include "check.h"
#include "pace.h"
#include "../src/internal.h"

#define HEAD "<svg xmlns='http://www.w3.org/2000/svg' xmlns:xlink='http://www.w3.org/1999/xlink' viewBox='0 0 100 100'>"
#define LOOK(body, x, y, color) look(__LINE__, HEAD body "</svg>", x, y, color)
#define ALL "width='100' height='100'"
#define BOX "<rect x='20' y='20' width='40' height='40' fill='#f00' "
#define RED 0xff0000ff
#define GREEN 0x00ff00ff
#define BLUE 0x0000ffff
#define BLACK 0x000000ff
#define WHITE 0xffffffff

static Vivid *ui;
static uint64_t serial;
static void view(Vivid *window, const void *state) { (void)window; (void)state; }

static uint32_t pixel(const char *svg, unsigned x, unsigned y) {
    const VividKey key = vivid_indexkey(1, ++serial);
    const VvPicture *p = vv_picture(ui, vivid_svg(ui, key, svg, strlen(svg), 100, 100));
    uint32_t color = 0xdeadbeef;
    if (p) {
        const uint8_t *from = p->pixels ? p->pixels : ui->hub->textures[p->slot].pixels;
        const size_t at = (size_t)y * 100 + x;
        color = p->mask ? from[at] : (uint32_t)from[at * 4] << 24 | (uint32_t)from[at * 4 + 1] << 16 |
            (uint32_t)from[at * 4 + 2] << 8 | from[at * 4 + 3];
    }
    vivid_image_drop(ui, key);
    return color;
}

static void look(int line, const char *svg, unsigned x, unsigned y, uint32_t wanted) {
    const uint32_t color = pixel(svg, x, y);
    bool same = true;
    for (unsigned i = 0; i < 32; i += 8) same &= abs((int)(color >> i & 255) - (int)(wanted >> i & 255)) <= 4;
    vv_checks++;
    if (same) return;
    vv_failures++;
    fprintf(stderr, "%s:%d: %08x at %u, %u, and not %08x\n", __FILE__, line, (unsigned)color,
        x, y, (unsigned)wanted);
}

static void markers(void) {
#define MARK(more, body) "<marker id='m' markerWidth='10' markerHeight='10' " more ">" body "</marker>"
#define SQUARE "<rect width='10' height='10' fill='#0f0'/>"
#define USER "markerUnits='userSpaceOnUse' "
#define ROUTE(more) "<path d='M20 50H60V80' fill='none' " more "/>"
    LOOK(MARK(USER, SQUARE) ROUTE("marker-start='url(#m)'"), 28, 58, GREEN);
    LOOK(MARK(USER, SQUARE) ROUTE("marker-start='url(#m)'"), 65, 55, 0);
    LOOK(MARK(USER, SQUARE) ROUTE("marker-mid='url(#m)'"), 65, 55, GREEN);
    LOOK(MARK(USER, SQUARE) ROUTE("marker-end='url(#m)'"), 65, 85, GREEN);
    LOOK(MARK(USER, SQUARE) ROUTE("style='marker:url(#m)'"), 65, 85, GREEN);
    LOOK(MARK(USER, SQUARE) ROUTE("marker='url(#m)'"), 65, 85, 0);
    LOOK(MARK("", SQUARE) ROUTE("marker-start='url(#m)' stroke-width='3'"), 45, 75, GREEN);
    LOOK(MARK(USER "refX='10' refY='5'", SQUARE) ROUTE("marker-start='url(#m)'"), 12, 47, GREEN);
    LOOK(MARK(USER "orient='90'", SQUARE) ROUTE("marker-start='url(#m)'"), 12, 58, GREEN);
    LOOK(MARK(USER "orient='auto'", SQUARE) ROUTE("marker-end='url(#m)'"), 52, 88, GREEN);
    LOOK(MARK(USER "orient='auto-start-reverse'", SQUARE) ROUTE("marker-start='url(#m)'"), 12, 42, GREEN);
    LOOK(MARK(USER "viewBox='0 0 40 40'", SQUARE) ROUTE("marker-start='url(#m)'"), 24, 54, 0);
    LOOK(MARK(USER, "<rect width='30' height='30' fill='#0f0'/>") ROUTE("marker-start='url(#m)'"), 35, 55, 0);
    LOOK(MARK(USER "overflow='visible'",
        "<rect width='30' height='30' fill='#0f0'/>") ROUTE("marker-start='url(#m)'"), 35, 55, GREEN);
    LOOK(MARK(USER,
        "<rect width='10' height='10' fill='context-stroke'/>") ROUTE("marker-start='url(#m)' stroke='#00f'"),
        28, 58, BLUE);
#define FILLED(order) MARK(USER, SQUARE) "<path d='M20 20H80V80H20Z' fill='#f00' stroke='#00f' stroke-width='10' marker-start='url(#m)' paint-order='" order "'/>"
    LOOK(FILLED("normal"), 22, 22, GREEN);
    LOOK(FILLED("markers"), 22, 22, BLUE);
    LOOK(FILLED("fill markers"), 28, 28, GREEN);
    LOOK(FILLED("fill markers"), 22, 22, BLUE);
    LOOK(FILLED("stroke markers"), 28, 28, RED);
}

static void modes(void) {
    static const struct { const char *name; uint32_t color; } all[] = {
        {"normal", 0x3296faff}, {"multiply", 0x273b31ff}, {"screen", 0xd3bffbff}, {"overlay", 0xa67662ff},
            {"darken", 0x326432ff}, {"lighten", 0xc896faff}, {"color-dodge", 0xf9f3ffff}, {"color-burn",
            0x00002eff}, {"hard-light", 0x4e7ff6ff}, {"soft-light", 0xaf6b70ff}, {"difference", 0x9632c8ff},
            {"exclusion", 0xac84caff}, {"hue", 0x408bd6ff}, {"saturation", 0xe15c19ff}, {"color", 0x2b90f4ff},
            {"luminosity", 0xcf6b39ff}};
    char svg[900];
    for (unsigned i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        snprintf(svg, sizeof(svg),
            HEAD "<rect " ALL " fill='#c86432'/><rect " ALL " fill='#3296fa' style='mix-blend-mode:%s'/></svg>",
            all[i].name);
        look(__LINE__, svg, 50, 50, all[i].color);
    }
#define UNDER "<rect " ALL " fill='#ff0'/>"
#define OVER "<rect " ALL " fill='#0ff' style='mix-blend-mode:multiply'/>"
    LOOK(UNDER "<g>" OVER "</g>", 50, 50, GREEN);
    LOOK(UNDER "<g style='isolation:isolate'>" OVER "</g>", 50, 50, 0x00ffffff);
    LOOK(UNDER "<g opacity='.999'>" OVER "</g>", 50, 50, 0x00ffffff);
    LOOK(UNDER "<g filter='none' clip-path='none'>" OVER "</g>", 50, 50, GREEN);
}

#define FILTER(more, body) "<filter id='f' x='0' y='0' width='1' height='1' color-interpolation-filters='sRGB' " more ">" body "</filter>"
#define WIDE "filterUnits='userSpaceOnUse' x='0' y='0' width='100' height='100'"
#define USERS(body) "<filter id='f' " WIDE " color-interpolation-filters='sRGB'>" body "</filter>" BOX "filter='url(#f)'/>"
#define FLOOD(color, name) "<feFlood flood-color='" color "' result='" name "'/>"
#define HALVES "values='.5 0 0 0 0  0 .5 0 0 0  0 0 .5 0 0  0 0 0 1 0'"

static void primitives(void) {
    LOOK(USERS("<feGaussianBlur stdDeviation='5'/>"), 40, 40, RED);
    LOOK(USERS("<feGaussianBlur stdDeviation='5'/>"), 60, 40, 0x76000076);
    LOOK(USERS("<feGaussianBlur stdDeviation='9 0'/>"), 40, 62, 0);
    LOOK(USERS("<feOffset dx='30' dy='-10'/>"), 85, 15, RED);
    LOOK(USERS("<feOffset dx='30' in='SourceAlpha'/>"), 85, 25, BLACK);
    LOOK(USERS(FLOOD("#0f0",
        "a") "<feMerge><feMergeNode in='a'/><feMergeNode in='SourceGraphic'/></feMerge>"), 5, 5, GREEN);
    LOOK(USERS(FLOOD("#0f0",
        "a") "<feMerge><feMergeNode in='a'/><feMergeNode in='SourceGraphic'/></feMerge>"), 30, 30, RED);
    LOOK(USERS("<feFlood flood-color='#0f0' flood-opacity='.5' x='70' y='70' width='10' height='10'/>"), 75,
        75, 0x00800080);
    LOOK(USERS("<feFlood flood-color='#0f0' x='70' y='70' width='10' height='10'/><feTile/>"), 5, 5, GREEN);
#define JOIN(kind) USERS(FLOOD("#0f0", "a") "<feComposite operator='" kind "' in='a' in2='SourceGraphic'/>")
    LOOK(JOIN("in"), 30, 30, GREEN);
    LOOK(JOIN("in"), 5, 5, 0);
    LOOK(JOIN("out"), 5, 5, GREEN);
    LOOK(JOIN("out"), 30, 30, 0);
    LOOK(JOIN("atop"), 5, 5, 0);
    LOOK(JOIN("xor"), 5, 5, GREEN);
    LOOK(JOIN("arithmetic' k2='.5' k3='.5"), 30, 30, 0x808000ff);
    LOOK(USERS(FLOOD("#0f0", "a") "<feBlend mode='screen' in2='SourceGraphic'/>"), 30, 30, 0xffff00ff);
    LOOK(USERS("<feColorMatrix values='0 0 0 0 0  1 0 0 0 0  0 0 0 0 0  0 0 0 1 0'/>"), 30, 30, GREEN);
    LOOK(USERS("<feColorMatrix type='saturate' values='0'/>"), 30, 30, 0x363636ff);
    LOOK(USERS("<feColorMatrix type='luminanceToAlpha'/>"), 30, 30, 0x00000036);
    LOOK(USERS("<feComponentTransfer><feFuncR type='table' tableValues='1 0'/><feFuncB type='linear' intercept='1'/></feComponentTransfer>"),
        30, 30, BLUE);
    LOOK(USERS("<feComponentTransfer><feFuncG type='gamma' amplitude='1' offset='.5'/><feFuncR type='discrete' tableValues='0 1 0'/></feComponentTransfer>"),
        30, 30, 0x008000ff);
    LOOK(USERS("<feMorphology operator='dilate' radius='5'/>"), 17, 17, RED);
    LOOK(USERS("<feMorphology radius='5'/>"), 22, 22, 0);
    LOOK(USERS("<feConvolveMatrix order='3' kernelMatrix='0 0 0 0 0 0 0 0 1' divisor='2'/>"), 40, 40,
        0x80000080);
    LOOK(USERS("<feConvolveMatrix order='3 1' kernelMatrix='1 1 1'/>"), 20, 40, 0xaa0000aa);
    LOOK(USERS(FLOOD("#fff",
        "a") "<feDisplacementMap in='SourceGraphic' in2='a' scale='40' xChannelSelector='R' yChannelSelector='G'/>"),
        5, 5, RED);
    LOOK(USERS("<feDropShadow dx='30' dy='0' stdDeviation='0' flood-color='#00f'/>"), 85, 30, BLUE);
    LOOK(USERS("<feDiffuseLighting><feDistantLight elevation='30'/></feDiffuseLighting>"), 40, 40,
        0x808080ff);
    LOOK(USERS("<feSpecularLighting specularConstant='.5' lighting-color='#0f0'><fePointLight x='40' y='40' z='100'/></feSpecularLighting>"),
        40, 40, 0x00800080);
    LOOK(USERS("<feDiffuseLighting><feSpotLight x='40' y='40' z='50' pointsAtX='40' pointsAtY='40' limitingConeAngle='10'/></feDiffuseLighting>"),
        80, 80, BLACK);
    LOOK("<rect id='r' width='10' height='10' fill='#00f'/>" USERS("<feImage xlink:href='#r' x='50' y='50'/>"),
        55, 55, BLUE);
    LOOK(USERS("<feTurbulence baseFrequency='0' type='fractalNoise'/>"), 40, 40, 0x40404080);
}

static void filters(void) {
#define MORE(units, body) "<filter id='f' " units ">" body "</filter>" BOX "filter='url(#f)'/>"
    LOOK(MORE("", "<feFlood flood-color='#0f0'/>"), 17, 17, GREEN);
    LOOK(MORE("", "<feFlood flood-color='#0f0'/>"), 14, 14, 0);
    LOOK(MORE("x='1' width='.5'", "<feFlood flood-color='#0f0'/>"), 75, 40, GREEN);
    LOOK(MORE("primitiveUnits='objectBoundingBox'", "<feOffset dx='.05'/>"), 61, 40, RED);
    LOOK(MORE("", ""), 40, 40, 0);
    LOOK(MORE("width='0'", "<feOffset/>"), 40, 40, 0);
    LOOK(BOX "filter='url(#none)'/>", 40, 40, 0);
    LOOK(BOX "filter='url(#none) blur(0)'/>", 40, 40, RED);
    LOOK(BOX "filter='nonsense(1)'/>", 40, 40, RED);
    LOOK("<rect id='f' width='1' height='1'/>" BOX "filter='url(#f)'/>", 40, 40, 0);
#define HALF(space) "<filter id='f' color-interpolation-filters='" space "'><feColorMatrix " HALVES "/></filter><rect " ALL " fill='#fff' filter='url(#f)'/>"
    LOOK(HALF("sRGB"), 50, 50, 0x808080ff);
    LOOK(HALF("linearRGB"), 50, 50, 0xbcbcbcff);
    LOOK(BOX "style='filter:drop-shadow(#00f 30px 0)'/>", 75, 40, BLUE);
    LOOK("<filter id='a' " WIDE "><feOffset dx='20'/></filter>" BOX "filter='url(#a) url(#a)'/>", 95, 40,
        RED);
#define LONE "<filter id='f' " WIDE "><feFlood flood-color='#0f0'/></filter>"
#define ASIDE "<filter id='o' filterUnits='userSpaceOnUse' x='-90' y='-90' width='9' height='9'><feOffset/></filter>"
    LOOK(LONE BOX "style='filter:blur(2px) url(#f)'/>", 40, 40, GREEN);
    LOOK(LONE BOX "style='filter:blur(2px) opacity(.5) url(#f) blur(0)'/>", 40, 40, GREEN);
    LOOK(ASIDE LONE BOX "filter='url(#o) url(#f)'/>", 40, 40, GREEN);
    LOOK(ASIDE "<filter id='g' " WIDE "><feFlood flood-color='#0f0'/><feMerge><feMergeNode/><feMergeNode in='SourceGraphic'/></feMerge></filter>"
         BOX "filter='url(#o) url(#g)'/>", 40, 40, GREEN);
    LOOK(ASIDE LONE BOX "filter='url(#f) url(#o)'/>", 40, 40, 0);
    static const struct { const char *text; uint32_t color; } functions[] = {
        {"brightness(50%)", 0x643219ff}, {"contrast(0)", 0x808080ff}, {"grayscale(1)", 0x767676ff},
            {"hue-rotate(180deg)", 0x2488baff}, {"invert(1)", 0x379bcdff}, {"opacity(.5)", 0x64321980},
            {"saturate(0)", 0x767676ff}, {"sepia(1)", 0xa59372ff}, {"blur(0)", 0xc86432ff},
            {"brightness(.5) brightness(2)", 0xc86432ff}};
    char svg[600];
    for (unsigned i = 0; i < sizeof(functions) / sizeof(*functions); ++i) {
        snprintf(svg, sizeof(svg), HEAD "<rect " ALL " fill='#c86432' style='filter:%s'/></svg>",
            functions[i].text);
        look(__LINE__, svg, 50, 50, functions[i].color);
    }
}

static void styles(void) {
#define RULE(selector) "<style>" selector "{fill:#0f0}</style><rect " ALL " fill='#f00' class='a b' lang='en-US' data-x='one two'/>"
    LOOK(RULE("[width]"), 50, 50, GREEN);
    LOOK(RULE("[width=\"100\"]"), 50, 50, GREEN);
    LOOK(RULE("[width=\"10\"]"), 50, 50, RED);
    LOOK(RULE("rect[data-x~='two']"), 50, 50, GREEN);
    LOOK(RULE("[lang|='en']"), 50, 50, GREEN);
    LOOK("<style>rect:first-child{fill:#0f0}</style><g><rect " ALL " fill='#f00'/></g>", 50, 50, GREEN);
    LOOK("<style>.b:first-child{fill:#0f0}</style><g/><rect class='b' " ALL " fill='#f00'/>", 50, 50, RED);
    LOOK("<rect width='50' height='50' fill='#f00' transform='rotate(180)' transform-origin='50 50'/>", 75,
        75, RED);
    LOOK("<rect width='50' height='50' fill='#f00' style='transform:scale(-1 1);transform-origin:center'/>",
        75, 25, RED);
    LOOK("<g id='g'><rect width='50' height='50' fill='context-fill' stroke='context-stroke' stroke-width='10'/></g><use href='#g' x='50' fill='#0f0' stroke='#00f'/>",
        75, 25, GREEN);
    LOOK("<g id='g'><rect width='50' height='50' fill='context-fill' stroke='context-stroke' stroke-width='10'/></g><use href='#g' x='50' fill='#0f0' stroke='#00f'/>",
        97, 25, BLUE);
    LOOK("<clipPath id='c'><rect width='20' height='20'/></clipPath><rect id='r' width='50' height='50' fill='#f00'/><use href='#r' x='50' y='50' fill='#0f0' clip-path='url(#c)'/>",
        55, 55, RED);
    LOOK("<path d='M10.4 0H50V99H10.4Z' fill='#f00' shape-rendering='crispEdges'/>", 10, 50, RED);
    LOOK("<rect " ALL " fill='#f00' requiredExtensions='x'/>", 50, 50, 0);
    LOOK("<switch><rect " ALL " fill='#f00' systemLanguage='xx'/><rect " ALL " fill='#0f0' systemLanguage='en'/></switch>",
        50, 50, GREEN);
    LOOK("<image " ALL " href='data:image/svg+xml,%3Csvg xmlns=%22http://www.w3.org/2000/svg%22 viewBox=%220 0 2 2%22%3E%3Crect width=%222%22 height=%222%22 fill=%22%230f0%22 filter=%22opacity(1)%22/%3E%3C/svg%3E'/>",
        50, 50, GREEN);
    look(__LINE__,
        "<!DOCTYPE svg [<!ENTITY c '#0f0'><!ENTITY r \"<rect width='9' height='9' fill='&c;'/>\">]><svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 9 9'>&r;</svg>",
        50, 50, GREEN);
    look(__LINE__,
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 9 9' style='background-color:#0f0'/>", 50, 50,
        GREEN);
}

static void hostile(const char *start, const char *part, unsigned times, const char *end) {
    const size_t from = strlen(start), n = strlen(part), to = strlen(end), bytes = from + n * times + to;
    char *text = malloc(bytes + 1);
    if (!text) return;
    memcpy(text, start, from);
    for (unsigned i = 0; i < times; ++i) memcpy(text + from + i * n, part, n);
    memcpy(text + bytes - to, end, to + 1);
    const clock_t began = clock();
    vivid_svg(ui, 7, text, bytes, 2046, 2046);
    const double seconds = (double)(clock() - began) / CLOCKS_PER_SEC, limit = 1.5 * SLOW * pace();
    vivid_image_drop(ui, 7);
    if (seconds > limit)
        fprintf(stderr, "%.60s... took %.2f seconds, and may take %.2f\n", part, seconds, limit);
    CHECK(seconds <= limit);
    free(text);
}

static void limits(void) {
#define USE "</filter><rect " ALL " filter='url(#f)'/></svg>"
    static const char *const heavy[] = {
        "<feGaussianBlur stdDeviation='9'/>", "<feTurbulence baseFrequency='1e30' numOctaves='99999999'/>",
            "<feMorphology operator='dilate' radius='1e30'/>",
            "<feConvolveMatrix order='9' kernelMatrix='1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1'/>",
            "<feOffset dx='1e38' dy='nan' width='.001' height='1e-30'/><feTile/>",
            "<feSpecularLighting surfaceScale='1e38' specularExponent='1e9'><feSpotLight z='1e38'/></feSpecularLighting>",
            "<feDisplacementMap in2='SourceGraphic' scale='1e38'/>",
            "<feBlend mode='soft-light' in2='SourceGraphic'/>", "<feImage xlink:href='#x'/>",
            "<feMerge><feMergeNode/><feMergeNode/></feMerge>"};
    for (unsigned i = 0; i < sizeof(heavy) / sizeof(*heavy); ++i)
        hostile(HEAD "<filter id='f'>", heavy[i], 5000, USE);
    hostile(HEAD "<filter id='f'><feGaussianBlur stdDeviation='1'/></filter>",
        "<rect width='1' height='1' filter='url(#f)'/>", 100000, "</svg>");
    hostile(HEAD, "<g style='filter:blur(9px) blur(9px) blur(9px);mix-blend-mode:hue'><rect " ALL "/>", 20000,
        "</svg>");
    hostile(HEAD "<marker id='m'><path d='M0 0h1v1h1v1' marker-mid='url(#n)'/></marker><marker id='n' overflow='visible'><rect " ALL " marker-mid='url(#m)'/></marker><path style='marker:url(#m)' d='M0 0",
        "L9 9 8 7", 100000, "'/></svg>");
    hostile("<!DOCTYPE svg [<!ENTITY a 'aaaaaaaaaa'><!ENTITY b '&a;&a;&a;&a;&a;&a;&a;&a;&a;&a;'><!ENTITY c '&b;&b;&b;&b;&b;&b;&b;&b;&b;&b;'><!ENTITY d '&c;&c;&c;&c;&c;&c;&c;&c;&c;&c;'><!ENTITY e '&d;&e;'>]>" HEAD,
        "&d;", 100000, "</svg>");
    hostile(HEAD "<style>", "[a~='b']+[c]+rect:first-child{fill:red}", 5000,
        "</style><rect a='b' c='d'/><rect a='b' c='d'/><rect a='b' c='d'/></svg>");
    LOOK("<filter id='f'><feImage xlink:href='#a'/></filter><rect id='a' width='9' height='9' filter='url(#f)'/><marker id='m'><path id='p' d='M0 0h9' marker-start='url(#m)'/></marker><use href='#p'/>"
         "<rect y='50' width='50' height='50' fill='#0f0'/>", 25, 75, GREEN);
}

int main(void) {
    ui = vivid_create(&(VividApp){.view = view}, NULL);
    if (!ui) return 1;
    markers();
    modes();
    primitives();
    filters();
    styles();
    limits();
    vivid_destroy(ui);
    return REPORT("svgeffect");
}
