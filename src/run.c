#include "internal.h"

#include <errno.h>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

double vv_now(void) {
#if defined(_WIN32)
    LARGE_INTEGER clock, frequency;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&clock);
    return (double)clock.QuadPart / (double)frequency.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
#endif
}

static unsigned number(const char *s, unsigned cap) {
    if (!s || *s < '0' || *s > '9') return 0;
    char *end;
    errno = 0;
    unsigned long value = strtoul(s, &end, 10);
    return !*end && !errno && value <= cap ? (unsigned)value : 0;
}

static VividKeyboardKey key(const char *name) {
    const char *const keys[] = {"", "tab", "enter", "space", "escape", "backspace", "delete",
                               "left", "right", "up", "down", "home", "end"};
    for (unsigned i = 1; i < sizeof(keys) / sizeof(*keys); ++i)
        if (!strcmp(name, keys[i])) return (VividKeyboardKey)i;
    return 0;
}

static int headless(Vivid *ui, int argc, char **argv) {
    float w = ui->app.width ? (float)ui->app.width : 1024;
    float h = ui->app.height ? (float)ui->app.height : 720;
    float scale = 1;
    const char *png = NULL, *tree = NULL;
    unsigned bench = 0;
    double time = 0;
    if (!vivid_frame(ui, w, h, scale, time)) return 1;
    for (int i = 1; i < argc; ++i) {
        const char *option = argv[i];
        if (i + 1 == argc) { fprintf(stderr, "Missing argument for %s\n", option); return 2; }
        const char *arg = argv[++i];
        if (!strcmp(option, "--size")) {
            unsigned width, height;
            char extra;
            if (sscanf(arg, "%4ux%4u%c", &width, &height, &extra) != 2 ||
                !width || !height || width > 4096 || height > 4096) return 2;
            w = (float)width; h = (float)height;
        } else if (!strcmp(option, "--scale")) {
            char *end;
            scale = strtof(arg, &end);
            if (*end || !isfinite(scale) || scale < 1 || scale > 4) return 2;
        } else if (!strcmp(option, "--png")) png = arg;
        else if (!strcmp(option, "--tree")) tree = arg;
        else if (!strcmp(option, "--bench")) {
            bench = number(arg, 1000000);
            if (!bench) return 2;
        } else if (!strcmp(option, "--press")) {
            if (!vivid_activate(ui, arg)) { fprintf(stderr, "No action for %s\n", arg); return 2; }
        } else if (!strcmp(option, "--focus")) {
            if (!vivid_focus(ui, arg)) { fprintf(stderr, "Cannot focus %s\n", arg); return 2; }
        } else if (!strcmp(option, "--text")) {
            if (!vivid_text(ui, arg)) return 2;
        } else if (!strcmp(option, "--key")) {
            VividKeyboardKey k = key(arg);
            if (!k) return 2;
            vivid_keyboard(ui, k, 0);
        } else if (!strcmp(option, "--pointer") || !strcmp(option, "--wheel")) {
            float x, y, delta;
            char extra;
            if (!strcmp(option, "--pointer")) {
                if (sscanf(arg, "%f,%f%c", &x, &y, &extra) != 2) return 2;
                vivid_pointer(ui, x, y, 1);
                vivid_pointer(ui, x, y, 0);
            } else {
                if (sscanf(arg, "%f,%f,%f%c", &x, &y, &delta, &extra) != 3) return 2;
                vivid_wheel(ui, x, y, delta);
            }
        } else {
            fprintf(stderr, "Unknown option %s\n", option);
            return 2;
        }
        time += 1.0 / 60;
        if (!vivid_frame(ui, w, h, scale, time)) return 1;
    }
    for (unsigned i = 0; i < 180 && vivid_changed(ui); ++i)
        vivid_frame(ui, w, h, scale, time += 1.0 / 60);
    if (bench) {
        const double start = vv_now();
        for (unsigned i = 0; i < bench; ++i) vivid_frame(ui, w, h, scale, time += 1.0 / 60);
        const VividStats s = vivid_stats(ui);
        fprintf(stderr, "%u frames, %.3f us/frame, %u nodes, %u instances, %u glyphs, %zu CPU bytes\n",
                bench, (vv_now() - start) * 1e6 / bench, s.nodes, s.instances, s.glyphs, s.cpu_bytes);
    }
    if (tree) {
        FILE *file = !strcmp(tree, "-") ? stdout : fopen(tree, "w");
        bool ok = file && vivid_tree(ui, file);
        if (file && file != stdout && fclose(file)) ok = false;
        if (!ok) { fprintf(stderr, "Cannot write tree to %s\n", tree); return 1; }
    }
    if (png && !vivid_png(ui, png)) { fprintf(stderr, "Cannot write PNG to %s\n", png); return 1; }
    if (vivid_stats(ui).overflow) { fputs("Vivid frame capacity exceeded\n", stderr); return 1; }
    return 0;
}

int vivid_run(const VividApp *app, void *state, int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help")) {
        puts("--frames N   Run the native window for N submitted frames\n"
             "--size WxH   Set headless size\n--scale N    Set headless pixel scale\n"
             "--png FILE   Write a PNG\n--tree FILE  Write a JSON tree (use - for stdout)\n"
             "--press KEY  Activate a named control\n--focus KEY  Focus a named control\n"
             "--text TEXT  Type into a focused textbox\n--key NAME   Send a keyboard event\n"
             "--pointer X,Y  Click at coordinates\n--wheel X,Y,DELTA  Scroll\n"
             "--bench N    Measure N headless frame builds");
        return 0;
    }
    unsigned frames = 0;
    bool native = argc <= 1;
    if (argc == 3 && !strcmp(argv[1], "--frames")) {
        frames = number(argv[2], 1000000);
        if (!frames) return 2;
        native = true;
    }
    Vivid *ui = vivid_create(app, state);
    if (!ui) { fputs("Vivid initialization failed\n", stderr); return 1; }
    int result = native ? vv_native(ui, frames) : headless(ui, argc, argv);
    vivid_destroy(ui);
    return result;
}
