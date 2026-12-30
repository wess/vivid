#if defined(__linux__)
#include "host.h"

/* X11 and xkbcommon use the same numbers for keys. */
VividKeyboardKey linux_key(uint32_t sym) {
    static const struct { uint16_t sym, key; } special[] = {
        {0xff08, VV_BACKSPACE}, {0xff09, VV_TAB}, {0xfe20, VV_TAB}, {0xff0d, VV_ENTER}, {0xff8d, VV_ENTER},
        {0xff1b, VV_ESCAPE}, {0xffff, VV_DELETE}, {0xff50, VV_HOME}, {0xff51, VV_LEFT}, {0xff52, VV_UP},
        {0xff53, VV_RIGHT}, {0xff54, VV_DOWN}, {0xff55, VV_PAGE_UP}, {0xff56, VV_PAGE_DOWN}, {0xff57, VV_END},
        {0xff63, VV_INSERT}, {0xff67, VV_MENU_KEY}, {0x20, VV_SPACE}, {0xff80, VV_SPACE}, {0xff95, VV_HOME},
        {0xff96, VV_LEFT}, {0xff97, VV_UP}, {0xff98, VV_RIGHT}, {0xff99, VV_DOWN}, {0xff9a, VV_PAGE_UP},
        {0xff9b, VV_PAGE_DOWN}, {0xff9c, VV_END}, {0xff9e, VV_INSERT}, {0xff9f, VV_DELETE}, {0xffbd, '='},
    };
    for (size_t i = 0; i < sizeof(special) / sizeof(*special); ++i)
        if (special[i].sym == sym) return (VividKeyboardKey)special[i].key;
    if (sym > ' ' && sym < 127) return (VividKeyboardKey)(sym >= 'A' && sym <= 'Z' ? sym + 32 : sym);
    if (sym >= 0xffaa && sym <= 0xffb9) return (VividKeyboardKey)(sym - 0xff80);
    if (sym >= 0xffbe && sym <= 0xffd5) return (VividKeyboardKey)(VV_F1 + (sym - 0xffbe));
    return (VividKeyboardKey)0;
}

VividKeyboardKey linux_key_place(uint32_t code) {
    static const struct { uint8_t first; char keys[11]; } rows[] = {{24, "qwertyuiop"},
        {38, "asdfghjkl"}, {52, "zxcvbnm"}};
    for (size_t i = 0; i < sizeof(rows) / sizeof(*rows); ++i)
        if (code >= rows[i].first && code < rows[i].first + strlen(rows[i].keys))
            return (VividKeyboardKey)rows[i].keys[code - rows[i].first];
    return (VividKeyboardKey)0;
}
#else
typedef int vivid_key_linux_unused;
#endif
