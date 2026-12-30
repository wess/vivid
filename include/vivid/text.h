#ifndef VIVID_TEXT_H
#define VIVID_TEXT_H

#include <vivid/types.h>

/* A family name, or a list such as "Inter, Menlo" whose later ones fill in missing characters.
   Features are OpenType tags, such as "tnum -calt cv02=3". */

/* Font family names that every platform resolves. */
#define VV_SANS "sans-serif"
#define VV_SERIF "serif"
#define VV_MONO "monospace"

typedef enum { VV_TEXT_START, VV_TEXT_CENTER, VV_TEXT_END } VividTextAlign;

/* Overrides the node's text style between two byte offsets. Zero members inherit. */
typedef struct {
    size_t start, end;
    VividColor ink, fill;
    const char *font, *features;
    unsigned weight;
    unsigned action; /* Makes the span pressable. Event index is the span's position. */
    bool bold, italic, underline, strike, wavy, code;
    VividColor line; /* Underline and strike color. */
    float line_width; /* Zero follows the size of the text. */
} VividSpan;

typedef struct {
    const char *text, *font, *features;
    float size, line_height; /* Line height is a multiple of the size. */
    unsigned weight, max_lines;
    bool italic, wrap, ellipsis;
    VividTextAlign align;
    const VividSpan *spans;
    size_t span_count;
} VividText;

/* Zero width measures without wrapping. */
VividSize vivid_measure(Vivid *ui, const VividText *text, float width);
/* The byte offset nearest a point. */
size_t vivid_text_index(Vivid *ui, const VividText *text, float width, VividPoint point);
/* The caret rectangle at a byte offset. */
VividRect vivid_text_caret(Vivid *ui, const VividText *text, float width, size_t index);

/* Registers a TrueType or OpenType font from memory. Vivid copies the data. */
bool vivid_font(Vivid *ui, const void *data, size_t bytes);
typedef void (*VividFontName)(const char *name, void *context);
void vivid_font_names(Vivid *ui, VividFontName each, void *context);
bool vivid_font_exists(Vivid *ui, const char *family);

/* Measures of a font in points. Underline is below the baseline, and strike, xheight and cap are
   above it. Gap is what the font wants between two lines. */
typedef struct { float ascent, descent, gap, xheight, cap, underline, strike, thickness; } VividFontMetrics;
VividFontMetrics vivid_font_metrics(Vivid *ui, const VividText *text);
/* What the glyphs of a single line cover, from the start of its baseline. */
VividRect vivid_text_ink(Vivid *ui, const VividText *text);

#endif
