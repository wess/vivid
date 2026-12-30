#ifndef VV_KIT_AI_PARTS_H
#define VV_KIT_AI_PARTS_H

#include "../kit.h"
#include <vivid/kit/ai.h>
#include <vivid/kit/data.h>

enum { VV_COUNT_TEXT = 24 };
const char *vv_count_text(char out[VV_COUNT_TEXT], uint64_t count);

typedef struct { const char *label; bool open, live, hug; } VvFolder;
VividId vv_folder(Vivid *ui, VividId parent, const VvWire *wire, VvFolder f);
static inline bool vv_wired(const VvWire *w) { return (w->action || w->on) && !w->disabled; }

VividId vv_message_frame(Vivid *ui, VividId parent, VividKey key, const VividChatMessage *p);
void vv_message_text(Vivid *ui, VividId body, VividKey key, const VividChatMessage *p);
void vv_message_error(Vivid *ui, VividId body, const char *error);

VividRect vv_stream_caret(Vivid *ui, VividId first, VividId last, VividRect box, float em);

uint64_t vv_chat_name(const VividChat *chat, size_t index);
uint64_t vv_chat_id(const VividChat *chat);

typedef struct {
    VividKeys flipped;
    uint64_t chat, last;
    size_t count;
    double offset;
    bool begun;
} VvChatState;
VvChatState *vv_chat_state(Vivid *ui, VividKey key);

typedef struct {
    VividChatView p;
    VvWire wire;
    VvChatState *state;
    size_t count;
} VvChatFrame;
VividTurn vv_chat_at(Vivid *ui, const VvChatFrame *v, size_t index);
uint64_t vv_chat_identify(size_t index, void *frame);
void vv_chat_row(Vivid *ui, VividId parent, size_t index, void *frame);

#endif
