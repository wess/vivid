#include "../internal.h"

struct VvMessage {
    VvMessage *next;
    unsigned action;
    void *data;
    void (*drop)(void *);
};

VividSender *vv_sender_create(void (*wake)(void *), void *data) {
    VividSender *s = calloc(1, sizeof(*s));
    if (!s) return NULL;
    atomic_init(&s->references, 1);
    atomic_init(&s->queue, NULL);
    atomic_init(&s->closed, false);
    atomic_init(&s->woken, false);
    atomic_init(&s->busy, 0);
    s->wake = wake;
    s->wake_data = data;
    return s;
}

static VvMessage *take(VividSender *s) {
    VvMessage *list = atomic_exchange_explicit(&s->queue, NULL, memory_order_acquire), *ordered = NULL;
    while (list) {
        VvMessage *next = list->next;
        list->next = ordered;
        ordered = list;
        list = next;
    }
    return ordered;
}

static void discard(VvMessage *m) {
    while (m) {
        VvMessage *next = m->next;
        if (m->drop) m->drop(m->data);
        free(m);
        m = next;
    }
}

void vivid_sender_free(VividSender *s) {
    if (!s || atomic_fetch_sub_explicit(&s->references, 1, memory_order_acq_rel) != 1) return;
    discard(take(s));
    free(s);
}

/* Closing waits for a wake in progress, because the host goes away next. */
void vv_sender_close(VividSender *s) {
    if (!s) return;
    atomic_store(&s->closed, true);
    while (atomic_load(&s->busy)) vv_pause();
    discard(take(s));
    vivid_sender_free(s);
}

VividSender *vivid_sender(Vivid *ui) {
    if (!ui) return NULL;
    atomic_fetch_add_explicit(&ui->sender->references, 1, memory_order_relaxed);
    return ui->sender;
}

static void wake(VividSender *s) {
    atomic_fetch_add(&s->busy, 1);
    if (!atomic_load(&s->closed) && !atomic_exchange(&s->woken, true) && s->wake) s->wake(s->wake_data);
    atomic_fetch_sub(&s->busy, 1);
}

bool vivid_send(VividSender *s, unsigned action, void *data, void (*drop)(void *)) {
    VvMessage *m = s && !atomic_load(&s->closed) ? malloc(sizeof(*m)) : NULL;
    if (!m) {
        if (drop) drop(data);
        return false;
    }
    *m = (VvMessage){.action = action, .data = data, .drop = drop};
    m->next = atomic_load_explicit(&s->queue, memory_order_relaxed);
    while (!atomic_compare_exchange_weak_explicit(&s->queue, &m->next, m, memory_order_release,
                                                  memory_order_relaxed)) {}
    wake(s);
    return true;
}

bool vivid_post(Vivid *ui, unsigned action, void *data, void (*drop)(void *)) {
    return vivid_send(ui ? ui->sender : NULL, action, data, drop);
}

void vivid_wake(Vivid *ui) { if (ui) vivid_send(ui->sender, 0, NULL, NULL); }

bool vv_messages(Vivid *ui) {
    atomic_store(&ui->sender->woken, false);
    VvMessage *m = take(ui->sender);
    const bool any = m != NULL;
    while (m) {
        VvMessage *next = m->next;
        if (m->action || m->data)
            vv_app_event(ui, (VividEvent){.kind = VV_MESSAGE, .action = m->action, .data = m->data});
        else ui->dirty = true;
        if (m->drop) m->drop(m->data);
        free(m);
        m = next;
    }
    return any;
}
