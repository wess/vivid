#include "theme.h"

const VividTheme *vivid_theme_begin(Vivid *ui, const VividTheme *theme) {
    if (!ui || !ui->building) return NULL;
    const VividTheme *outer = ui->theme;
    const VividTheme *copy = theme ? vivid_copy(ui, theme, sizeof(*theme)) : NULL;
    if (copy) ui->theme = copy;
    return outer;
}

void vivid_theme_end(Vivid *ui, const VividTheme *outer) {
    if (ui && ui->building) ui->theme = outer;
}

VividTheme vivid_theme_scaled(const VividTheme *theme, float factor) {
    VividTheme t = theme ? *theme : vivid_theme_light();
    if (!isfinite(factor) || factor <= 0) return t;
    for (unsigned i = 0; i < 5; ++i) {
        t.text_size[i] *= factor;
        t.spacing[i] *= factor;
        t.radius[i] *= factor;
    }
    return t;
}
