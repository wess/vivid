#ifndef VIVID_HLSL_H
#define VIVID_HLSL_H
#include "shader.h"
#define VV_HLSL_SAMPLE(uv) atlas.Sample(atlasSampler, (uv))
#define VV_HLSL_SAT(v) saturate(v)

static const char vv_hlsl[] = VV_SHADER(
    cbuffer View : register(b0) { float2 size; };
    Texture2D<float4> atlas : register(t0);
    SamplerState atlasSampler : register(s0);
    struct Instance {
        float4 rect : VIVID0;
        float4 clip : VIVID1;
        float4 top : VIVID2;
        float4 bottom : VIVID3;
        float4 stroke : VIVID4;
        float4 shape : VIVID5;
        float4 uv : VIVID6;
    };
    struct Varying {
        float4 position : SV_Position;
        float2 at : TEXCOORD0;
        nointerpolation float4 rect : TEXCOORD1;
        nointerpolation float4 clip : TEXCOORD2;
        nointerpolation float4 top : TEXCOORD3;
        nointerpolation float4 bottom : TEXCOORD4;
        nointerpolation float4 stroke : TEXCOORD5;
        nointerpolation float4 shape : TEXCOORD6;
        nointerpolation float4 uv : TEXCOORD7;
    };
    Varying vividvertex(Instance item, uint vertex : SV_VertexID) {
        Varying output;
        float2 corner = float2(vertex & 1, vertex >> 1);
        output.at = item.rect.xy + corner * item.rect.zw + (corner * 2 - 1) * item.shape.z;
        output.position = float4(output.at / size * float2(2, -2) + float2(-1, 1), 0, 1);
        output.rect = item.rect; output.clip = item.clip; output.top = item.top; output.bottom = item.bottom;
        output.stroke = item.stroke; output.shape = item.shape; output.uv = item.uv;
        return output;
    }
    float4 vividfragment(Varying input) : SV_Target {
        float2 at = input.at;
        float4 rect = input.rect, bounds = input.clip, top = input.top, bottom = input.bottom;
        float4 stroke = input.stroke, shape = input.shape, uv = input.uv;
        if (any(at < bounds.xy) || any(at >= bounds.xy + bounds.zw)) discard;
        VV_SHADE_BODY(float2, float4, lerp, VV_HLSL_SAMPLE, VV_HLSL_SAT)
    }
);
#undef VV_HLSL_SAT
#undef VV_HLSL_SAMPLE
#endif
