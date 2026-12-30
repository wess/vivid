#if defined(_WIN32)
#include "host.h"

unsigned win_modifiers(void) {
    static const struct { int key; unsigned bit; } held[] = {
        {VK_SHIFT, VV_SHIFT}, {VK_CONTROL, VV_CONTROL}, {VK_MENU, VV_ALT},
            {VK_LWIN, VV_SUPER}, {VK_RWIN, VV_SUPER}};
    unsigned out = GetKeyState(VK_CAPITAL) & 1 ? VV_CAPS : 0;
    for (size_t i = 0; i < sizeof(held) / sizeof(*held); ++i)
        if (GetKeyState(held[i].key) < 0) out |= held[i].bit;
    return out;
}

static VividKeyboardKey find(WPARAM code) {
    static const unsigned short special[256] = {
        [VK_TAB] = VV_TAB, [VK_RETURN] = VV_ENTER, [VK_SPACE] = VV_SPACE, [VK_ESCAPE] = VV_ESCAPE,
        [VK_BACK] = VV_BACKSPACE, [VK_DELETE] = VV_DELETE, [VK_LEFT] = VV_LEFT, [VK_RIGHT] = VV_RIGHT,
        [VK_UP] = VV_UP, [VK_DOWN] = VV_DOWN, [VK_HOME] = VV_HOME, [VK_END] = VV_END, [VK_PRIOR] = VV_PAGE_UP,
        [VK_NEXT] = VV_PAGE_DOWN, [VK_INSERT] = VV_INSERT, [VK_APPS] = VV_MENU_KEY, [VK_MULTIPLY] = '*',
        [VK_ADD] = '+', [VK_SUBTRACT] = '-', [VK_DECIMAL] = '.', [VK_DIVIDE] = '/',
    };
    static const unsigned char usual[256] = {
        [VK_OEM_1] = ';', [VK_OEM_PLUS] = '=', [VK_OEM_COMMA] = ',', [VK_OEM_MINUS] = '-',
        [VK_OEM_PERIOD] = '.', [VK_OEM_2] = '/', [VK_OEM_3] = '`', [VK_OEM_4] = '[', [VK_OEM_5] = '\\',
        [VK_OEM_6] = ']', [VK_OEM_7] = '\'',
    };
    if (code > 255) return 0;
    if (special[code]) return (VividKeyboardKey)special[code];
    if (code >= VK_F1 && code <= VK_F24) return (VividKeyboardKey)(VV_F1 + (code - VK_F1));
    if (code >= VK_NUMPAD0 && code <= VK_NUMPAD9) return (VividKeyboardKey)('0' + (code - VK_NUMPAD0));
    if (code >= 'A' && code <= 'Z') return (VividKeyboardKey)(code + 32);
    if (code >= '0' && code <= '9') return (VividKeyboardKey)code;
    const UINT c = MapVirtualKeyW((UINT)code, MAPVK_VK_TO_CHAR) & 0x7fffffff;
    return (VividKeyboardKey)(c > ' ' && c < 127 ? (c >= 'A' && c <= 'Z' ? c + 32 : c) : usual[code]);
}

static int look(WPARAM code, unsigned scan, unsigned mods, WCHAR out[8]) {
    enum { LOOK = 4 };
    BYTE keys[256] = {0};
    if (mods & VV_SHIFT) keys[VK_SHIFT] = 0x80;
    if (mods & VV_CONTROL && mods & VV_ALT) keys[VK_CONTROL] = keys[VK_MENU] = 0x80;
    if (mods & VV_CAPS) keys[VK_CAPITAL] = 1;
    return ToUnicodeEx((UINT)code, scan, keys, out, 8, LOOK, GetKeyboardLayout(0));
}

static uint32_t one(WPARAM code, unsigned scan, unsigned mods) {
    WCHAR out[8] = {0};
    const int n = look(code, scan, mods, out);
    return (n == 1 || n < 0) && out[0] > ' ' && (out[0] < 0xd800 || out[0] > 0xdfff) ? out[0] : 0;
}

static bool types(WPARAM code, unsigned scan) {
    WCHAR out[8];
    if (GetKeyState(VK_CONTROL) >= 0 || GetKeyState(VK_MENU) >= 0) return false;
    const int n = look(code, scan, win_modifiers(), out);
    return n < 0 || (n > 0 && out[0] >= ' ' && out[0] != 127);
}

static VividKeyboardKey named(WPARAM code, unsigned scan) {
    const VividKeyboardKey key = find(code);
    return key ? key : vv_character(one(code, scan, 0));
}

static VividKeystroke stroke(const MSG *m, char text[32]) {
    const unsigned scan = (unsigned)(m->lParam >> 16) & 0xff, mods = win_modifiers();
    const bool extended = m->lParam >> 24 & 1;
    VividKeystroke k = {.key = named(m->wParam, scan), .modifiers = mods & ~(unsigned)(VV_CAPS | VV_FUNCTION),
                        .repeat = m->lParam >> 30 & 1, .text = text};
    if (!vv_types(k.key, 0)) return k;
    WCHAR wide[9] = {0};
    const int n = mods & (VV_CONTROL | VV_ALT | VV_SUPER) ? 0 : look(m->wParam, scan, mods, wide);
    if (n > 0 && wide[0] >= ' ' && wide[0] != 127)
        WideCharToMultiByte(CP_UTF8, 0, wide, n, text, 31, NULL, NULL);
    if (k.key == VV_SPACE) return k;
    k.base = one(m->wParam, scan, 0);
    k.typed = one(m->wParam, scan, mods & VV_SHIFT);
    if (!extended) k.position = vv_scan_place(scan);
    return k;
}

uint32_t win_key_at(void *data, VividKeyboardKey us) {
    const unsigned scan = vv_place_scan(us);
    (void)data;
    return scan ? one(MapVirtualKeyW(scan, MAPVK_VSC_TO_VK), scan, 0) : 0;
}

bool win_keyboard(void *data, VividKeyboardLayout *out) {
    static const WCHAR list[] = L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts\\";
    WCHAR id[KL_NAMELENGTH] = L"", path[sizeof(list) / sizeof(*list) + KL_NAMELENGTH], name[128] = L"";
    DWORD bytes = sizeof(name);
    (void)data;
    if (!GetKeyboardLayoutNameW(id) || !id[0]) return false;
    lstrcpyW(path, list);
    lstrcatW(path, id);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, path, L"Layout Text", RRF_RT_REG_SZ, NULL, name, &bytes))
        name[0] = 0;
    char *known = win_utf8(id, -1), *title = win_utf8(name, -1);
    vv_layout_set(out, known, title);
    free(known);
    free(title);
    return out->id[0] != 0;
}

static bool modifier(WPARAM code) {
    return code == VK_SHIFT || code == VK_CONTROL || code == VK_MENU || code == VK_LWIN ||
        code == VK_RWIN || code == VK_CAPITAL;
}

bool win_key(WinApp *app, const MSG *m) {
    if (m->message != WM_KEYDOWN && m->message != WM_SYSKEYDOWN) return false;
    WinWindow *w = NULL;
    for (unsigned i = 0; i < app->count && !w; ++i) if (app->windows[i]->hwnd == m->hwnd) w = app->windows[i];
    if (!w || w->closed || m->wParam == VK_PROCESSKEY || m->wParam == VK_PACKET || modifier(m->wParam))
        return false;
    char text[32] = "";
    VividKeystroke k = stroke(m, text);
    if (!k.key || types(m->wParam, (unsigned)(m->lParam >> 16) & 0xff)) return false;
    if (w->accent) k.text = "";
    w->accent = false;
    win_ime_commit(w);
    const bool used = vivid_keystroke(w->ui, k);
    if (!w->closed) win_ime_settle(w);
    return used;
}

static void character(WinWindow *w, WCHAR unit) {
    uint32_t c = unit;
    if (IS_HIGH_SURROGATE(unit)) { w->high = unit; return; }
    if (IS_LOW_SURROGATE(unit)) {
        if (!w->high) return;
        c = 0x10000 + ((uint32_t)(w->high - 0xd800) << 10) + (unit - 0xdc00u);
    }
    w->high = 0;
    const bool command = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0;
    if (c < ' ' || c == 127 || command) return;
    char text[5] = {0};
    vv_encode(c, text);
    win_ime_commit(w);
    vivid_text(w->ui, text);
}

bool win_type(WinWindow *w, UINT message, WPARAM wp, LPARAM lp) {
    switch (message) {
        case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP: {
            const bool up = message == WM_KEYUP || message == WM_SYSKEYUP;
            const VividKeyboardKey key = up ? named(wp, (unsigned)(lp >> 16) & 0xff) : 0;
            if (modifier(wp)) vivid_modifiers(w->ui, win_modifiers());
            else if (key) vivid_key_up(w->ui, key, win_modifiers());
            return false;
        }
        case WM_CHAR: character(w, (WCHAR)wp); return true;
        case WM_SYSCHAR: return wp != ' ';
        case WM_DEADCHAR: w->accent = true; return true;
        case WM_SETFOCUS:
            vivid_modifiers(w->ui, win_modifiers());
            w->ui->lone.used = true;
            return false;
        case WM_KILLFOCUS: w->high = 0; w->accent = false; return false;
        case WM_INPUTLANGCHANGE:
            if (w->app->layout == (HKL)lp) return false;
            w->app->layout = (HKL)lp;
            vv_keyboard_changed(w->app->hub);
            return false;
        default: return false;
    }
}
#else
typedef int vivid_key_win_unused;
#endif
