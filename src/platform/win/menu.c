#if defined(_WIN32)
#include "host.h"

typedef struct { const WCHAR *label; VividKeyboardKey key; unsigned modifiers; VividCommand command; } Known;

static const Known known[] = {
    [VV_MENU_UNDO] = {L"Undo", 'z', VV_CONTROL, 0}, [VV_MENU_REDO] = {L"Redo", 'z', VV_CONTROL | VV_SHIFT, 0},
    [VV_MENU_CUT] = {L"Cut", 'x', VV_CONTROL, 0}, [VV_MENU_COPY] = {L"Copy", 'c', VV_CONTROL, 0},
    [VV_MENU_PASTE] = {L"Paste", 'v', VV_CONTROL, 0}, [VV_MENU_SELECT_ALL] = {L"Select all", 'a', VV_CONTROL,
    0}, [VV_MENU_MINIMIZE] = {L"Minimize", 0, 0, VV_WINDOW_MINIMIZE}, [VV_MENU_ZOOM] = {L"Maximize", 0, 0,
    VV_WINDOW_ZOOM}, [VV_MENU_FULLSCREEN] = {L"Full screen", 0, 0, VV_WINDOW_FULLSCREEN},
    [VV_MENU_CLOSE] = {L"Close window", 0, 0, VV_WINDOW_CLOSE}, [VV_MENU_QUIT] = {L"Exit", 0, 0, VV_APP_QUIT},
};

static const Known *find(VividSystemItem item) {
    return (size_t)item < sizeof(known) / sizeof(*known) && known[item].label ? &known[item] : NULL;
}

static WCHAR *caption(const VividMenuItem *item, const Known *system) {
    WCHAR *own = win_wide(item->label), *shortcut = win_wide(item->shortcut);
    const WCHAR *label = own ? own : system ? system->label : L"";
    const size_t size = wcslen(label) * 2 + (shortcut ? wcslen(shortcut) : 0) + 2;
    WCHAR *out = malloc(size * sizeof(*out)), *to = out;
    for (; out && *label; ++label) {
        if (*label == '&') *to++ = '&';
        *to++ = *label;
    }
    if (out) *to = 0;
    if (out && shortcut) { wcscat(out, L"\t"); wcscat(out, shortcut); }
    free(shortcut);
    free(own);
    return out;
}

static HMENU build(WinMenu *m, const VividMenuItem *items, size_t count, unsigned depth) {
    const HMENU menu = CreatePopupMenu();
    for (size_t i = 0; menu && items && i < count && depth < 8; ++i) {
        const VividMenuItem *item = &items[i];
        const Known *system = item->system ? find(item->system) : NULL;
        if (!item->label && !item->system) { AppendMenuW(menu, MF_SEPARATOR, 0, NULL); continue; }
        if (item->system && !system && !item->items) continue;
        WCHAR *text = caption(item, system);
        const UINT flags = MF_STRING | (item->disabled ? MF_GRAYED : 0u) | (item->checked ? MF_CHECKED : 0u);
        if (item->items) {
            const HMENU inner = build(m, item->items, item->count, depth + 1);
            if (inner && !AppendMenuW(menu, flags | MF_POPUP, (UINT_PTR)inner, text ? text : L""))
                DestroyMenu(inner);
        } else if (vv_reserve((void **)&m->choices, &m->capacity, (size_t)m->count + 1,
                sizeof(*m->choices), 4096)) {
            m->choices[m->count++] = (WinChoice){item->action, item->system, item->disabled};
            AppendMenuW(menu, flags, m->count, text ? text : L"");
        }
        free(text);
    }
    return menu;
}

bool win_menu_open(WinMenu *m, const VividMenuItem *items, size_t count) {
    *m = (WinMenu){0};
    m->menu = build(m, items, count, 0);
    return m->menu != NULL;
}

void win_menu_check(const WinMenu *m, Vivid *ui) {
    for (unsigned i = 0; ui && i < m->count; ++i) {
        const WinChoice c = m->choices[i];
        if (!c.system)
            EnableMenuItem(m->menu, i + 1,
                MF_BYCOMMAND | (vv_menu_enabled(ui, c.action, c.disabled) ? MF_ENABLED : MF_GRAYED));
    }
}

void win_menu_close(WinMenu *m) {
    if (m->menu) DestroyMenu(m->menu);
    free(m->choices);
    *m = (WinMenu){0};
}

void win_menu_run(WinApp *app, const WinMenu *m, unsigned id) {
    Vivid *ui = win_front(app);
    if (!ui || !id || id > m->count) return;
    const WinChoice choice = m->choices[id - 1];
    const Known *system = choice.system ? find(choice.system) : NULL;
    if (!system) vivid_invoke(ui, choice.action);
    else if (system->key) vv_menu_key(ui, system->key, system->modifiers);
    else win_command(app, ui, system->command);
}
#else
typedef int vivid_menu_win_unused;
#endif
