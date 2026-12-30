#include "../ai.h"

typedef struct { char *text; size_t bytes, room; } Growing;
typedef struct {
    VividTurn turn;
    Growing text, reasoning;
    char *error;
    void *extras;
    uint64_t name;
} Kept;
struct VividChat { Kept *turns; size_t count, capacity; uint64_t id, names; };

static uint64_t birth(void) {
    static atomic_uint_fast64_t births;
    return (uint64_t)atomic_fetch_add(&births, 1) + 1;
}

VividChat *vivid_chat(void) {
    VividChat *c = calloc(1, sizeof(*c));
    if (c) c->id = birth();
    return c;
}

static void drop(Kept *k) {
    free(k->text.text);
    free(k->reasoning.text);
    free(k->error);
    free(k->extras);
}

void vivid_chat_clear(VividChat *c) {
    if (!c) return;
    for (size_t i = 0; i < c->count; ++i) drop(&c->turns[i]);
    c->count = 0;
}

void vivid_chat_free(VividChat *c) {
    if (!c) return;
    vivid_chat_clear(c);
    free(c->turns);
    free(c);
}

size_t vivid_chat_count(const VividChat *c) { return c ? c->count : 0; }

const VividTurn *vivid_chat_turn(const VividChat *c, size_t i) {
    return c && i < c->count ? &c->turns[i].turn : NULL;
}

uint64_t vv_chat_name(const VividChat *c, size_t i) { return c && i < c->count ? c->turns[i].name : 0; }
uint64_t vv_chat_id(const VividChat *c) { return c ? c->id : 0; }

static bool grow(Growing *g, const char *more) {
    const size_t bytes = strlen(more), need = g->bytes + bytes + 1;
    if (need < bytes) return false;
    if (need > g->room) {
        size_t room = g->room > SIZE_MAX / 2 ? need : g->room * 2;
        if (room < need) room = need;
        if (room < 64) room = 64;
        char *text = realloc(g->text, room);
        if (!text) return false;
        g->text = text;
        g->room = room;
    }
    memcpy(g->text + g->bytes, more, bytes + 1);
    g->bytes += bytes;
    return true;
}

static size_t length(const char *s) { return s ? strlen(s) + 1 : 0; }
static const char *put(char **at, const char *s) {
    if (!s) return NULL;
    const size_t bytes = strlen(s) + 1;
    char *copy = memcpy(*at, s, bytes);
    *at += bytes;
    return copy;
}

static bool extras(Kept *k) {
    VividTurn *t = &k->turn;
    enum { MOST = 1 << 20 };
    if (!t->tools) t->tool_count = 0;
    if (!t->sources) t->source_count = 0;
    if (t->tool_count > MOST || t->source_count > MOST) return false;
    size_t bytes = length(t->name) + length(t->meta);
    for (size_t i = 0; i < t->tool_count; ++i)
        bytes += length(t->tools[i].name) + length(t->tools[i].arguments) + length(t->tools[i].result) +
            length(t->tools[i].meta);
    for (size_t i = 0; i < t->source_count; ++i)
        bytes += length(t->sources[i].title) + length(t->sources[i].location) + length(t->sources[i].excerpt);
    const size_t tools = t->tool_count * sizeof(*t->tools), sources = t->source_count * sizeof(*t->sources);
    char *block = malloc(tools + sources + bytes + 1), *at = block ? block + tools + sources : NULL;
    if (!block) return false;
    VividToolUse *tool = (void *)block;
    VividSource *source = (void *)(block + tools);
    for (size_t i = 0; i < t->tool_count; ++i) {
        const VividToolUse from = t->tools[i];
        tool[i] = (VividToolUse){put(&at, from.name), put(&at, from.arguments), put(&at, from.result),
            put(&at, from.meta), from.status, from.open};
    }
    for (size_t i = 0; i < t->source_count; ++i) {
        const VividSource from = t->sources[i];
        source[i] = (VividSource){put(&at, from.title), put(&at, from.location), put(&at, from.excerpt)};
    }
    t->tools = t->tool_count ? tool : NULL;
    t->sources = t->source_count ? source : NULL;
    t->name = put(&at, t->name);
    t->meta = put(&at, t->meta);
    k->extras = block;
    return true;
}

static bool copy(const char *from, char **to) {
    const size_t bytes = length(from);
    *to = bytes ? malloc(bytes) : NULL;
    if (*to) memcpy(*to, from, bytes);
    return *to || !bytes;
}

static bool keep(Kept *k, VividTurn turn, uint64_t name) {
    *k = (Kept){.turn = turn, .name = name};
    if (!grow(&k->text, turn.text ? turn.text : "") ||
            (turn.reasoning && !grow(&k->reasoning, turn.reasoning)) ||
            !copy(turn.error, &k->error) || !extras(k)) {
        drop(k);
        return false;
    }
    k->turn.text = k->text.text;
    k->turn.reasoning = k->reasoning.text;
    k->turn.error = k->error;
    return true;
}

bool vivid_chat_add(VividChat *c, VividTurn turn) {
    Kept made;
    if (!c || !keep(&made, turn, c->names + 1)) return false;
    if (c->count == c->capacity) {
        const size_t capacity = c->capacity ? c->capacity * 2 : 16;
        Kept *turns = capacity <= SIZE_MAX / sizeof(*turns) ? realloc(c->turns, capacity * sizeof(*turns)) :
            NULL;
        if (!turns) { drop(&made); return false; }
        c->turns = turns;
        c->capacity = capacity;
    }
    c->turns[c->count++] = made;
    c->names++;
    return true;
}

bool vivid_chat_set(VividChat *c, size_t i, VividTurn turn) {
    Kept made;
    if (!c || i >= c->count || !keep(&made, turn, c->turns[i].name)) return false;
    drop(&c->turns[i]);
    c->turns[i] = made;
    return true;
}

bool vivid_chat_reply(VividChat *c) {
    return vivid_chat_add(c, (VividTurn){.role = VV_CHAT_ASSISTANT, .streaming = true});
}

static Kept *open(VividChat *c) {
    for (size_t i = c ? c->count : 0; i-- > 0;) if (c->turns[i].turn.streaming) return &c->turns[i];
    return NULL;
}

bool vivid_chat_write(VividChat *c, const char *text) {
    Kept *k = open(c);
    if (!k || !text || !grow(&k->text, text)) return false;
    k->turn.text = k->text.text;
    return true;
}

bool vivid_chat_think(VividChat *c, const char *text) {
    Kept *k = open(c);
    if (!k || !text || !grow(&k->reasoning, text)) return false;
    k->turn.reasoning = k->reasoning.text;
    return true;
}

bool vivid_chat_end(VividChat *c, const char *error) {
    Kept *k = open(c);
    char *kept = NULL;
    if (!k || !copy(error, &kept)) return false;
    free(k->error);
    k->turn.error = k->error = kept;
    k->turn.streaming = false;
    return true;
}
