#include "hover.h"

bool vv_hover(Vivid *ui, VvHover *h, bool over, double open_delay, double close_delay) {
    if (h->frame + 1 < ui->frame) *h = (VvHover){0};
    h->frame = ui->frame;
    if (over != h->over) { h->over = over; h->since = ui->time; }
    if (h->hidden) {
        h->open = false;
        h->hidden = over;
        return false;
    }
    if (over == h->open) return h->open;
    const double due = h->since + (over ? open_delay : close_delay);
    if (ui->time >= due) h->open = over;
    else vivid_animate_at(ui, due);
    return h->open;
}

VividKey vv_hover_from(const Vivid *ui, VividId parent, const char *from) {
    if (from && *from) return vivid_key(from);
    while (parent && parent <= ui->count && !ui->nodes[parent].key) parent = ui->nodes[parent].parent;
    return parent && parent <= ui->count ? ui->nodes[parent].key : 0;
}
