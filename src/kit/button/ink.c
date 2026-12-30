#include "../kit.h"

void vv_button_ink(Vivid *ui, VividId button, VividColor ink) {
    if (button == VV_NONE) return;
    ui->button.id = button;
    ui->button.key = ui->nodes[button].key;
    ui->button.ink = ink;
}

bool vv_button_inside(const Vivid *ui, VividId parent, VividColor *ink) {
    const VividId button = ui->button.id;
    if (!button || parent > ui->count || parent == VV_NONE) return false;
    while (parent > button && ui->nodes[parent].desc.layer <= 0) parent = ui->nodes[parent].parent;
    if (parent != button || ui->nodes[parent].key != ui->button.key) return false;
    *ink = ui->button.ink;
    return true;
}

VividColor vivid_text_color(const Vivid *ui, VividId parent) {
    VividColor ink = vivid_theme(ui)->text;
    vv_button_inside(ui, parent, &ink);
    return ink;
}
