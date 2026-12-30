#ifndef VIVID_METAL_SHADER_H
#define VIVID_METAL_SHADER_H
#include "shader.h"
#define VV_METAL_MASK(at) masks.sample(linear, (at) / float2(masks.get_width(), masks.get_height()), level(0)).x
#define VV_METAL_IMAGE(at) image.sample(linear, (at) / float2(image.get_width(), image.get_height()), level(0))
#define VV_METAL_SAT(v) saturate(v)

static const char vv_metal_source[] =
"#include <metal_stdlib>\nusing namespace metal;\n"
VV_SHADER(
    VV_SHADE_OKLAB(mix)
    VV_SHADE_DASHES(VV_METAL_SAT, fract, atan2)
    struct Instance {
        float4 rect, clip, corners, borders, uv, params;
        uint fill, gradient, stroke;
        float offset;
    };
    struct Varying {
        float4 position [[position]];
        float2 screen;
        float2 at;
        float4 rect [[flat]];
        float4 clip [[flat]];
        float4 corners [[flat]];
        float4 borders [[flat]];
        float4 uv [[flat]];
        float4 params [[flat]];
        float4 fill [[flat]];
        float4 gradient [[flat]];
        float4 stroke [[flat]];
        float offset [[flat]];
    };
    vertex Varying vividvertex(uint vertexIndex [[vertex_id]], uint index [[instance_id]],
                               const device Instance *instances [[buffer(0)]],
                               constant float2 &size [[buffer(1)]]) {
        const device Instance &item = instances[index];
        float2 corner = float2(vertexIndex & 1, vertexIndex >> 1);
        float2 at = item.rect.xy + corner * item.rect.zw + (corner * 2.0 - 1.0) * item.params.x;
        float2 middle = item.rect.xy + item.rect.zw * 0.5;
        float c = cos(item.params.z), s = sin(item.params.z);
        float2 arm = at - middle;
        float2 screen = item.params.z == 0.0 ? at : middle + float2(arm.x * c - arm.y * s, arm.x * s + arm.y * c);
        float4 fill = unpack_unorm4x8_to_float(item.fill), gradient = unpack_unorm4x8_to_float(item.gradient);
        if (VV_SHADE_IS_OKLAB(item.params)) { fill = vividlab(fill); gradient = vividlab(gradient); }
        return {float4(screen / size * float2(2, -2) + float2(-1, 1), 0, 1), screen, at,
                item.rect, item.clip, item.corners, item.borders, item.uv, item.params,
                fill, gradient, unpack_unorm4x8_to_float(item.stroke), item.offset};
    }
    fragment float4 vividfragment(Varying input [[stage_in]], texture2d<float> masks [[texture(0)]],
                                  texture2d<float> image [[texture(1)]]) {
        constexpr sampler linear(address::clamp_to_edge, filter::linear);
        float2 at = input.at, screen = input.screen;
        float4 rect = input.rect, clip = input.clip, corners = input.corners, borders = input.borders;
        float4 uv = input.uv, params = input.params;
        float4 fill = input.fill, gradient = input.gradient, stroke = input.stroke;
        float offset = input.offset;
        if (any(screen < clip.xy) || any(screen >= clip.xy + clip.zw)) discard_fragment();
        VV_SHADE_BODY(float2, float4, mix, VV_METAL_MASK, VV_METAL_IMAGE, VV_METAL_SAT, fract, atan2)
    }
);
#undef VV_METAL_SAT
#undef VV_METAL_IMAGE
#undef VV_METAL_MASK
#endif
