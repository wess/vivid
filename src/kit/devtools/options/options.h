#ifndef VV_KIT_DEVTOOLS_OPTIONS_H
#define VV_KIT_DEVTOOLS_OPTIONS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <vivid/node.h>

typedef enum {
    VV_OPTION_FLAG, VV_OPTION_WORD, VV_OPTION_COLOR, VV_OPTION_TEXT, VV_OPTION_FLOAT, VV_OPTION_DOUBLE,
    VV_OPTION_INT, VV_OPTION_UNSIGNED, VV_OPTION_SIZE, VV_OPTION_INT64, VV_OPTION_UINT64
} VvOptionKind;
typedef struct { const char *name; size_t at; VvOptionKind kind; unsigned words; } VvOption;
typedef struct { const char *type; const VvOption *items; size_t count, bytes; } VvOptions;
typedef struct { const char *const *items; size_t count; } VvWords;
extern const VvOptions vv_dev_options[];
extern const size_t vv_dev_option_count;
extern const VvWords vv_dev_words_of[];

const VvOptions *vv_dev_options_find(const char *type);
enum { VV_OPTION_ROOM = 104 };
bool vv_dev_option_read(const VvOption *option, const void *options, char out[VV_OPTION_ROOM]);

typedef struct {
    uint32_t next, name, value;
    bool brief;
} VvNote;
typedef struct {
    VvNote *items;
    unsigned count, capacity;
    char *text;
    size_t used, room;
} VvNotes;
void vv_dev_note(VvNotes *notes, uint32_t *first, const char *name, const char *value, bool brief);
void vv_dev_notes_free(VvNotes *notes);

#endif
