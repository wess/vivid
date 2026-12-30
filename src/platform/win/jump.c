#if defined(_WIN32)
#include "host.h"

#include <propsys.h>
#include <shlobj.h>
#include <shobjidl.h>

enum { MOST = 32 };
static const PROPERTYKEY title = {{0xf29f85e0, 0x4ff9, 0x1068, {0xab, 0x91, 0x08, 0x00, 0x2b,
    0x27, 0xb3, 0xd9}}, 2};
static const PROPERTYKEY separator = {{0x9f4c2855, 0x9f79, 0x4b39, {0xa8, 0xd0, 0xe1, 0xd4, 0x2d,
    0xe1, 0xd5, 0xf3}}, 6};
static const WCHAR message[] = L"VividAction";

struct WinJump { unsigned actions[MOST], count, asked; };

WCHAR *win_identity(const Vivid *ui) {
    if (ui->app.id) return win_wide(ui->app.id);
    char *path = win_app_path(NULL);
    WCHAR *out = win_wide(path);
    free(path);
    return out;
}

static bool set(IShellLinkW *link, const PROPERTYKEY *key, PROPVARIANT value) {
    IPropertyStore *store = NULL;
    if (FAILED(IShellLinkW_QueryInterface(link, &IID_IPropertyStore, (void **)&store))) return false;
    const bool ok = SUCCEEDED(IPropertyStore_SetValue(store, key, &value)) &&
        SUCCEEDED(IPropertyStore_Commit(store));
    RELEASE(IPropertyStore, store);
    return ok;
}

static IShellLinkW *entry(const VividMenuItem *item, const WCHAR *program) {
    IShellLinkW *link = NULL;
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
            &IID_IShellLinkW, (void **)&link))) return NULL;
    bool ok;
    if (item->label) {
        WCHAR arguments[32], *label = win_wide(item->label);
        swprintf(arguments, 32, L"--action %u", item->action);
        ok = label && SUCCEEDED(IShellLinkW_SetPath(link, program)) &&
            SUCCEEDED(IShellLinkW_SetArguments(link, arguments)) &&
            SUCCEEDED(IShellLinkW_SetIconLocation(link, program, 0)) &&
            set(link, &title, (PROPVARIANT){.vt = VT_LPWSTR, .pwszVal = label});
        free(label);
    } else ok = set(link, &separator, (PROPVARIANT){.vt = VT_BOOL, .boolVal = VARIANT_TRUE});
    if (!ok) RELEASE(IShellLinkW, link);
    return link;
}

typedef struct { VividMenuItem items[MOST * 2]; unsigned count; } Row;
static void collect(WinJump *jump, Row *row, const VividMenuItem *items, size_t count, unsigned depth) {
    for (size_t i = 0; items && i < count && jump->count < MOST && row->count < MOST * 2; ++i) {
        const VividMenuItem *item = &items[i];
        if (item->items) { if (depth < 8) collect(jump, row, item->items, item->count, depth + 1); continue; }
        if (item->disabled || item->system || (item->label && !item->action)) continue;
        row->items[row->count++] = *item;
        if (item->label) jump->actions[jump->count++] = item->action;
    }
}

static bool publish(ICustomDestinationList *list, const Row *row, const WCHAR *program) {
    IObjectArray *removed = NULL, *array = NULL;
    IObjectCollection *tasks = NULL;
    UINT slots = 0;
    bool ok = SUCCEEDED(ICustomDestinationList_BeginList(list, &slots, &IID_IObjectArray,
        (void **)&removed)) &&
        SUCCEEDED(CoCreateInstance(&CLSID_EnumerableObjectCollection, NULL, CLSCTX_INPROC_SERVER,
        &IID_IObjectCollection, (void **)&tasks));
    if (ok) {
        for (unsigned i = 0; i < row->count; ++i) {
            IShellLinkW *link = entry(&row->items[i], program);
            if (link) IObjectCollection_AddObject(tasks, (IUnknown *)link);
            RELEASE(IShellLinkW, link);
        }
        ICustomDestinationList_AppendKnownCategory(list, KDC_RECENT);
        ok = SUCCEEDED(IObjectCollection_QueryInterface(tasks, &IID_IObjectArray, (void **)&array)) &&
             (!row->count || SUCCEEDED(ICustomDestinationList_AddUserTasks(list, array))) &&
             SUCCEEDED(ICustomDestinationList_CommitList(list));
    }
    RELEASE(IObjectArray, array);
    RELEASE(IObjectCollection, tasks);
    RELEASE(IObjectArray, removed);
    return ok;
}

bool win_dock_menu(void *data, Vivid *ui, const VividMenuItem *items, size_t count) {
    WinApp *app = data;
    ICustomDestinationList *list = NULL;
    char *path = win_app_path(NULL);
    WCHAR *program = win_wide(path), *id = win_wide(app->main->app.id);
    (void)ui;
    free(path);
    Row row = {.count = 0};
    if (!app->jump) app->jump = calloc(1, sizeof(*app->jump));
    if (app->jump) { app->jump->count = 0; collect(app->jump, &row, items, count, 0); }
    const bool pumping = app->pumping;
    app->pumping = true;
    bool ok = app->jump && program &&
        SUCCEEDED(CoCreateInstance(&CLSID_DestinationList, NULL, CLSCTX_INPROC_SERVER,
        &IID_ICustomDestinationList, (void **)&list));
    if (ok) {
        if (id) ICustomDestinationList_SetAppID(list, id);
        ok = row.count ? publish(list, &row, program) :
            SUCCEEDED(ICustomDestinationList_DeleteList(list, id));
    }
    RELEASE(ICustomDestinationList, list);
    app->pumping = pumping;
    free(program);
    free(id);
    win_wake(app);
    return ok;
}

bool win_jump_send(const Vivid *ui, unsigned action) {
    WCHAR *identity = win_identity(ui);
    const HWND other = identity ? FindWindowW(WIN_SERVICE, identity) : NULL;
    free(identity);
    DWORD_PTR taken = 0;
    DWORD process = 0;
    if (!other) return false;
    GetWindowThreadProcessId(other, &process);
    AllowSetForegroundWindow(process);
    return SendMessageTimeoutW(other, RegisterWindowMessageW(message), action, 0, SMTO_ABORTIFHUNG,
        5000, &taken) && taken == 1;
}

/* Any program can send this, so it only takes actions that the menu has. */
bool win_jump_take(WinApp *app, UINT kind, WPARAM action) {
    static UINT known;
    if (!known) known = RegisterWindowMessageW(message);
    if (kind != known || !app->jump) return false;
    for (unsigned i = 0; i < app->jump->count; ++i) {
        if (app->jump->actions[i] != action) continue;
        app->jump->asked = app->jump->actions[i];
        win_wake(app);
        return true;
    }
    return false;
}

void win_jump_run(WinApp *app) {
    const unsigned action = app->jump ? app->jump->asked : 0;
    Vivid *ui = action ? win_front(app) : NULL;
    if (!ui) return;
    app->jump->asked = 0;
    vivid_invoke(ui, action);
}
#else
typedef int vivid_jump_unused;
#endif
