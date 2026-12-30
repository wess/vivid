#ifndef VIVID_LAYOUT_H
#define VIVID_LAYOUT_H

#include <vivid.h>

/* Elements read ui and parent from the enclosing scope, and a block sets parent for its children.
   This covers a view callback, where no block is open yet. */
enum { parent = VV_ROOT };

/* A one-pass loop, so break and continue leave the block. The switch label keeps -Wempty-body
   quiet. */
#define VV_BLOCK(...) VV_INSIDE(VV_HERE(NULL), vivid_node(ui, parent, __VA_ARGS__))

/* The line for developer tools. Release builds hold no file names. */
#if defined(NDEBUG)
#define VV_HERE(name) ((void)0)
#else
#define VV_HERE(name) vivid_here(ui, (name), __FILE__, __LINE__)
#endif

/* The same for any call that returns a node. The body does not run for VV_NONE. */
#define VV_INSIDE(...) \
    for (VividId vv_id = (__VA_ARGS__), parent = vv_id, vv_open = vv_id != VV_NONE; \
         vv_open; (void)parent, vv_open = 0) switch (0) default:

#define Column(...) VV_BLOCK((VividNode){.flow = VV_COLUMN, __VA_ARGS__})
#define Row(...) VV_BLOCK((VividNode){.flow = VV_ROW, __VA_ARGS__})
#define Grid(...) VV_BLOCK((VividNode){.flow = VV_GRID, __VA_ARGS__})
#define Overlay(...) VV_BLOCK((VividNode){.flow = VV_OVERLAY, __VA_ARGS__})
#define Scroll(...) VV_BLOCK((VividNode){.role = VV_SCROLL, __VA_ARGS__})
#define Toggle(...) VV_BLOCK((VividNode){.role = VV_TOGGLE, __VA_ARGS__})
#define Slider(...) VV_BLOCK((VividNode){.role = VV_SLIDER, __VA_ARGS__})
#define Image(...) VV_BLOCK((VividNode){.role = VV_IMAGE, __VA_ARGS__})

#define Text(...) VV_BLOCK(vv_inked((VividNode){.role = VV_LABEL, .text = __VA_ARGS__}))
#define Button(...) VV_BLOCK(vv_inked((VividNode){.role = VV_BUTTON, .text = __VA_ARGS__}))
#define Textbox(...) VV_BLOCK(vv_inked((VividNode){.role = VV_TEXTBOX, .text = __VA_ARGS__}))

/* Ink with every channel at zero selects white, including VV_RGBA(0x000000, 0). */
static inline VividNode vv_inked(VividNode node) {
    const VividColor ink = node.ink;
    if (ink.r == 0 && ink.g == 0 && ink.b == 0 && ink.a == 0) node.ink = VV_COLOR(0xffffff);
    return node;
}

#endif
