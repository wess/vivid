#include "options.h"
#include "../../kit.h"

enum { NOTES = 200000, TEXT = 8 * 1024 * 1024, EACH = 100, NAME = 23, VALUE = 100 };

static uint32_t keep(VvNotes *n, const char *text, size_t most) {
    size_t bytes = 0;
    while (bytes < most && text[bytes]) bytes++;
    while (text[bytes] && bytes && ((unsigned char)text[bytes] & 0xc0) == 0x80) bytes--;
    const size_t at = n->used ? n->used : 1;
    if (at + bytes + 1 > TEXT) return 0;
    if (at + bytes + 1 > n->room) {
        const size_t room = n->room ? n->room * 2 : 4096;
        char *grown = realloc(n->text, room);
        if (!grown) return 0;
        n->text = grown;
        n->room = room;
    }
    for (size_t i = 0; i < bytes; ++i) n->text[at + i] = (unsigned char)text[i] < ' ' ? ' ' : text[i];
    n->text[at + bytes] = 0;
    n->used = at + bytes + 1;
    return (uint32_t)at;
}

void vv_dev_note(VvNotes *n, uint32_t *first, const char *name, const char *value, bool brief) {
    const uint32_t key = keep(n, name, NAME), text = key ? keep(n, value, VALUE) : 0;
    uint32_t last = 0;
    unsigned count = 0;
    if (!text) return;
    for (uint32_t at = *first; at; last = at, at = n->items[at - 1].next) {
        VvNote *old = &n->items[at - 1];
        if (++count == EACH) return;
        if (strcmp(n->text + old->name, n->text + key)) continue;
        *old = (VvNote){old->next, old->name, text, brief};
        return;
    }
    if (!vv_reserve((void **)&n->items, &n->capacity, (size_t)n->count + 1, sizeof(*n->items), NOTES)) return;
    n->items[n->count++] = (VvNote){0, key, text, brief};
    if (last) n->items[last - 1].next = n->count;
    else *first = n->count;
}

void vv_dev_notes_free(VvNotes *n) {
    free(n->items);
    free(n->text);
    *n = (VvNotes){0};
}
