#include "tree.h"

static void drop(void *state) {
    VvTreeState *s = state;
    free(s->rows);
    free(s->text);
    vivid_keys_free(&s->own);
}

VvTreeState *vv_tree_state(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "tree"), sizeof(VvTreeState), drop);
}

static bool add(VvTreeState *s, const VividTreeNode *n, VvTreeRow row) {
    const char *label = n->label ? n->label : "";
    const size_t bytes = strlen(label) + 1;
    if (s->count >= VV_TREE_ROWS || !vv_grow((void **)&s->rows, &s->capacity, s->count, sizeof(*s->rows)))
        return false;
    if (bytes > s->room - s->bytes) {
        size_t room = s->room ? s->room : 256;
        while (room - s->bytes < bytes) { if (room > SIZE_MAX / 2) return false; room *= 2; }
        char *text = realloc(s->text, room);
        if (!text) return false;
        s->text = text;
        s->room = room;
    }
    memcpy(s->text + s->bytes, label, bytes);
    row.label = s->bytes;
    s->bytes += bytes;
    s->rows[s->count++] = row;
    return true;
}

/* A branch that contains itself would never end. */
static bool loops(const VvTreeState *s, size_t up, VividKey id) {
    for (; up != SIZE_MAX; up = s->rows[up].up) if (s->rows[up].id == id) return true;
    return false;
}

static void list(Vivid *ui, VvTreeState *s, const VividTreeView *p, const VividKeys *open) {
    struct { size_t up, index; } stack[VV_TREE_DEPTH];
    unsigned depth = 0;
    s->count = s->bytes = 0;
    stack[0].up = SIZE_MAX;
    stack[0].index = 0;
    for (;;) {
        const size_t up = stack[depth].up;
        VividTreeNode n = {0};
        const VividKey from = up == SIZE_MAX ? 0 : s->rows[up].id;
        const size_t index = stack[depth].index++;
        if (!p->child(ui, from, index, &n, p->data)) {
            if (!depth--) return;
            continue;
        }
        if (!n.id) continue;
        const bool opens = n.branch && !n.disabled && vivid_keys_has(open, n.id) != p->expanded &&
            !loops(s, up, n.id);
        if (!add(s, &n, (VvTreeRow){.id = n.id, .from = from, .index = index, .up = up,
                .depth = (uint16_t)depth, .branch = n.branch, .open = opens, .disabled = n.disabled})) return;
        if (!opens || depth + 1 == VV_TREE_DEPTH) continue;
        depth++;
        stack[depth].up = s->count - 1;
        stack[depth].index = 0;
    }
}

void vv_tree_read(Vivid *ui, VvTreeState *s, const VividTreeView *p, const VividKeys *open) {
    const uint64_t opened = vivid_hash(open->keys, open->count * sizeof(*open->keys)) + p->expanded;
    if (s->read && p->revision && s->revision == p->revision && s->opened == opened) return;
    list(ui, s, p, open);
    s->read = true;
    s->revision = p->revision;
    s->opened = opened;
}

size_t vv_tree_find(const VvTreeState *s, VividKey node) {
    for (size_t i = 0; node && i < s->count; ++i) if (s->rows[i].id == node) return i;
    return SIZE_MAX;
}
