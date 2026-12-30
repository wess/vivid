#ifndef VV_MARKDOWN_INLINE_H
#define VV_MARKDOWN_INLINE_H

#include "line.h"

typedef VividMarkdownRun VvRun;
typedef VividMarkdownLink VvLink;
typedef VividMarkdownInline VvInline;
/* The time it takes grows with the length, whatever the text is. */
VvInline vv_mark_inline(VvArena *arena, const char *text, size_t bytes);
enum { VV_INLINE_MOST = 1 << 20 };
char *vv_mark_target(VvArena *arena, const char *text, const VvLink *link);

typedef struct {
    VvArena *arena;
    const char *text;
    uint8_t *marks;
    VvLink *links;
    uint32_t bytes;
    unsigned link_count, link_room;
} VvPass;
enum {
    VV_BOLD_ON = 1, VV_ITALIC_ON, VV_STRIKE_ON, VV_MARKED_ON, VV_CODE_ON,
    VV_STYLE = 7, VV_STYLE_OFF = 8,
    VV_TAKEN = 16, VV_BREAKS = 32, VV_HIDDEN = 128
};
void vv_mark_links(VvPass *p);
void vv_mark_emphasis(VvPass *p);
static inline bool vv_mark_sign(char c) {
    return (c >= '!' && c <= '/') || (c >= ':' && c <= '@') || (c >= '[' && c <= '`') ||
        (c >= '{' && c <= '~');
}

static inline bool vv_mark_space(char c) { return vv_blank(c) || c == '\n'; }

#endif
