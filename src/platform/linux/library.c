#if defined(__linux__)
#include "library.h"

#include <dlfcn.h>
#include <string.h>

bool linux_library(const char *file, const LinuxSymbol *symbols, size_t count) {
    void *library = dlopen(file, RTLD_LAZY | RTLD_LOCAL);
    if (!library) return false;
    for (size_t i = 0; i < count; ++i) {
        void *found = dlsym(library, symbols[i].name);
        if (!found) { dlclose(library); return false; }
        memcpy(symbols[i].slot, &found, sizeof(found));
    }
    return true;
}
#else
typedef int vivid_library_linux_unused;
#endif
