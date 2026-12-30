#include "../internal.h"

enum { TIMERS = 4096 };

bool vivid_timer(Vivid *ui, unsigned action, double delay, bool repeat) {
    if (!ui || !isfinite(delay) || delay < 0) return false;
    vivid_timer_stop(ui, action);
    unsigned i = 0;
    while (i < ui->timer_count && ui->timers[i].live) i++;
    if (i == ui->timer_count) {
        if (!vv_reserve((void **)&ui->timers, &ui->timer_capacity, (size_t)i + 1,
            sizeof(*ui->timers), TIMERS))
            return false;
        ui->timer_count++;
    }
    ui->timers[i] = (VvTimer){action, vv_clock(ui) + delay, repeat ? fmax(delay, 0.001) : 0, true};
    return true;
}

void vivid_timer_stop(Vivid *ui, unsigned action) {
    if (!ui) return;
    for (unsigned i = 0; i < ui->timer_count; ++i)
        if (ui->timers[i].action == action) ui->timers[i].live = false;
    while (ui->timer_count && !ui->timers[ui->timer_count - 1].live) ui->timer_count--;
}

bool vv_timers(Vivid *ui, double now) {
    bool any = false;
    const unsigned count = ui->timer_count;
    for (unsigned i = 0; i < count && i < ui->timer_count; ++i) {
        const VvTimer t = ui->timers[i];
        if (!t.live || t.due > now) continue;
        if (t.period > 0) ui->timers[i].due = t.due + t.period > now ? t.due + t.period : now + t.period;
        else ui->timers[i].live = false;
        vv_app_event(ui, (VividEvent){.kind = VV_TIMER, .action = t.action});
        any = true;
    }
    return any;
}

double vv_timers_next(const Vivid *ui) {
    double next = INFINITY;
    for (unsigned i = 0; i < ui->timer_count; ++i)
        if (ui->timers[i].live) next = fmin(next, ui->timers[i].due);
    return next;
}
