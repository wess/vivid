static WinApp *app_of(const Vivid *ui) { return ui->hub->host_data; }
static HWND window_of(const Vivid *ui) { return vivid_window_native(ui).window; }

static void hold(unsigned mods) {
    BYTE keys[256] = {0};
    if (mods & VV_SHIFT) keys[VK_SHIFT] = keys[VK_LSHIFT] = 0x80;
    if (mods & VV_CONTROL) keys[VK_CONTROL] = keys[VK_LCONTROL] = 0x80;
    if (mods & VV_ALT) keys[VK_MENU] = keys[VK_LMENU] = 0x80;
    SetKeyboardState(keys);
}

static bool strike(Vivid *ui, unsigned code, unsigned mods, bool repeat) {
    const UINT scan = MapVirtualKeyW(code, MAPVK_VK_TO_VSC);
    MSG m = {.hwnd = window_of(ui), .message = mods & VV_ALT ? WM_SYSKEYDOWN : WM_KEYDOWN, .wParam = code,
             .lParam = 1 | (LPARAM)scan << 16 | (LPARAM)repeat << 30};
    hold(mods);
    const bool used = win_key(app_of(ui), &m);
    if (!used) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
        while (PeekMessageW(&m, window_of(ui), WM_CHAR, WM_DEADCHAR, PM_REMOVE)) DispatchMessageW(&m);
    }
    hold(0);
    return used;
}

static void keys(Vivid *ui) {
    vivid_bind(ui, "j k", SAVE, "editor");
    vivid_bind(ui, "ctrl-j", REFUSED, NULL);
    vivid_focus(ui, "editor");
    CHECK(strike(ui, 'J', 0, false) && vivid_waiting(ui) && !vivid_editor_length(s.editor));
    CHECK(!strike(ui, 'X', 0, false));
    strike(ui, 'J', VV_SHIFT, false);
    CHECK(holds("jxJ") && !s.invoked[SAVE]);
    strike(ui, 'J', 0, false);
    strike(ui, 'K', 0, false);
    CHECK(holds("") && s.invoked[SAVE] == 1);
    strike(ui, 'J', 0, false);
    for (int i = 0; i < 3; ++i) strike(ui, 'J', 0, true);
    strike(ui, VK_SPACE, 0, false);
    CHECK(holds("jjjj "));
    CHECK(!strike(ui, 'J', VV_CONTROL, true) && s.invoked[REFUSED] == 1 && s.keys == 1 &&
        s.key.keyboard == 'j' && s.key.modifiers == VV_CONTROL && s.key.repeat);
    strike(ui, VK_LEFT, 0, false);
    vivid_focus(ui, "field");
    strike(ui, 'Q', 0, false);
    CHECK(!strcmp(s.text, "q") && holds(""));
}

static void layouts(Vivid *ui) {
    VividKeyboardLayout now;
    CHECK(vivid_keyboard_layout(ui, &now) && strlen(now.id) == 8 && now.name[0]);
    vivid_bind_with(ui, (VividBinding){.keys = "ctrl-/", .action = PLACE, .position = true});
    strike(ui, VK_OEM_2, VV_CONTROL, false);
    CHECK(s.invoked[PLACE] == 1);
    if (strcmp(now.id, "00000409")) return;
    CHECK(!strcmp(vivid_shortcut(ui, PLACE), "Ctrl+/"));
    for (const char *c = "asdfghjkl;'zxcvbnm,./qwertyuiop[]\\1234567890-=`"; *c; ++c) {
        const uint32_t there = ui->hub->host->key_at(ui->hub->host_data, (VividKeyboardKey)*c);
        if (there != (uint32_t)*c) fprintf(stderr, "%c is %x\n", *c, there);
        CHECK(there == (uint32_t)*c);
    }
    s.layouts = 0;
    SendMessageW(window_of(ui), WM_INPUTLANGCHANGE, 0, (LPARAM)GetKeyboardLayout(0));
    CHECK(!s.layouts);
    SendMessageW(window_of(ui), WM_INPUTLANGCHANGE, 0, 0x04070407);
    SendMessageW(window_of(ui), WM_INPUTLANGCHANGE, 0, 0x04070407);
    CHECK(s.layouts == 1);
    SendMessageW(window_of(ui), WM_INPUTLANGCHANGE, 0, (LPARAM)GetKeyboardLayout(0));
}

static void pointers(Vivid *ui) {
    const VividRect r = rect_of(ui, "list");
    const float scale = (float)GetDpiForWindow(window_of(ui)) / USER_DEFAULT_SCREEN_DPI;
    POINT at = {(LONG)((r.x + 5) * scale), (LONG)((r.y + 5) * scale)};
    const LPARAM inside = MAKELPARAM(at.x, at.y);
    ui->shown.active = false;
    SendMessageW(window_of(ui), WM_MOUSEACTIVATE, (WPARAM)window_of(ui),
        MAKELPARAM(HTCLIENT, WM_LBUTTONDOWN));
    ui->shown.active = true;
    SendMessageW(window_of(ui), WM_LBUTTONDOWN, 0, inside);
    CHECK(s.down.kind == VV_POINTER_DOWN && s.down.first);
    SendMessageW(window_of(ui), WM_LBUTTONUP, 0, inside);
    SendMessageW(window_of(ui), WM_LBUTTONDOWN, 0, inside);
    CHECK(!s.down.first);
    SendMessageW(window_of(ui), WM_LBUTTONUP, 0, inside);
    ClientToScreen(window_of(ui), &at);
    for (int part = 0; part < 2; ++part) {
        s.wheel = (VividEvent){0};
        SendMessageW(window_of(ui), WM_MOUSEWHEEL, MAKEWPARAM(0, part ? 30 : WHEEL_DELTA),
            MAKELPARAM(at.x, at.y));
        CHECK(s.wheel.kind == VV_WHEEL && s.wheel.precise == (part == 1) && s.wheel.phase == VV_PHASE_NONE);
    }
}

static void play(Vivid *ui) {
    keys(ui);
    layouts(ui);
    pointers(ui);
}

static void CALLBACK tick(HWND hwnd, UINT message, UINT_PTR id, DWORD time) {
    (void)hwnd; (void)message; (void)time;
    KillTimer(NULL, id);
    run();
}

static void soon(void) { SetTimer(NULL, 0, 100, tick); }
