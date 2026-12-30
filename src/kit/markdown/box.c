#include "view.h"
#include "../code/highlight.h"

enum { ROWS = 32, SAMPLE = 100 };

static VividSize wide(Vivid *ui, const VvReader *r, const VvProse *p, unsigned weight) {
    const VividText style = {.text = p->text, .size = r->style.em * 0.93f, .font = r->style.font,
        .weight = weight, .wrap = true};
    const VvText *text = p->bytes ? vv_text(ui, &style) : NULL;
    return text ? (VividSize){text->natural, text->narrow} : (VividSize){0, 0};
}

static float widths(Vivid *ui, const VvReader *r, const VvBlock *b, float pad, float room, float *tracks) {
    const float most = r->style.em * 14;
    float want[VV_TABLE_COLUMNS], least = 0, more = 0;
    for (unsigned c = 0; c < b->columns; ++c) {
        VividSize size = {0, 0};
        for (unsigned row = 0; row < b->rows && row < SAMPLE; ++row) {
            const VividSize cell = wide(ui, r, &b->cells[row * b->columns + c], !row && b->head ? 600 : 0);
            size = (VividSize){fmaxf(size.w, cell.w), fmaxf(size.h, cell.h)};
        }
        want[c] = ceilf(size.w) + pad * 2 + 1;
        tracks[c] = fminf(want[c], ceilf(fminf(size.h, most)) + pad * 2 + 1);
        least += tracks[c];
        more += want[c] - tracks[c];
    }
    const float share = more > 0 ? vv_clamp((room - least) / more, 0, 1) : 0;
    float sum = 0;
    for (unsigned c = 0; c < b->columns; ++c) sum += tracks[c] += floorf((want[c] - tracks[c]) * share);
    return sum;
}

typedef struct { VividKey key; float width; } Known;
static void check_width(Vivid *ui, VividRect bounds, void *context) {
    const Known *k = context;
    if (vv_resized(ui, k->key, (VividSize){k->width, bounds.h}, bounds)) vivid_animate(ui);
}

void vv_reader_table(Vivid *ui, VividId parent, VvReader *r, VividKey key, const VvBlock *b) {
    const float em = r->style.em, pad = roundf(em * 0.75f);
    const VividKey room = vivid_subkey(key, "room");
    VividRect last = {.w = em * 40};
    vivid_rect(ui, room, &last);
    float *tracks = vv_alloc(&ui->arena, b->columns * sizeof(*tracks));
    if (!tracks) return;
    const float width = widths(ui, r, b, pad, last.w - 2, tracks);
    const Known known = {room, last.w};
    const VividId outer = VV_NODE(ui, parent, .id = room, .align = VV_START, .paint = check_width,
        .paint_context = vivid_copy(ui, &known, sizeof(known)));
    const VividId frame = VV_NODE(ui, outer, .border = 1, .outline = r->style.border,
        .radius = vv_corner(vivid_theme(ui), VV_SCALE_AUTO), .clip = true, .padding = 1,
        .width = fminf(width + 2, last.w), .align = VV_STRETCH);
    const VividId view = VV_NODE(ui, frame, .role = VV_SCROLL, .id = vivid_subkey(key, "view"),
        .flow = VV_ROW, .keep_scroll = true, .scroll_both = true);
    const VividId table = VV_NODE(ui, view, .role = VV_TABLE, .width = width,
        .rigid = true, .align = VV_STRETCH);
    for (unsigned from = 0; from < b->rows; from += ROWS) {
        const unsigned to = from + ROWS < b->rows ? from + ROWS : b->rows;
        const VividKey part = vivid_indexkey(vivid_subkey(key, "rows"), from);
        if (b->rows > ROWS * 2 && vv_reader_skip(ui, table, r, part, (float)(to - from) * 1.5f)) continue;
        const VividId grid = VV_NODE(ui, table, .id = part, .flow = VV_GRID,
            .columns = b->columns, .tracks = tracks);
        for (unsigned i = from * b->columns; i < to * b->columns; ++i) {
            const unsigned row = i / b->columns, column = i % b->columns;
            const bool head = b->head && !row;
            const VividId cell = VV_NODE(ui, grid, .role = VV_TABLE_CELL, .align = VV_STRETCH,
                .pad = {em * 0.35f, pad, em * 0.35f, pad}, .borders = {row ? 1 : 0, 0, 0, 0},
                .outline = r->style.border, .fill = head ? r->style.code : (VividColor){0});
            const VividNode words = {.font_size = em * 0.93f, .line_height = 1.55f, .weight = head ? 600 : 0,
                .ink = r->style.ink, .text_align = (VividTextAlign)b->aligns[column], .min_width = 1};
            vv_reader_words(ui, cell, r, vivid_indexkey(key, i + 1), &b->cells[i], words);
        }
    }
}

void vv_reader_code(Vivid *ui, VividId parent, VvReader *r, VividKey key, const VvBlock *b) {
    const VividTheme *t = vivid_theme(ui);
    const float em = r->style.em, side = em * 0.75f;
    const VividLanguage language = (VividLanguage)b->language;
    const VvTokens tokens = vv_code_tokens(ui, language, b->prose.text, b->prose.bytes);
    const VividId box = VV_NODE(ui, parent, .fill = r->style.code, .radius = vv_corner(t, VV_SCALE_AUTO),
        .align = VV_STRETCH);
    const VividId view = VV_NODE(ui, box, .role = VV_SCROLL, .id = vivid_subkey(key, "view"), .flow = VV_ROW,
        .keep_scroll = true, .scroll_both = true, .pad = {em * 0.55f,
        r->copies ? side + 26 : side, em * 0.55f, side});
    const VividId lines = VV_NODE(ui, view, .rigid = true);
    const VividNode style = {.role = VV_LABEL, .font = r->style.mono, .font_size = em * 0.88f,
        .line_height = 1.55f, .ink = r->style.ink, .rigid = true};
    vv_code_text(ui, lines, language, tokens, b->prose.text, b->prose.bytes, style);
    if (!r->copies || !b->prose.bytes) return;
    const VividId corner = VV_NODE(ui, box, .absolute = true, .rigid = true,
        .x_fraction = 1, .x = -5, .y = 5);
    vivid_copybutton(ui, corner, (VividCopyButton){.value = b->prose.text, .id = vivid_subkey(key, "copy"),
        .label = "Copy code", .compact = true, .size = VV_XS});
}
