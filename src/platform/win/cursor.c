#if defined(_WIN32)
#include "host.h"

void win_cursor_set(VividCursor cursor) {
    static const LPCWSTR names[] = {
        [VV_CURSOR_TEXT] = (LPCWSTR)IDC_IBEAM, [VV_CURSOR_CROSSHAIR] = (LPCWSTR)IDC_CROSS,
        [VV_CURSOR_GRABBING] = (LPCWSTR)IDC_SIZEALL, [VV_CURSOR_GRAB] = (LPCWSTR)IDC_HAND,
        [VV_CURSOR_POINTER] = (LPCWSTR)IDC_HAND, [VV_CURSOR_WEST] = (LPCWSTR)IDC_SIZEWE,
        [VV_CURSOR_EAST] = (LPCWSTR)IDC_SIZEWE, [VV_CURSOR_EASTWEST] = (LPCWSTR)IDC_SIZEWE,
        [VV_CURSOR_NORTH] = (LPCWSTR)IDC_SIZENS, [VV_CURSOR_SOUTH] = (LPCWSTR)IDC_SIZENS,
        [VV_CURSOR_NORTHSOUTH] = (LPCWSTR)IDC_SIZENS, [VV_CURSOR_NESW] = (LPCWSTR)IDC_SIZENESW,
        [VV_CURSOR_NWSE] = (LPCWSTR)IDC_SIZENWSE, [VV_CURSOR_COLUMN] = (LPCWSTR)IDC_SIZEWE,
        [VV_CURSOR_ROW] = (LPCWSTR)IDC_SIZENS, [VV_CURSOR_VERTICAL_TEXT] = (LPCWSTR)IDC_IBEAM,
        [VV_CURSOR_FORBIDDEN] = (LPCWSTR)IDC_NO, [VV_CURSOR_NONE] = NULL,
    };
    if (cursor == VV_CURSOR_NONE) { SetCursor(NULL); return; }
    const LPCWSTR name = (size_t)cursor < sizeof(names) / sizeof(*names) ? names[cursor] : NULL;
    SetCursor(LoadCursorW(NULL, name ? name : (LPCWSTR)IDC_ARROW));
}

void win_cursor(void *data, Vivid *ui, VividCursor cursor) {
    const WinWindow *w = win_find(data, ui);
    if (w && w->inside && (!GetCapture() || GetCapture() == w->hwnd)) win_cursor_set(cursor);
}
#else
typedef int vivid_cursor_win_unused;
#endif
