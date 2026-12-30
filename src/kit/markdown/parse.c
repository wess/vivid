#include "block.h"
#include "row.h"

enum { MOST = 64 * 1024 * 1024 };

static VvMarkLine line(const char *text, uint32_t bytes, VividCodeState *state) {
    VvScan scan = vv_scan_open(state);
    VvMarkScan mark = scan.mark;
    const VvMarkLine l = vv_mark_line(text, bytes, &mark);
    VvSource source = {.text = text, .bytes = bytes};
    vv_scan_line(VV_LANGUAGE_MARKDOWN, &source, &scan);
    vv_scan_close(state, &scan);
    return l;
}

VividMarkdownLine vivid_markdown_line(const char *text, size_t bytes, VividCodeState *state) {
    return line(text ? text : "", text ? (uint32_t)(bytes < MOST ? bytes : MOST) : 0, state);
}

VividMarkdownInline vivid_markdown_inline(Vivid *ui, const char *text, size_t bytes) {
    return vv_mark_inline(&ui->arena, text ? text : "", text ? bytes : 0);
}

const char *vivid_markdown_target(Vivid *ui, const char *text, const VividMarkdownLink *link) {
    const char *target = text && link ? vv_mark_target(&ui->arena, text, link) : NULL;
    return target ? target : "";
}

VividMarkdownRow vivid_markdown_row(Vivid *ui, const char *text, size_t bytes,
                                    VividCodeState *state, bool marks) {
    const uint32_t size = text ? (uint32_t)(bytes < MOST ? bytes : MOST) : 0;
    const VvMarkLine is = line(text ? text : "", size, state);
    VividMarkdownRow row;
    if (vv_mark_show(&ui->arena, text ? text : "", size, &is, marks, &row)) return row;
    return (VividMarkdownRow){.line = is, .source_bytes = size, .text = ""};
}

struct VividMarkdown { VvMarkDoc doc; };

VividMarkdown *vivid_markdown(void) { return calloc(1, sizeof(VividMarkdown)); }

void vivid_markdown_free(VividMarkdown *m) {
    if (m) vv_mark_doc_free(&m->doc);
    free(m);
}

bool vivid_markdown_set(VividMarkdown *m, const char *text, size_t bytes, bool breaks) {
    if (!m || bytes > MOST || (bytes && !text)) return false;
    if (!bytes) text = "";
    return vv_mark_doc(&m->doc, text, bytes, breaks) ||
        (m->doc.filled && m->doc.bytes == bytes && m->doc.breaks == breaks &&
        !memcmp(m->doc.source, text, bytes));
}

const VividMarkdownBlock *vivid_markdown_blocks(const VividMarkdown *m, size_t *count) {
    *count = m ? m->doc.count : 0;
    return m ? m->doc.blocks : NULL;
}
