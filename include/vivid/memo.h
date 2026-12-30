#ifndef VIVID_MEMO_H
#define VIVID_MEMO_H

#include <vivid/node.h>

/* Keeps the result of slow work until version changes, while each frame asks for it. Compute fills
   in zeroed storage, and drop, which may be NULL, frees what it holds. NULL without memory. */
typedef void (*VividCompute)(void *result, const void *context);
const void *vivid_memo(Vivid *ui, VividKey key, uint64_t version, size_t bytes, VividCompute compute,
                       const void *context, void (*drop)(void *result));
uint64_t vivid_hash(const void *data, size_t bytes);
/* True when the value differs from the last frame's, and on the first frame. */
bool vivid_watch(Vivid *ui, VividKey key, uint64_t value);

/* Gives a value to everything built inside a node. The nearest one with the name wins. It must stay
   valid during the frame. */
void vivid_provide(Vivid *ui, VividId node, const char *name, const void *value);
const void *vivid_context(const Vivid *ui, VividId node, const char *name);

#endif
