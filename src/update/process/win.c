#if defined(_WIN32)
#include "../update.h"

#include <windows.h>

static bool quote(char *line, size_t room, size_t *used, const char *s) {
    size_t slashes = 0, at = *used;
#define PUT(c) do { if (at + 1 >= room) return false; line[at++] = (c); } while (0)
    if (at) PUT(' ');
    PUT('"');
    for (;; ++s) {
        if (*s == '\\') { slashes++; continue; }
        /* Slashes count double before a quote. */
        for (size_t n = !*s || *s == '"' ? slashes * 2 : slashes; n; --n) PUT('\\');
        slashes = 0;
        if (!*s) break;
        if (*s == '"') PUT('\\');
        PUT(*s);
    }
    PUT('"');
#undef PUT
    line[at] = 0;
    *used = at;
    return true;
}

static BOOL launch(const wchar_t *program, wchar_t *line, HANDLE nothing, HANDLE out,
                   PROCESS_INFORMATION *process) {
    STARTUPINFOEXW start = {.StartupInfo = {.cb = sizeof(start), .dwFlags = STARTF_USESTDHANDLES,
                                            .hStdInput = nothing, .hStdOutput = out, .hStdError = nothing}};
    HANDLE passed[] = {out, nothing};
    SIZE_T bytes = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &bytes);
    LPPROC_THREAD_ATTRIBUTE_LIST list = malloc(bytes);
    if (!list || !InitializeProcThreadAttributeList(list, 1, 0, &bytes)) { free(list); return FALSE; }
    const BOOL ok = UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, passed,
        sizeof(passed), NULL, NULL);
    start.lpAttributeList = list;
    const BOOL started = ok && CreateProcessW(program, line, NULL, NULL, TRUE,
        CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, NULL, NULL, &start.StartupInfo, process);
    DeleteProcThreadAttributeList(list);
    free(list);
    return started;
}

int vv_process(const char *const *arguments, VvSink sink, void *context, const atomic_bool *cancel) {
    enum { PATIENCE = 100 };
    static const wchar_t prefix[] = L"\\curl.exe";
    char line[8192];
    wchar_t wide[8192], program[MAX_PATH + 16];
    size_t used = 0;
    for (size_t i = 0; arguments[i]; ++i) if (!quote(line, sizeof(line), &used, arguments[i])) return -1;
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line, -1, wide, 8192)) return -1;
    /* The system's curl, and never one from the current folder. */
    const bool curl = !strcmp(arguments[0], "curl");
    const UINT folder = GetSystemDirectoryW(program, MAX_PATH);
    if (!folder || folder >= MAX_PATH) return -1;
    memcpy(program + folder, prefix, sizeof(prefix));
    SECURITY_ATTRIBUTES shared = {.nLength = sizeof(shared), .bInheritHandle = TRUE};
    HANDLE out = NULL, in = NULL;
    if (!CreatePipe(&out, &in, &shared, 65536)) return -1;
    SetHandleInformation(out, HANDLE_FLAG_INHERIT, 0);
    HANDLE nothing = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
        &shared, OPEN_EXISTING, 0, NULL);
    PROCESS_INFORMATION process;
    const BOOL started = nothing != INVALID_HANDLE_VALUE &&
        launch(curl ? program : NULL, wide, nothing, in, &process);
    CloseHandle(in);
    if (nothing != INVALID_HANDLE_VALUE) CloseHandle(nothing);
    if (!started) { CloseHandle(out); return -1; }
    CloseHandle(process.hThread);
    uint8_t data[65536];
    bool stopped = false;
    for (;;) {
        DWORD ready = 0, n = 0;
        if (cancel && atomic_load(cancel)) { stopped = true; break; }
        if (!PeekNamedPipe(out, NULL, 0, NULL, &ready, NULL)) break;
        if (!ready) { WaitForSingleObject(process.hProcess, PATIENCE / 10); continue; }
        if (!ReadFile(out, data, sizeof(data), &n, NULL) || !n) break;
        if (sink && !sink(context, data, n)) { stopped = true; break; }
    }
    CloseHandle(out);
    if (stopped) TerminateProcess(process.hProcess, 1);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hProcess);
    return stopped ? -1 : (int)code;
}
#else
typedef int VvNoWindowsProcess;
#endif
