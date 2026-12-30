#include "../kit.h"
#include <vivid/kit/shell.h>

VividScale vivid_breakpoint_of(float width) {
    return width >= 1280 ? VV_XL : width >= 1024 ? VV_LG : width >= 768 ? VV_MD :
        width >= 640 ? VV_SM : VV_XS;
}

VividScale vivid_breakpoint(const Vivid *ui) { return vivid_breakpoint_of(vivid_width(ui)); }

float vivid_responsive_at(VividScale at, VividResponsive v) {
    const float steps[] = {v.base, v.sm, v.md, v.lg, v.xl};
    int i = at < VV_XS ? 0 : at > VV_XL ? 4 : (int)at - VV_XS;
    while (i > 0 && steps[i] == 0) --i;
    return fmaxf(0, steps[i]);
}

float vivid_responsive(const Vivid *ui, VividResponsive v) {
    return vivid_responsive_at(vivid_breakpoint(ui), v);
}
