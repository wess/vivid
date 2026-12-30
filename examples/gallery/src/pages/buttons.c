#include "../page.h"

static const char *const names[] = {"Filled", "Light", "Outline", "Subtle", "Neutral",
    "Transparent", "White"};

static unsigned closed;

static void view(Vivid *ui, VividId parent) {
    Section("PushButton") {
        Examples() for (unsigned i = 0; i < 7; ++i) PushButton(names[i],
            .variant = VV_FILLED + i, .action = 1);
        Examples(.key = "red")
            for (unsigned i = 0; i < 7; ++i)
                PushButton(names[i], .variant = VV_FILLED + i, .color = VV_RED, .action = 1);
        Examples(.key = "sizes")
            for (VividScale s = VV_XS; s <= VV_XL; ++s)
                PushButton("Save", .id = vivid_indexkey(9, s), .size = s, .action = 1);
        Examples(.key = "states") {
            PushButton("With icon", .icon = "plus", .action = 1);
            PushButton("Trailing", .trailing = "arrow-right", .variant = VV_LIGHT, .action = 1);
            PushButton("Loading", .loading = true, .action = 1);
            PushButton("Disabled", .disabled = true, .action = 1);
            PushButton("Round", .radius = VV_SCALE_FULL, .color = VV_TEAL, .action = 1);
        }
    }
    Section("ActionIcon") {
        Examples(.key = "variants") for (unsigned i = 0; i < 7; ++i)
            ActionIcon("heart", .label = names[i], .variant = VV_FILLED + i, .color = VV_PINK, .action = 1);
        Examples(.key = "scales") for (VividScale s = VV_XS; s <= VV_XL; ++s)
            ActionIcon("settings", .id = vivid_indexkey(8, s), .size = s, .variant = VV_NEUTRAL, .action = 1);
    }
    Section("CopyButton") Examples() {
        CopyButton("goose add vivid", .key = "command");
        CopyButton("npub1f4k3", .label = "Copy key", .size = VV_MD, .copied = "Key copied");
        CopyButton("https://example.com", .label = "Copy link", .compact = true);
        CopyButton(NULL, .label = "Nothing to copy");
    }
    Section("CloseButton") Examples() {
        for (VividScale s = VV_XS; s <= VV_XL; ++s)
            CloseButton(.id = vivid_indexkey(7, s), .size = s, .action = 2);
        CloseButton(.label = "Can't close", .disabled = true);
        if (closed) Label(vivid_format(ui, "Pressed %u times", closed), .size = VV_SM, .dimmed = true);
    }
}

static bool update(VividEvent e) {
    if (e.action != 2) return false;
    closed++;
    return true;
}

const Page page_buttons = {"Buttons", "square-mouse-pointer", view, update};
