#include <vivid.h>

typedef struct { unsigned count; } State;
enum { INCREMENT = 1 };

static void view(Vivid *ui, const void *data) {
    const State *state = data;
    char title[32];
    snprintf(title, sizeof(title), "Count: %u", state->count);

    VividId panel = VV_NODE(ui, VV_ROOT,
        .width = VV_FILL, .height = VV_FILL, .padding = 24, .gap = 14,
        .fill = VV_COLOR(0x172426));
    VV_TEXT(ui, panel, title,
        .font_size = 28, .bold = true, .ink = VV_COLOR(0xf4f0e2));
    VV_NODE(ui, panel,
        .key = "increment", .role = VV_BUTTON, .action = INCREMENT,
        .text = "Increment", .width = 112, .height = 36, .padding = 9,
        .radius = 6, .fill = VV_COLOR(0xffc897), .ink = VV_COLOR(0x172426));
}

static bool update(void *data, VividEvent event) {
    State *state = data;
    if (event.kind != VV_PRESS || event.action != INCREMENT) return false;
    *state = (State){.count = state->count + 1};
    return true;
}

int main(int argc, char **argv) {
    State state = {0};
    const VividApp app = {
        .title = "Vivid Counter", .width = 640, .height = 420,
        .clear = VV_COLOR(0x172426), .view = view, .update = update
    };
    return vivid_run(&app, &state, argc, argv);
}
