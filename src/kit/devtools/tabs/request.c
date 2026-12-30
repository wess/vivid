#include "../devtools.h"

static void pill(Vivid *ui, VvPanel *p, uint64_t at) { (void)ui; p->details = (unsigned)at; }

static void shut(Vivid *ui, VvPanel *p, uint64_t value) {
    (void)ui;
    (void)value;
    p->chosen[VV_DEV_REQUESTS] = 0;
}

static void pairs(Vivid *ui, VividId parent, const VvPanel *p, const char *title,
                  const VividDevPair *list, size_t count) {
    vv_dev_section(ui, parent, p, title);
    for (size_t i = 0; i < count; ++i) vv_dev_pair(ui, parent, p, list[i].name, list[i].value);
    if (!count) vv_dev_pair(ui, parent, p, "None", "");
}

static void headers(Vivid *ui, VividId parent, const VvPanel *p, const VividDevRequest *r) {
    static const char *const states[] = {"Pending", "Finished", "Failed", "Canceled"};
    size_t scheme;
    vv_dev_section(ui, parent, p, "General");
    vv_dev_pair(ui, parent, p, "URL", r->url);
    vv_dev_pair(ui, parent, p, "Method", r->method);
    vv_dev_pair(ui, parent, p, "State", states[r->state]);
    if (r->status)
        vv_dev_pair(ui, parent, p, "Status",
            vivid_format(ui, "%d %s", r->status, r->status_text ? r->status_text : ""));
    if (r->error) vv_dev_pair(ui, parent, p, "Error", r->error);
    if (vv_dev_request_scheme(r->url, &scheme) && scheme < 32)
        vv_dev_pair(ui, parent, p, "Scheme", vivid_format(ui, "%.*s", (int)scheme, r->url));
    if (r->protocol) vv_dev_pair(ui, parent, p, "Protocol", r->protocol);
    if (r->address) vv_dev_pair(ui, parent, p, "Address", r->address);
    if (r->priority) vv_dev_pair(ui, parent, p, "Priority", r->priority);
    if (r->source.file) {
        const VividId line = VV_NODE(ui, parent, .flow = VV_ROW, .gap = 8,
            .pad = {3, 8, 3, 8}, .rigid = true);
        VividNode name = vv_dev_words(p, "Started by", p->ink.dim);
        name.width = 104;
        name.rigid = true;
        vivid_node(ui, line, name);
        vv_dev_link(ui, line, p, vv_dev_key(p, "requestsource", 0), r->source, p->ink.accent);
    }
    pairs(ui, parent, p, "Request headers", r->sent, r->sent_count);
    pairs(ui, parent, p, "Response headers", r->received, r->received_count);
}

static bool named(const char *a, const char *b) { return strlen(a) == strlen(b) && vv_dev_has(a, b); }

static void cookies(Vivid *ui, VividId parent, const VvPanel *p, const VividDevPair *list, size_t count,
                    const char *header, bool one) {
    unsigned found = 0;
    for (size_t i = 0; i < count; ++i) {
        if (!named(list[i].name, header)) continue;
        for (const char *c = list[i].value; c && *c && found < 200;) {
            const char *stop = c + strcspn(c, ";"), *equals = memchr(c, '=', (size_t)(stop - c));
            while (c < stop && *c == ' ') c++;
            if (equals && equals > c) {
                vv_dev_pair(ui, parent, p, vivid_format(ui, "%.*s", (int)(equals - c), c),
                    vivid_format(ui, "%.*s", (int)(stop - equals - 1), equals + 1));
                found++;
            }
            c = one || !*stop ? NULL : stop + 1;
        }
    }
    if (!found) vv_dev_pair(ui, parent, p, "None", "");
}

static void sizes(Vivid *ui, VividId parent, const VvPanel *p, const VividDevRequest *r) {
    vv_dev_section(ui, parent, p, "Sizes");
    vv_dev_pair(ui, parent, p, "Transferred", vv_dev_bytes(ui, r->transferred));
    vv_dev_pair(ui, parent, p, "Resource", vv_dev_bytes(ui, r->size));
    if (r->size > r->transferred && r->size) {
        const double saved = 100 * (1 - (double)r->transferred / (double)r->size);
        vv_dev_pair(ui, parent, p, "Saved",
            vivid_format(ui, "%s (%s%%)", vv_dev_bytes(ui, r->size - r->transferred),
            vv_dev_number(ui, saved, 0)));
    }
    vv_dev_pair(ui, parent, p, "Cached", r->cached ? "Yes" : "No");
}

static void timing(Vivid *ui, VividId parent, const VvPanel *p, const VividDevRequest *r) {
    double total = 0, at = 0;
    for (unsigned i = 0; i < VV_DEV_PHASES; ++i) total += r->phases[i];
    vv_dev_section(ui, parent, p, "Timing");
    vv_dev_pair(ui, parent, p, "Started", vv_dev_clock(ui, r->started));
    for (unsigned i = 0; i < VV_DEV_PHASES; ++i) {
        const VividId line = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_CENTER, .gap = 8,
            .pad = {3, 8, 3, 8}, .rigid = true);
        VividNode name = vv_dev_words(p, vv_dev_phases[i], p->ink.dim);
        name.width = 72;
        name.rigid = true;
        vivid_node(ui, line, name);
        const double before = total > 0 ? at / total : 0, part = total > 0 ? r->phases[i] / total : 0;
        const float weights[] = {(float)before, (float)fmax(part, 0.01), (float)(1 - before - part)};
        const VividId track = VV_NODE(ui, line, .width = VV_FLEX(1), .height = 10, .radius = 2,
            .fill = p->ink.stripe, .flow = VV_ROW, .clip = true);
        for (unsigned w = 0; w < 3 && part > 0; ++w) {
            if (weights[w] <= 0.0005f) continue;
            VV_NODE(ui, track, .width = VV_FLEX(weights[w]), .height = 10, .radius = 2,
                .fill = w == 1 ? vv_dev_phase(&p->ink, i) : (VividColor){0});
        }
        VividNode time = vv_dev_code(p, r->phases[i] > 0 ? vv_dev_seconds(ui, r->phases[i]) : "\xe2\x80\x94",
            p->ink.text);
        time.width = 62;
        time.rigid = true;
        time.text_align = VV_TEXT_END;
        vivid_node(ui, line, time);
        at += r->phases[i];
    }
    vv_dev_pair(ui, parent, p, "Total", r->duration > 0 ? vv_dev_seconds(ui, r->duration) : "");
}

static void body(Vivid *ui, VividId parent, const VvPanel *p, const char *title, const char *text) {
    if (!text || !*text) return;
    vv_dev_section(ui, parent, p, title);
    VividNode n = vv_dev_code(p, text, p->ink.text);
    n.wrap = n.rigid = true;
    n.padding = 8;
    n.line_height = 1.45f;
    vivid_node(ui, parent, n);
}

void vv_dev_request(Vivid *ui, VividId parent, VvPanel *p, const VividDevRequest *r) {
    static const VvChoice pills[] = {{"Headers", NULL}, {"Cookies", NULL}, {"Sizes", NULL},
        {"Timing", NULL}, {"Preview", NULL}};
    VividNode head = vv_dev_bar(p, 28, false);
    head.gap = 2;
    head.pad.left = 6;
    head.pad.right = 2;
    const VividId bar = vivid_node(ui, parent, head);
    vv_dev_strip(ui, vv_dev_across(ui, bar, p, "requestparts"), p, "Part of the request", pills, 5,
        p->details, false, pill);
    vv_dev_tool(ui, bar, p, "x", "Close details", false, shut, 0);
    const VividId view = vv_dev_scroll(ui, parent, p, "request", "Details of the request");
    switch (p->details) {
        case 1:
            vv_dev_section(ui, view, p, "Request cookies");
            cookies(ui, view, p, r->sent, r->sent_count, "Cookie", false);
            vv_dev_section(ui, view, p, "Response cookies");
            cookies(ui, view, p, r->received, r->received_count, "Set-Cookie", true);
            break;
        case 2: sizes(ui, view, p, r); break;
        case 3: timing(ui, view, p, r); break;
        case 4:
            body(ui, view, p, "Request body", r->body);
            body(ui, view, p, "Response body", r->reply);
            if (!(r->body && *r->body) && !(r->reply && *r->reply))
                vv_dev_empty(ui, view, p, "No body recorded");
            break;
        default: headers(ui, view, p, r); break;
    }
}
