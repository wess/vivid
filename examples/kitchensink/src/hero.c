#include "palette.h"

#include <math.h>
#include <vivid/layout.h>

enum { ART_W = 300, ART_H = 124 };

static void texture(uint8_t *pixels) {
    for (unsigned y = 0; y < ART_H; ++y) for (unsigned x = 0; x < ART_W; ++x) {
        const float u = (float)x / ART_W, v = (float)y / ART_H;
        const float dx = (u - 0.67f) * 1.38f, dy = v - 0.52f;
        const float ring = sqrtf(dx * dx + dy * dy);
        const float tilt = sinf(11 * u - 6 * v) * 0.07f + sinf(15 * v + 4 * u) * 0.032f;
        const float pattern = powf(0.5f + 0.5f * cosf((ring + tilt) * 106), 11);
        const float glow = fmaxf(0, 1 - ring * 1.5f) * (0.34f + 0.66f * pattern);
        uint8_t *pixel = pixels + (y * ART_W + x) * 4;
        pixel[0] = (uint8_t)(35 + 116 * glow + 28 * u);
        pixel[1] = (uint8_t)(62 + 116 * glow + 19 * u);
        pixel[2] = (uint8_t)(60 + 89 * glow);
        pixel[3] = (uint8_t)(u * 255);
    }
}

static VividImage contour(Vivid *ui) {
    const VividKey key = vivid_key("contour");
    const VividImage cached = vivid_image(ui, key, 0, 0, NULL, 0);
    if (cached.index) return cached;
    uint8_t pixels[ART_W * ART_H * 4];
    texture(pixels);
    return vivid_image(ui, key, ART_W, ART_H, pixels, ART_W * 4);
}

void kitchen_hero(Vivid *ui, VividId parent, const Kitchen *model) {
    Overlay(.width = VV_FILL, .height = 176, .radius = 13, .border = 1,
            .outline = VV_COLOR(0x48605b), .clip = true, .fill = VV_COLOR(0x223936),
            .gradient = VV_COLOR(0x2f3b32), .use_gradient = true, .shadow = 12,
            .shade = VV_RGBA(0x000000, 0.28f), .align = VV_STRETCH) {
        if (vivid_width(ui) >= 740) {
            Row(.width = VV_FILL, .height = VV_FILL, .justify = VV_ALIGN_END, .align = VV_CENTER) {
                Image(.label = "Procedural contour illustration", .width = 370, .height = 176,
                      .radius = 12, .image = contour(ui));
            }
        }
        Column(.width = VV_FILL, .height = VV_FILL, .padding = 21, .gap = 6) {
            Text("KitchenSink", .font_size = 35, .ink = LIGHT, .bold = true);
            Text("Native C controls, layout and motion.", .font_size = 15, .ink = MUTED,
                 .width = VV_FILL);
            Row(.width = VV_FILL, .height = 43, .gap = 9, .align = VV_ALIGN_END) {
                Button(model->runs ? "Run again" : "Run scene", .key = "run", .action = RUN,
                       .width = 96, .height = 32, .padding = 10, .radius = 7, .font_size = 13,
                       .bold = true, .ink = VV_COLOR(0x222a23),
                       .fill = vivid_hovered(ui, "run") ? VV_COLOR(0xffddba) : PEACH);
                Button("Reset", .key = "reset", .action = RESET, .width = 60, .height = 32,
                       .padding = 10, .radius = 7, .border = 1, .outline = LINE, .fill = FIELD,
                       .ink = LIGHT, .font_size = 13);
            }
        }
    }
}
