#include "views.h"

#include <vivid/kit.h>

void kitmacros(Vivid *ui, const void *state) {
    (void)state;
    Paper(.border = true, .gap = VV_SM, .shadow = VV_MD, .width = 420, .margin = {8, 8, 8, 8}) {
        Title("Settings", .order = 3);
        Row(.gap = 8, .align = VV_CENTER) {
            PushButton("Save", .variant = VV_LIGHT, .color = VV_DANGER, .size = VV_XS, .action = 1);
            ActionIcon("trash-2", .label = "Delete", .action = 2, .color = VV_RED);
        }
        Label("Row 0", .size = VV_XS, .dimmed = true);
        Label("Row 2", .size = VV_XS, .dimmed = true);
        ToggleSwitch("Wi-Fi", .checked = true, .action = 3);
        Modal("Sure?", .open = true, .action = 4, .size = VV_XS) PushButton("OK", .action = 4, .full = true);
        Paper();
        Panel("Notes", .tab_index = 2) {
            PanelIcon() Icon("star");
            Code("int a;", .block = true, .language = VV_LANGUAGE_C);
            PushButton("Send", .icon = "🚀") Label("now");
        }
    }
}
