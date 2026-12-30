#include "views.h"

#include <string.h>

static bool update(void *state, VividEvent event) {
    (void)state;
    (void)event;
    return false;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    static const struct { const char *name; VividView view; } views[] = {
        {"macros", macros}, {"lowered", lowered}, {"kitmacros", kitmacros}, {"kitlowered", kitlowered}};
    VividApp app = {.title = "View", .width = 420, .height = 400, .update = update};
    for (size_t i = 0; i < sizeof(views) / sizeof(*views); ++i)
        if (!strcmp(argv[1], views[i].name)) app.view = views[i].view;
    if (!app.view) return 2;
    int state = 0;
    return vivid_run(&app, &state, argc - 1, argv + 1);
}
