#ifndef VIVID_KIT_BASE_H
#define VIVID_KIT_BASE_H

#include <vivid/kit/theme.h>
#include <vivid/layout.h>

/* Size and place, as the same members of VividNode do. The key comes from the label and the nearest
   parent with a key, so give keys to controls that share a label. */
#define VV_BOX \
    bool vv; /* Unused. It lets the macros accept an empty argument list. */ \
    const char *key; \
    VividKey id; /* Takes the place of key for generated components. */ \
    float width, height, min_width, max_width, min_height, max_height, grow; \
    VividEdges margin; \
    VividSelf self; \
    bool rigid; \
    int tab_index; \
    const char *tooltip; \
    const char *alt /* What assistive technology calls it, when it shows no label. */

/* The handler sees an event first, and stops it by returning true. Then update receives it, if
   there is an action. */
#define VV_SEND \
    unsigned action; \
    int64_t index; \
    VividHandler on; \
    void *context; \
    bool disabled

/* Component macros. Each returns a node, so any component can take a block of children. */
#define VV_MAKE(call, Type, ...) \
    VV_INSIDE(VV_HERE(#Type), call(ui, parent, VV_GIVEN(Type, .vv = 0, __VA_ARGS__)))
#define VV_MAKE_TEXT(call, Type, member, ...) \
    VV_INSIDE(VV_HERE(#Type), call(ui, parent, VV_GIVEN(Type, .member = __VA_ARGS__)))

/* The options of a component, which open developer tools show. Release builds pass them on only. */
#if defined(NDEBUG)
#define VV_GIVEN(Type, ...) (Type){__VA_ARGS__}
#else
#define VV_GIVEN(Type, ...) *(const Type *)vivid_given(ui, #Type, &(Type){__VA_ARGS__})
#endif
const void *vivid_given(Vivid *ui, const char *type, const void *options);

/* One choice of a list, such as a select. */
typedef struct {
    const char *label, *detail, *icon;
    const char *group; /* A heading above the first choice that has it. */
    bool disabled;
} VividOption;
enum { VV_NO_OPTION = -1 };

#endif
