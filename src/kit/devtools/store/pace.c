#include "store.h"

enum { GAPS = 32 };
typedef struct { double last; float gaps[GAPS]; unsigned count, next; } Pace;
static const double pause = 0.1;

static Pace *pace(Vivid *ui) {
    return vivid_state(ui, vivid_subkey(vivid_key("devtools"), "pace"), sizeof(Pace), NULL);
}

void vv_dev_pace(const VvDev *dev, Vivid *ui) {
    Pace *p = pace(ui);
    if (!p) return;
    const double now = vv_dev_now(dev), gap = now - p->last;
    p->last = now;
    if (gap <= 0 || gap > pause) { p->count = p->next = 0; return; }
    p->gaps[p->next] = (float)gap;
    p->next = (p->next + 1) % GAPS;
    if (p->count < GAPS) p->count++;
}

double vivid_dev_rate(Vivid *ui) {
    const VvDev *dev = vv_dev(ui);
    const Pace *p = dev ? pace(ui) : NULL;
    double sum = 0;
    if (!p || p->count < 2 || vv_dev_now(dev) - p->last > pause) return 0;
    for (unsigned i = 0; i < p->count; ++i) sum += (double)p->gaps[i];
    return p->count / sum;
}
