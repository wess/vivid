#include "views.h"

void macros(Vivid *ui, const void *state) {
    (void)state;
    Column(.width = VV_FILL, .height = VV_FILL, .gap = 6, .padding = 8, .fill = VV_COLOR(0x203040)) {
        Text("Settings", .font_size = 23, .bold = true);
        Text("a, b (c) \"d\" { ; }", .font_size = 11, .ink = VV_COLOR(0xffcc88));
        Row(.width = VV_FILL, .height = 20, .align = VV_CENTER, .justify = VV_ALIGN_END, .gap = 3) {
            Column(.width = VV_FLEX(2), .height = 9, .fill = VV_COLOR(0xaa5533));
            Column(.width = VV_FILL, .height = VV_AUTO, .padding = 4, .fill = (VividColor){0, 1, 0, 1});
        }
        Column();
        Text("0");
        Column();
        Column();
        Text("2");
        Column();
        Text("else");
        Text("case");
        Grid(.columns = 2, .width = VV_FILL, .gap = 2) {
            Button("Save", .key = "save", .action = 1);
            Button(NULL, .key = "icon", .action = 2) { Image(.width = 8, .height = 8, .label = "icon"); }
            Textbox("name", .key = "name", .action = 3);
            Toggle(.key = "toggle", .action = 4, .checked = true, .width = 20, .height = 10);
        }
        Slider(.key = "slider", .action = 5, .value = 0.5f, .width = 60, .height = 10);
        Scroll(.key = "scroll", .action = 6, .flow = VV_ROW, .width = 50, .height = 20) {
            Overlay(.width = 90, .height = 10, .fill = VV_COLOR(0x55aa33));
        }
    }
}
