#include "../internal.h"

enum { SHADOWS = 64 };

bool vv_look_keep(Vivid *ui, VividNode *d) {
    if (!d->look) return true;
    VividLook *look = vivid_copy(ui, d->look, sizeof(*look));
    if (!look) return false;
    if (!look->shadows) look->shadow_count = 0;
    if (look->shadow_count > SHADOWS) { look->shadow_count = SHADOWS; ui->overflow = true; }
    if (look->shadow_count)
        look->shadows = vivid_copy(ui, look->shadows, look->shadow_count * sizeof(*look->shadows));
    d->look = look;
    return look->shadows || !look->shadow_count;
}
