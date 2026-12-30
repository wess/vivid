#include "../../src/internal.h"

#define NEED(condition) \
    do { if (!(condition)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); abort(); } } while (0)

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static Vivid *ui;
static void finish(void) { vivid_destroy(ui); }
static void view(Vivid *window, const void *state) { (void)window; (void)state; }

static const char *const tags[] = {
    "<g", "<path", "<rect", "<circle", "<ellipse", "<line", "<polyline", "<polygon", "<use", "<symbol",
    "<svg", "<defs", "<clipPath", "<mask", "<pattern", "<linearGradient", "<radialGradient", "<stop",
    "<image", "<switch", "<a", "<style>", "<text", "<text", "<tspan", "<tspan", "<textPath", "<tref", "ab ",
    "\xd9\x85\xd8\xb1 ", "\xe0\xa4\xa8\xe0\xa5\x8d ", "\xf0\x9f\x98\x80", "</", "</", "</", "</", "<!--",
    "-->", "<![CDATA[", "]]>", "<marker", "<filter", "<feBlend", "<feColorMatrix", "<feComponentTransfer",
    "<feFuncR", "<feFuncA", "<feComposite", "<feConvolveMatrix", "<feDiffuseLighting", "<feDisplacementMap",
    "<feDistantLight", "<feDropShadow", "<feFlood", "<feGaussianBlur", "<feImage", "<feMerge", "<feMergeNode",
    "<feMorphology", "<feOffset", "<fePointLight", "<feSpecularLighting", "<feSpotLight",
    "<feTile", "<feTurbulence",
};
static const char *const names[] = {
    " id='", " d='", " points='", " fill='", " stroke='", " style='", " class='", " transform='", " x='",
    " y='", " width='", " height='", " r='", " rx='", " cx='", " cy='", " fx='", " fr='", " x1='", " y2='",
    " href='", " xlink:href='", " viewBox='", " preserveAspectRatio='", " clip-path='", " mask='",
    " opacity='", " offset='", " stop-color='", " stop-opacity='", " stroke-width='", " stroke-dasharray='",
    " stroke-dashoffset='", " stroke-linecap='", " stroke-linejoin='", " stroke-miterlimit='",
    " spreadMethod='", " gradientUnits='", " gradientTransform='", " patternUnits='",
    " patternContentUnits='", " patternTransform='", " clipPathUnits='", " maskUnits='",
    " maskContentUnits='", " mask-type='", " fill-rule='", " overflow='", " font-size='", " display='",
    " font-family='", " font='", " font-weight='", " font-style='", " letter-spacing='", " word-spacing='",
    " text-anchor='", " text-decoration='", " dx='", " dy='", " rotate='", " textLength='", " lengthAdjust='",
    " startOffset='", " dominant-baseline='", " alignment-baseline='", " baseline-shift='", " writing-mode='",
    " xml:space='", " direction='", " marker-start='", " marker-mid='", " marker-end='", " orient='",
    " refX='", " refY='", " markerWidth='", " markerHeight='", " markerUnits='", " paint-order='",
    " filter='", " filterUnits='", " primitiveUnits='", " color-interpolation-filters='", " in='", " in2='",
    " result='", " type='", " values='", " mode='", " operator='", " stdDeviation='", " radius='", " scale='",
    " order='", " kernelMatrix='", " divisor='", " bias='", " targetX='", " edgeMode='", " preserveAlpha='",
    " tableValues='", " slope='", " exponent='", " k1='", " k4='", " baseFrequency='", " numOctaves='",
    " seed='", " stitchTiles='", " xChannelSelector='", " surfaceScale='", " specularExponent='",
    " elevation='", " z='", " pointsAtZ='", " limitingConeAngle='", " flood-color='", " flood-opacity='",
    " transform-origin='", " shape-rendering='", " systemLanguage='", " requiredFeatures='",
};
static const char *const values[] = {
    "a", "b", "#a", "#b", "url(#a)", "url(#b)", "url(#a) red", "red", "#0f08", "none", "inherit",
    "currentColor", "0", "1", "-1", "50", "100%", ".5", "1e30", "-1e-30", "nan", "3mm", "2em", "M0 0",
    "L50 90", "h30v30z", "a5 9 30 1 0 40 40", "c9 9 1 80 50 50", "q1 90 50 50t9 9", "s1 1 90 9", "rotate(30)",
    "scale(2 0)", "scale(1e6)", "matrix(1 2 2 4 0 0)", "skewX(89.99)", "translate(1e38)", "0 0 100 100",
    "0 0 1e-9 1", "xMinYMax slice", "userSpaceOnUse", "objectBoundingBox", "repeat", "reflect", "round",
    "square", "bevel", "evenodd", "alpha", "hidden", "visible", "&amp;", "&#x41;", "serif", "monospace",
    "nope", "bold 20px serif", "bolder", "italic", "middle", "end", "underline", "line-through", "hanging",
    "central", "super", "sub", "tb", "preserve", "rtl", "spacingAndGlyphs", "1 2 3 4", ",", ";fill:url(#b)",
    "opacity:.5;", "!important", "auto", "auto-start-reverse", "strokeWidth", "markers stroke",
    "context-fill", "context-stroke", "center", "left bottom", "crispEdges", "linearRGB", "sRGB",
    "SourceGraphic", "SourceAlpha", "multiply", "soft-light", "hue", "arithmetic", "xor", "in", "saturate",
    "hueRotate", "table", "gamma", "dilate", "wrap", "none", "true", "fractalNoise", "stitch", "R", "G", "3",
    "1 2 1 0 0 0 -1 -2 -1", "0 1 0 1", "blur(3)", "drop-shadow(red 1 2 3)", "sepia(.5) url(#a)",
    "mix-blend-mode:hue;", "isolation:isolate;", "marker:url(#a);", "filter:blur(9px);", "1e9",
    "data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVQI12P4z8AAAAMBAQAY3Y2wAAAAAElFTkSuQmCC",
    "data:image/svg+xml,%3Csvg viewBox=%220 0 9 9%22>%3Crect width=%229%22 height=%229%22 fill=%22red%22/>%3C/svg>",
};
static const char *const rules[] = {"g", "rect", ".a", ".b", "#a", "*", ">", " ", ",", "{", "}", "{fill:red}", "{opacity:.5}", "{stroke:url(#a)}", "/*", "*/", "@media x{", "!important", ";", ":", "[x]", "[id='a']", "[class~=a]", "[href|='a']", ":first-child", "+", "{mix-blend-mode:screen}", "{marker:url(#a)}",
    "{filter:url(#b)}"};

typedef struct { char *text; size_t used, room; unsigned later; bool open, quoted, style; } Builder;

static void put(Builder *b, const char *s) {
    const size_t n = strlen(s);
    if (b->room - b->used >= n) { memcpy(b->text + b->used, s, n); b->used += n; }
}

static void piece(Builder *b, uint8_t byte) {
#define PICK(list) list[(byte / 3 + later) % (sizeof(list) / sizeof(*list))]
    const unsigned later = b->later;
    b->later = byte < 192 ? 0 : (later + 64) % 192;
    if (byte >= 192) return;
    if (b->style && byte < 170) { put(b, PICK(rules)); return; }
    const unsigned kind = byte % 3;
    if (kind == 2 && b->quoted) { put(b, " "); put(b, PICK(values)); return; }
    if (b->quoted) put(b, "'");
    b->quoted = kind != 0 && b->open;
    if (b->quoted) { put(b, PICK(names)); return; }
    if (b->open) put(b, byte & 64 ? "/>" : ">");
    const char *tag = PICK(tags);
    if (b->style) { put(b, "</style>"); b->style = false; }
    put(b, tag);
    if (!strcmp(tag, "</")) put(b, "g>");
    b->style = !strcmp(tag, "<style>");
    b->open = !b->style && tag[0] == '<' && tag[1] != '/' && tag[1] != '!';
}

static void check(VividImage image, unsigned w, unsigned h) {
    const VvPicture *p = vv_picture(ui, image);
    NEED(p && p->width == w && p->height == h);
    const uint8_t *rgba = p->pixels ? p->pixels : ui->hub->textures[p->slot].pixels;
    for (size_t i = 0; !p->mask && rgba && i < (size_t)w * h * 4; i += 4)
        NEED(rgba[i] <= rgba[i + 3] && rgba[i + 1] <= rgba[i + 3] && rgba[i + 2] <= rgba[i + 3]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const unsigned sides[][2] = {{32, 32}, {100, 100}, {1, 200}, {333, 57}, {32, 32}, {100, 100},
        {64, 64}, {2046, 2046}};
    if (!size) return 0;
    if (!ui) { ui = vivid_create(&(VividApp){.title = "Fuzz", .view = view}, NULL); atexit(finish); }
    const unsigned w = sides[data[0] >> 1 & 7][0], h = sides[data[0] >> 1 & 7][1];
    const bool built = data[0] & 1;
    data++;
    size--;
    Builder b = {.room = built ? 200 + size * 200 : size};
    b.text = malloc(b.room + 1);
    if (!b.text) return 0;
    if (built) {
        put(&b, "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'>");
        for (size_t i = 0; i < size; ++i) piece(&b, data[i]);
        put(&b, b.quoted ? "'/></svg>" : b.open ? "/></svg>" : "</svg>");
    } else { memcpy(b.text, data, size); b.used = size; }
    char *text = realloc(b.text, b.used ? b.used : 1);
    if (!text) text = b.text;
    const VividImage image = vivid_svg(ui, 1, text, b.used, w, h);
    if (image.index) check(image, w, h);
    free(text);
    vivid_image_drop(ui, 1);
    return 0;
}
