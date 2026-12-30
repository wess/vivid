#ifndef VIVID_HLSL_H
#define VIVID_HLSL_H
#include "shader.h"
#define VV_HLSL_MASK(at) masks.SampleLevel(linearSampler, (at) / maskSize, 0).x
#define VV_HLSL_IMAGE(at) image.SampleLevel(linearSampler, (at) / imageSize, 0)
#define VV_HLSL_SAT(v) saturate(v)

static const char vv_hlsl[] = VV_SHADER(
    cbuffer View : register(b0) { float2 size; };
    Texture2D<float4> masks : register(t0);
    Texture2D<float4> image : register(t1);
    SamplerState linearSampler : register(s0);
    VV_SHADE_OKLAB(lerp)
    VV_SHADE_DASHES(VV_HLSL_SAT, frac, atan2)
    struct Instance {
        float4 rect : VIVID0;
        float4 clip : VIVID1;
        float4 corners : VIVID2;
        float4 borders : VIVID3;
        float4 uv : VIVID4;
        float4 params : VIVID5;
        float4 fill : VIVID6;
        float4 gradient : VIVID7;
        float4 stroke : VIVID8;
        float offset : VIVID9;
    };
    struct Varying {
        float4 position : SV_Position;
        float4 place : TEXCOORD0;
        nointerpolation float4 rect : TEXCOORD1;
        nointerpolation float4 clip : TEXCOORD2;
        nointerpolation float4 corners : TEXCOORD3;
        nointerpolation float4 borders : TEXCOORD4;
        nointerpolation float4 uv : TEXCOORD5;
        nointerpolation float4 params : TEXCOORD6;
        nointerpolation float4 fill : TEXCOORD7;
        nointerpolation float4 gradient : TEXCOORD8;
        nointerpolation float4 stroke : TEXCOORD9;
        nointerpolation float offset : TEXCOORD10;
    };
    Varying vividvertex(Instance item, uint vertex : SV_VertexID) {
        Varying output;
        float2 corner = float2(vertex & 1, vertex >> 1);
        float2 at = item.rect.xy + corner * item.rect.zw + (corner * 2 - 1) * item.params.x;
        float2 middle = item.rect.xy + item.rect.zw * 0.5;
        float c = cos(item.params.z);
        float s = sin(item.params.z);
        float2 arm = at - middle;
        float2 seen = middle + float2(arm.x * c - arm.y * s, arm.x * s + arm.y * c);
        if (item.params.z == 0.0) seen = at;
        output.position = float4(seen / size * float2(2, -2) + float2(-1, 1), 0, 1);
        output.place = float4(at, seen);
        output.rect = item.rect; output.clip = item.clip; output.corners = item.corners;
        output.borders = item.borders; output.uv = item.uv; output.params = item.params;
        output.fill = item.fill; output.gradient = item.gradient; output.stroke = item.stroke;
        output.offset = item.offset;
        if (VV_SHADE_IS_OKLAB(item.params)) {
            output.fill = vividlab(item.fill);
            output.gradient = vividlab(item.gradient);
        }
        return output;
    }
    float4 vividfragment(Varying input) : SV_Target {
        float2 at = input.place.xy;
        float2 seen = input.place.zw;
        float4 rect = input.rect, bounds = input.clip, corners = input.corners, borders = input.borders;
        float4 uv = input.uv, params = input.params;
        float4 fill = input.fill, gradient = input.gradient, stroke = input.stroke;
        float offset = input.offset;
        float2 maskSize;
        float2 imageSize;
        masks.GetDimensions(maskSize.x, maskSize.y);
        image.GetDimensions(imageSize.x, imageSize.y);
        if (any(seen < bounds.xy) || any(seen >= bounds.xy + bounds.zw)) discard;
        VV_SHADE_BODY(float2, float4, lerp, VV_HLSL_MASK, VV_HLSL_IMAGE, VV_HLSL_SAT, frac, atan2)
    }
);
#undef VV_HLSL_SAT
#undef VV_HLSL_IMAGE
#undef VV_HLSL_MASK
#endif
