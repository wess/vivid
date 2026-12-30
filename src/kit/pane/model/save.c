#include "../pane.h"

typedef struct { char *out; size_t room, count; } Writer;

static void put(Writer *w, char c) {
    if (w->count + 1 < w->room) w->out[w->count] = c;
    w->count++;
}

static void number(Writer *w, uint64_t value) {
    char digits[20];
    int count = 0;
    do digits[count++] = (char)('0' + value % 10); while (value /= 10);
    while (count) put(w, digits[--count]);
}

static void share(Writer *w, float value) {
    int left = (int)vv_clamp(roundf(value * 10000), 1, 9999);
    put(w, '0');
    put(w, '.');
    for (int unit = 1000; left; left %= unit, unit /= 10) put(w, (char)('0' + left / unit));
}

static void write(Writer *w, const VividPanes *p, uint32_t id) {
    const VvCell *c = vv_cell_of(p, id);
    if (c->split) {
        put(w, c->vertical ? 'v' : 'h');
        share(w, c->ratio);
        put(w, '(');
        write(w, p, c->first);
        put(w, '|');
        write(w, p, c->second);
        put(w, ')');
        return;
    }
    put(w, 'p');
    number(w, c->active);
    put(w, '@');
    for (size_t i = 0; i < c->count; ++i) {
        if (i) put(w, ',');
        number(w, c->items[i]);
    }
}

size_t vivid_panes_save(const VividPanes *p, char *out, size_t room) {
    Writer w = {out, out ? room : 0, 0};
    if (p) write(&w, p, p->root);
    if (w.room) out[w.count < w.room ? w.count : w.room - 1] = 0;
    return w.count;
}
