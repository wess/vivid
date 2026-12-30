#include "tree.h"
#include <vivid/editor.h>

static void rect(VvFacts *f, const char *place, const char *size, VividRect r) {
    char a[VV_DECIMAL], b[VV_DECIMAL];
    if (place) vv_dev_fact(f, place, "%s, %s", vv_dev_short(a, r.x), vv_dev_short(b, r.y));
    if (size) vv_dev_fact(f, size, "%s \xc3\x97 %s", vv_dev_short(a, r.w), vv_dev_short(b, r.h));
}

static void layout(VvFacts *f, const Vivid *ui, VividId id) {
    const VvNode *n = &ui->nodes[id];
    const VividNode *d = &n->desc;
    char a[VV_DECIMAL], b[VV_DECIMAL];
    unsigned children = 0;
    for (VividId child = n->first; child; child = ui->nodes[child].next) children++;
    rect(f, "Position", "Size", n->rect);
    rect(f, NULL, "Visible", n->clip);
    vv_dev_fact(f, "Depth", "%u", n->depth);
    vv_dev_fact(f, "Children", "%u", children);
    if (n->limit_x > 0 || n->limit_y > 0) {
        vv_dev_fact(f, "Scrolled", "%s, %s", vv_dev_short(a, n->scroll_x), vv_dev_short(b, n->scroll_y));
        vv_dev_fact(f, "Scroll limit", "%s, %s", vv_dev_short(a, n->limit_x), vv_dev_short(b, n->limit_y));
    }
    if (n->text) {
        vv_dev_fact(f, "Text size", "%s", vv_dev_short(a, vv_font_size(d)));
        vv_dev_fact(f, "Line height", "%s", vv_dev_short(a, n->text->line));
        vv_dev_fact(f, "Lines", "%u", n->text->count);
        vv_dev_fact(f, "Text width", "%s", vv_dev_short(a, n->text->natural));
    }
}

static void quoted(VvFacts *f, const char *name, const char *text) {
    if (text && *text) vv_dev_fact(f, name, "%.200s", text);
}

/* A text field only shows how much it holds, and nothing when that is secret. */
static void field(VvFacts *f, const VividNode *d) {
    if (vv_editor_secret(d->editor)) { vv_dev_fact(f, "Value", "Hidden"); return; }
    vv_dev_fact(f, "Value", "%zu bytes", strlen(vivid_editor_text(d->editor)));
}

static void attributes(VvFacts *f, const Vivid *ui, VividId id) {
    const VvNode *n = &ui->nodes[id];
    const VividNode *d = &n->desc;
    char a[VV_DECIMAL];
    vv_dev_fact(f, "Role", "%s", (unsigned)d->role < VV_ROLES ? vv_dev_role_names[d->role] : "");
    quoted(f, "Key", d->key);
    if (n->key) vv_dev_fact(f, "Identifier", "%016llx", (unsigned long long)n->key);
    quoted(f, "Label", d->label);
    if (d->editor) field(f, d);
    else if (d->role != VV_TEXTBOX && d->role != VV_COMBOBOX) quoted(f, "Text", d->text);
    quoted(f, "Placeholder", d->placeholder);
    quoted(f, "Tooltip", d->tooltip);
    if (d->action) vv_dev_fact(f, "Action", "%u", d->action);
    if (d->index) vv_dev_fact(f, "Index", "%lld", (long long)d->index);
    if (d->handler) vv_dev_fact(f, "Handler", "Yes");
    if (d->checked) vv_dev_fact(f, "Checked", "Yes");
    if (d->disabled) vv_dev_fact(f, "Disabled", "Yes");
    if (d->role == VV_SLIDER) vv_dev_fact(f, "Value", "%s", vv_dev_short(a, d->value));
    if (d->role == VV_PROGRESS) vv_dev_fact(f, "Progress", "%s", vv_dev_short(a, d->progress));
    if (d->focusable) vv_dev_fact(f, "Focusable", "Yes");
    if (d->tab_index) vv_dev_fact(f, "Tab index", "%d", d->tab_index);
    if (d->trap) vv_dev_fact(f, "Traps focus", "Yes");
    quoted(f, "Scope", d->scope);
    quoted(f, "Drag", d->drag);
    quoted(f, "Accepts", d->accept);
    if (d->image.generation) vv_dev_fact(f, "Image", "Yes");
}

void vv_dev_detail_read(VvDetail *out, const Vivid *ui, VividId id) {
    memset(out, 0, sizeof(*out));
    if (id > ui->count) return;
    const VvNode *n = &ui->nodes[id];
    out->live = true;
    out->rect = id ? n->rect : (VividRect){0, 0, ui->width, ui->height};
    if (!id) {
        rect(&out->layout, NULL, "Size", out->rect);
        char scale[VV_DECIMAL];
        vv_dev_fact(&out->layout, "Scale", "%s", vv_dev_short(scale, ui->scale));
        quoted(&out->attributes, "Title", ui->app.title);
        return;
    }
    vv_dev_styles_read(&out->styles, &n->desc);
    layout(&out->layout, ui, id);
    attributes(&out->attributes, ui, id);
}
