#include "../internal.h"

#include <stdarg.h>

void *vivid_copy(Vivid *ui, const void *data, size_t bytes) {
    if (!ui || (!data && bytes)) return NULL;
    void *copy = vv_alloc(&ui->arena, bytes);
    if (copy && bytes) memcpy(copy, data, bytes);
    if (!copy) ui->overflow = true;
    return copy;
}

char *vivid_format(Vivid *ui, const char *format, ...) {
    if (!ui || !format) return NULL;
    va_list args, again;
    va_start(args, format);
    va_copy(again, args);
    const int length = vsnprintf(NULL, 0, format, args);
    char *text = length < 0 ? NULL : vv_alloc(&ui->arena, (size_t)length + 1);
    if (text) vsnprintf(text, (size_t)length + 1, format, again);
    va_end(again);
    va_end(args);
    return text;
}

static bool keep(Vivid *ui, const char **text) {
    if (!*text) return true;
    *text = vv_string(&ui->arena, *text, strlen(*text));
    return *text != NULL;
}

static bool keep_spans(Vivid *ui, VividNode *d) {
    if (!d->spans || !d->span_count) { d->spans = NULL; d->span_count = 0; return true; }
    if (d->span_count > SIZE_MAX / sizeof(VividSpan)) return false;
    VividSpan *spans = vivid_copy(ui, d->spans, d->span_count * sizeof(*spans));
    if (!spans) return false;
    for (size_t i = 0; i < d->span_count; ++i)
        if (!keep(ui, &spans[i].font) || !keep(ui, &spans[i].features)) return false;
    d->spans = spans;
    return true;
}

static bool keep_strings(Vivid *ui, VividNode *d) {
    if (d->tracks && d->columns && d->columns <= 1024) {
        d->tracks = vivid_copy(ui, d->tracks, d->columns * sizeof(*d->tracks));
        if (!d->tracks) return false;
    } else {
        d->tracks = NULL;
    }
    return keep(ui, &d->text) && keep(ui, &d->label) && keep(ui, &d->key) && keep(ui, &d->font) &&
        keep(ui, &d->features) && keep(ui, &d->tooltip) && keep(ui, &d->scope) && keep(ui, &d->drag) &&
        keep(ui, &d->accept) && keep(ui, &d->placeholder) && keep_spans(ui, d) && vv_input_keep(ui, d);
}

void vivid_here(Vivid *ui, const char *name, const char *file, int line) {
    VvProbe *probe = ui ? atomic_load_explicit(&ui->hub->probe, memory_order_relaxed) : NULL;
    if (probe) probe->here(probe, ui, name, file, line);
}

VividId vivid_node(Vivid *ui, VividId parent, VividNode desc) {
    if (!ui || !ui->building || parent > ui->count) return VV_NONE;
    const VividKey key = desc.id ? desc.id : vivid_key(desc.key);
    if (ui->count >= ui->app.nodes || ui->nodes[parent].depth >= VV_DEPTH || (desc.action && !key) ||
            !vv_reserve((void **)&ui->nodes, &ui->node_capacity, (size_t)ui->count + 2, sizeof(*ui->nodes),
            VV_MAX_NODES + 1) || !keep_strings(ui, &desc) || !vv_look_keep(ui, &desc) ||
            !vv_share_keep(ui, &desc) || (desc.editor && !vv_editor_hold(ui, desc.editor))) {
        ui->overflow = true;
        return VV_NONE;
    }
    ui->listens |= desc.listen;
    ui->captures |= desc.capture;
    const VividId id = ++ui->count;
    VvNode *n = &ui->nodes[id], *p = &ui->nodes[parent];
    n->desc = desc;
    memset((char *)n + sizeof(n->desc), 0, sizeof(*n) - sizeof(n->desc));
    n->key = key;
    n->parent = parent;
    n->depth = p->depth + 1;
    n->narrow = -1;
    n->theme = ui->theme;
    n->scope = desc.scope ? ++ui->scoped : p->scope;
    if (p->last) ui->nodes[p->last].next = id;
    else p->first = id;
    p->last = id;
    p->shared |= desc.share != NULL;
    if (desc.layer > 0) {
        if (!vv_reserve((void **)&ui->layers, &ui->layer_capacity, (size_t)ui->layer_count + 1,
                        sizeof(*ui->layers), VV_MAX_NODES)) ui->overflow = true;
        else ui->layers[ui->layer_count++] = id;
    }
    return id;
}
