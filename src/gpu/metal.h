#ifndef VIVID_METAL_SHADER_H
#define VIVID_METAL_SHADER_H
#include "shader.h"
#define VV_METAL_SAMPLE(uv) atlas.sample(linear, (uv))
#define VV_METAL_SAT(v) saturate(v)

static const char vv_metal_source[] =
"#include <metal_stdlib>\nusing namespace metal;\n"
VV_SHADER(
    struct Instance {
        float4 rect, clip, top, bottom, stroke, shape, uv;
    };
    struct Varying {
        float4 position [[position]];
        float2 at;
        float4 rect, clip, top, bottom, stroke, shape, uv;
    };
    vertex Varying vividvertex(uint vertexIndex [[vertex_id]], uint index [[instance_id]],
                               const device Instance *instances [[buffer(0)]],
                               constant float2 &size [[buffer(1)]]) {
        Instance item = instances[index];
        float2 corner = float2(vertexIndex & 1, vertexIndex >> 1);
        float2 at = item.rect.xy + corner * item.rect.zw + (corner * 2.0 - 1.0) * item.shape.z;
        return {float4(at / size * float2(2, -2) + float2(-1, 1), 0, 1), at,
                item.rect, item.clip, item.top, item.bottom, item.stroke, item.shape, item.uv};
    }
    fragment float4 vividfragment(Varying input [[stage_in]], texture2d<float> atlas [[texture(0)]]) {
        constexpr sampler linear(address::clamp_to_edge, filter::linear);
        float2 at = input.at;
        float4 rect = input.rect, clip = input.clip, top = input.top, bottom = input.bottom;
        float4 stroke = input.stroke, shape = input.shape, uv = input.uv;
        if (any(at < clip.xy) || any(at >= clip.xy + clip.zw)) discard_fragment();
        VV_SHADE_BODY(float2, float4, mix, VV_METAL_SAMPLE, VV_METAL_SAT)
    }
);
#undef VV_METAL_SAT
#undef VV_METAL_SAMPLE
#endif
