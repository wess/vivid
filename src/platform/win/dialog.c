#if defined(_WIN32)
#include "host.h"

#include <commctrl.h>
#include <shlobj.h>
#include <shobjidl.h>

static void results(WinAsk *a, IFileDialog *dialog) {
    IShellItemArray *items = NULL;
    IShellItem *one = NULL;
    DWORD count = 1;
    size_t used = 0;
    if (a->save) { if (FAILED(IFileDialog_GetResult(dialog, &one))) return; }
    else if (FAILED(IFileOpenDialog_GetResults((IFileOpenDialog *)dialog, &items)) ||
             FAILED(IShellItemArray_GetCount(items, &count))) count = 0;
    for (DWORD i = 0; i < count; ++i) {
        WCHAR *path = NULL;
        if (items && FAILED(IShellItemArray_GetItemAt(items, i, &one))) continue;
        if (SUCCEEDED(IShellItem_GetDisplayName(one, SIGDN_FILESYSPATH, &path)))
            win_append(&a->files, &used, path);
        CoTaskMemFree(path);
        RELEASE(IShellItem, one);
    }
    RELEASE(IShellItemArray, items);
}

static void filter(const WinAsk *a, IFileDialog *dialog) {
    WCHAR all[1024] = L"";
    for (unsigned i = 0; i < a->count; ++i) {
        if (wcslen(all) + wcslen(a->list[i]) + 2 > sizeof(all) / sizeof(*all)) break;
        if (i) wcscat(all, L";");
        wcscat(all, a->list[i]);
    }
    if (!*all) return;
    const COMDLG_FILTERSPEC types = {all, all};
    IFileDialog_SetFileTypes(dialog, 1, &types);
    IFileDialog_SetDefaultExtension(dialog, a->list[0] + 2);
}

static void pick(WinAsk *a) {
    IFileDialog *dialog = NULL;
    IShellItem *folder = NULL;
    FILEOPENDIALOGOPTIONS options = 0;
    if (FAILED(CoCreateInstance(a->save ? &CLSID_FileSaveDialog : &CLSID_FileOpenDialog, NULL,
            CLSCTX_INPROC_SERVER, a->save ? &IID_IFileSaveDialog : &IID_IFileOpenDialog, (void **)&dialog)))
        return;
    IFileDialog_GetOptions(dialog, &options);
    options |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | (a->folders && !a->save ? FOS_PICKFOLDERS : 0u) |
               (a->multiple && !a->save ? FOS_ALLOWMULTISELECT : 0u);
    IFileDialog_SetOptions(dialog, options);
    filter(a, dialog);
    if (a->title) IFileDialog_SetTitle(dialog, a->title);
    if (a->button) IFileDialog_SetOkButtonLabel(dialog, a->button);
    if (a->save && a->name) IFileDialog_SetFileName(dialog, a->name);
    if (a->directory &&
        SUCCEEDED(SHCreateItemFromParsingName(a->directory, NULL, &IID_IShellItem, (void **)&folder)))
        IFileDialog_SetFolder(dialog, folder);
    RELEASE(IShellItem, folder);
    if (SUCCEEDED(IFileDialog_Show(dialog, a->owner))) results(a, dialog);
    IFileDialog_Release(dialog);
}

typedef HRESULT (WINAPI *Task)(const TASKDIALOGCONFIG *, int *, int *, BOOL *);

static HANDLE controls(void) {
    WCHAR path[MAX_PATH + 16];
    const UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n >= MAX_PATH) return INVALID_HANDLE_VALUE;
    wcscat(path, L"\\shell32.dll");
    const ACTCTXW context = {.cbSize = sizeof(context), .dwFlags = ACTCTX_FLAG_RESOURCE_NAME_VALID,
        .lpSource = path, .lpResourceName = (LPCWSTR)MAKEINTRESOURCEW(124)};
    return CreateActCtxW(&context);
}

static bool task(const TASKDIALOGCONFIG *config, int *button) {
    const HANDLE context = controls();
    ULONG_PTR cookie = 0;
    const bool active = context != INVALID_HANDLE_VALUE && ActivateActCtx(context, &cookie);
    const Task show = WIN_LOAD(Task, L"comctl32.dll", "TaskDialogIndirect");
    const bool ok = show && (!config || SUCCEEDED(show(config, button, NULL, NULL)));
    if (active) DeactivateActCtx(0, cookie);
    if (context != INVALID_HANDLE_VALUE) ReleaseActCtx(context);
    return ok;
}

bool win_prompt_ready(void) { return task(NULL, NULL); }

static WCHAR *plain(const WCHAR *text) {
    WCHAR *out = malloc((wcslen(text) * 2 + 1) * sizeof(*out)), *to = out;
    if (!out) return NULL;
    for (; *text; ++text) {
        if (*text == '&') *to++ = '&';
        *to++ = *text;
    }
    *to = 0;
    return out;
}

static void prompt(WinAsk *a) {
    enum { FIRST = 1000 };
    TASKDIALOG_BUTTON buttons[8];
    unsigned count = 0;
    int chosen = 0;
    for (; count < a->count && count < 8; ++count) {
        WCHAR *text = plain(a->list[count]);
        if (text) { free(a->list[count]); a->list[count] = text; }
        buttons[count] = (TASKDIALOG_BUTTON){FIRST + (int)count, a->list[count]};
    }
    const TASKDIALOGCONFIG config = {.cbSize = sizeof(config), .hwndParent = a->owner,
        .dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW | TDF_SIZE_TO_CONTENT,
        .dwCommonButtons = count ? 0 : TDCBF_OK_BUTTON, .pszWindowTitle = a->name,
        .pszMainIcon = a->level == VV_CRITICAL ? TD_ERROR_ICON : a->level == VV_WARNING ? TD_WARNING_ICON :
        TD_INFORMATION_ICON, .pszMainInstruction = a->title, .pszContent = a->detail, .cButtons = count,
        .pButtons = count ? buttons : NULL, .nDefaultButton = count ? FIRST : IDOK};
    if (task(&config, &chosen)) a->answer = chosen >= FIRST ? chosen - FIRST : chosen == IDOK ? 0 : -1;
}

void win_dialog(WinAsk *a) {
    const HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (a->prompt) prompt(a);
    else if (SUCCEEDED(com)) pick(a);
    if (SUCCEEDED(com)) CoUninitialize();
}
#else
typedef int vivid_dialog_unused;
#endif
