#include "model.h"

int main(int argc, char **argv) {
    Kitchen state = kitchen_initial();
    const VividApp app = {.title = "KitchenSink", .width = 1060, .height = 730,
        .nodes = 1280, .instances = 2048, .clear = VV_COLOR(0x151d1f), .view = kitchen_view, .update = kitchen_update};
    return vivid_run(&app, &state, argc, argv);
}
