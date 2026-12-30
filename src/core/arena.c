#include "../internal.h"

enum { CHUNK = 32768, ALIGN = 16 };

struct VvChunk {
    VvChunk *next;
    size_t used, size;
    _Alignas(ALIGN) unsigned char data[];
};

void *vv_alloc(VvArena *arena, size_t bytes) {
    if (bytes > SIZE_MAX / 4) return NULL;
    bytes = (bytes + ALIGN - 1) & ~(size_t)(ALIGN - 1);
    VvChunk *chunk = arena->current;
    while (chunk && bytes > chunk->size - chunk->used) {
        chunk = chunk->next;
        if (chunk) chunk->used = 0;
    }
    if (!chunk) {
        const size_t size = bytes > CHUNK ? bytes : CHUNK;
        chunk = malloc(sizeof(*chunk) + size);
        if (!chunk) return NULL;
        *chunk = (VvChunk){.size = size};
        arena->held += size;
        if (arena->current) {
            chunk->next = arena->current->next;
            arena->current->next = chunk;
        } else {
            arena->first = chunk;
        }
    }
    arena->current = chunk;
    void *result = chunk->data + chunk->used;
    chunk->used += bytes;
    return result;
}

char *vv_string(VvArena *arena, const char *text, size_t bytes) {
    char *copy = vv_alloc(arena, bytes + 1);
    if (!copy) return NULL;
    memcpy(copy, text, bytes);
    copy[bytes] = 0;
    return copy;
}

static void erase(VvArena *arena, VvChunk *chunk, size_t from) {
    if (!arena->secret) return;
    for (VvChunk *c = chunk; c; c = c->next, from = 0) {
        vivid_erase(c->data + from, c->used - from);
        if (c == arena->current) break;
    }
}

VvArenaMark vv_mark(const VvArena *arena) {
    return (VvArenaMark){arena->current, arena->current ? arena->current->used : 0};
}

void vv_rewind(VvArena *arena, VvArenaMark mark) {
    VvChunk *chunk = mark.chunk ? mark.chunk : arena->first;
    erase(arena, chunk, mark.used);
    arena->current = chunk;
    if (arena->current) arena->current->used = mark.used;
}

size_t vv_arena_used(const VvArena *arena) {
    size_t used = 0;
    for (const VvChunk *c = arena->first; c; c = c->next) {
        used += c->used;
        if (c == arena->current) break;
    }
    return used;
}

void vv_arena_reset(VvArena *arena) {
    const size_t used = vv_arena_used(arena);
    erase(arena, arena->first, 0);
    arena->secret = false;
    arena->quiet = used * 4 < arena->held && arena->held > 4 * CHUNK ? arena->quiet + 1 : 0;
    if (arena->quiet > 120) vv_arena_free(arena);
    arena->current = arena->first;
    if (arena->first) arena->first->used = 0;
}

void vv_arena_free(VvArena *arena) {
    erase(arena, arena->first, 0);
    for (VvChunk *c = arena->first; c;) {
        VvChunk *next = c->next;
        free(c);
        c = next;
    }
    *arena = (VvArena){0};
}

bool vv_reserve(void **items, unsigned *capacity, size_t count, size_t size, size_t limit) {
    if (count <= *capacity) return true;
    if (count > limit || limit > UINT32_MAX) return false;
    size_t next = *capacity ? (size_t)*capacity * 2 : 16;
    while (next < count) next *= 2;
    if (next > limit) next = limit;
    if (next > SIZE_MAX / size) return false;
    void *grown = realloc(*items, next * size);
    if (!grown) return false;
    *items = grown;
    *capacity = (unsigned)next;
    return true;
}

char *vv_strdup(const char *text) {
    const size_t n = text ? strlen(text) + 1 : 0;
    char *copy = n ? malloc(n) : NULL;
    return copy ? memcpy(copy, text, n) : NULL;
}
