#if defined(_WIN32)
#include "host.h"

#include <wincred.h>

/* A percent sign escapes the separator, so pairs can't collide. */
static WCHAR *target(const char *service, const char *account) {
    const size_t n = strlen(service), m = strlen(account);
    char *name = malloc(n * 3 + m + 2), *to = name;
    if (!name) return NULL;
    for (size_t i = 0; i < n; ++i) {
        if (service[i] == ':' || service[i] == '%') to += snprintf(to, 4, "%%%02X", (unsigned)service[i]);
        else *to++ = service[i];
    }
    *to++ = ':';
    memcpy(to, account, m + 1);
    WCHAR *out = win_wide(name);
    free(name);
    return out;
}

bool win_secret_set(void *data, const char *service, const char *account, const void *bytes, size_t n) {
    (void)data;
    if (n > CRED_MAX_CREDENTIAL_BLOB_SIZE) return false;
    WCHAR *name = target(service, account), *user = win_wide(account);
    CREDENTIALW credential = {.Type = CRED_TYPE_GENERIC, .TargetName = name, .CredentialBlobSize = (DWORD)n,
        .CredentialBlob = (LPBYTE)(uintptr_t)bytes, .Persist = CRED_PERSIST_LOCAL_MACHINE, .UserName = user};
    const bool ok = name && user && CredWriteW(&credential, 0);
    free(user);
    free(name);
    return ok;
}

void *win_secret(void *data, const char *service, const char *account, size_t *n) {
    (void)data;
    WCHAR *name = target(service, account);
    CREDENTIALW *found = NULL;
    uint8_t *out = NULL;
    if (name && CredReadW(name, CRED_TYPE_GENERIC, 0, &found)) {
        const size_t size = found->CredentialBlobSize;
        out = malloc(size + 1);
        if (out) {
            if (size) memcpy(out, found->CredentialBlob, size);
            out[size] = 0;
            *n = size;
        }
        if (size) SecureZeroMemory(found->CredentialBlob, size);
        CredFree(found);
    }
    free(name);
    return out;
}

bool win_secret_delete(void *data, const char *service, const char *account) {
    (void)data;
    WCHAR *name = target(service, account);
    const bool ok = name && CredDeleteW(name, CRED_TYPE_GENERIC, 0);
    free(name);
    return ok;
}
#else
typedef int vivid_secret_win_unused;
#endif
