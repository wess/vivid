#ifndef VIVID_GLSL_H
#define VIVID_GLSL_H
#include "shader.h"
#define VV_GLSL_MASK(at) textureLod(masks, (at) / vec2(textureSize(masks, 0)), 0.0).x
#define VV_GLSL_IMAGE(at) textureLod(image, (at) / vec2(textureSize(image, 0)), 0.0)
#define VV_GLSL_SAT(v) clamp((v), 0.0, 1.0)
#define VV_GLSL_VARYINGS(direction) \
    layout(location = 0) direction vec4 place; \
    layout(location = 1) flat direction vec4 rect; \
    layout(location = 2) flat direction vec4 clip; \
    layout(location = 3) flat direction vec4 corners; \
    layout(location = 4) flat direction vec4 borders; \
    layout(location = 5) flat direction vec4 uv; \
    layout(location = 6) flat direction vec4 params; \
    layout(location = 7) flat direction vec4 fill; \
    layout(location = 8) flat direction vec4 gradient; \
    layout(location = 9) flat direction vec4 stroke; \
    layout(location = 10) flat direction float offset;
#define VV_GLSL_START "#version 450\n#define float2 vec2\n#define float3 vec3\n#define float4 vec4\n"

static const char vv_glsl_vertex[] = VV_GLSL_START
VV_SHADER(
    layout(push_constant) uniform View { vec2 size; } view;
    layout(location = 0) in vec4 inRect;
    layout(location = 1) in vec4 inClip;
    layout(location = 2) in vec4 inCorners;
    layout(location = 3) in vec4 inBorders;
    layout(location = 4) in vec4 inUv;
    layout(location = 5) in vec4 inParams;
    layout(location = 6) in vec4 inFill;
    layout(location = 7) in vec4 inGradient;
    layout(location = 8) in vec4 inStroke;
    layout(location = 9) in float inOffset;
    VV_GLSL_VARYINGS(out)
    VV_SHADE_OKLAB(mix)
    void main() {
        vec2 corner = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
        vec2 at = inRect.xy + corner * inRect.zw + (corner * 2.0 - 1.0) * inParams.x;
        vec2 middle = inRect.xy + inRect.zw * 0.5;
        float c = cos(inParams.z);
        float s = sin(inParams.z);
        vec2 arm = at - middle;
        vec2 seen = middle + vec2(arm.x * c - arm.y * s, arm.x * s + arm.y * c);
        if (inParams.z == 0.0) seen = at;
        gl_Position = vec4(seen / view.size * 2.0 - 1.0, 0, 1);
        place = vec4(at, seen);
        rect = inRect; clip = inClip; corners = inCorners; borders = inBorders; uv = inUv;
        params = inParams; fill = inFill; gradient = inGradient; stroke = inStroke;
        offset = inOffset;
        if (VV_SHADE_IS_OKLAB(inParams)) { fill = vividlab(inFill); gradient = vividlab(inGradient); }
    }
);

static const char vv_glsl_fragment[] = VV_GLSL_START
VV_SHADER(
    layout(binding = 0) uniform sampler2D masks;
    layout(binding = 1) uniform sampler2D image;
    VV_GLSL_VARYINGS(in)
    layout(location = 0) out vec4 outColor;
    VV_SHADE_OKLAB(mix)
    VV_SHADE_DASHES(VV_GLSL_SAT, fract, atan)
    vec4 shade(vec2 at) {
        VV_SHADE_BODY(vec2, vec4, mix, VV_GLSL_MASK, VV_GLSL_IMAGE, VV_GLSL_SAT, fract, atan)
    }
    void main() {
        if (any(lessThan(place.zw, clip.xy)) || any(greaterThanEqual(place.zw, clip.xy + clip.zw))) discard;
        outColor = shade(place.xy);
    }
);
#undef VV_GLSL_START
#undef VV_GLSL_VARYINGS
#undef VV_GLSL_SAT
#undef VV_GLSL_IMAGE
#undef VV_GLSL_MASK
#endif
