#ifndef VIVID_GLSL_H
#define VIVID_GLSL_H
#include "shader.h"
#define VV_GLSL_SAMPLE(uv) texture(atlas, (uv))
#define VV_GLSL_SAT(v) clamp((v), 0.0, 1.0)
#define VV_GLSL_VARYINGS(direction) \
    layout(location = 0) direction vec2 at; \
    layout(location = 1) flat direction vec4 rect; \
    layout(location = 2) flat direction vec4 clip; \
    layout(location = 3) flat direction vec4 top; \
    layout(location = 4) flat direction vec4 bottom; \
    layout(location = 5) flat direction vec4 stroke; \
    layout(location = 6) flat direction vec4 shape; \
    layout(location = 7) flat direction vec4 uv;

static const char vv_glsl_vertex[] = "#version 450\n"
VV_SHADER(
    layout(push_constant) uniform View { vec2 size; } view;
    layout(location = 0) in vec4 inRect;
    layout(location = 1) in vec4 inClip;
    layout(location = 2) in vec4 inTop;
    layout(location = 3) in vec4 inBottom;
    layout(location = 4) in vec4 inStroke;
    layout(location = 5) in vec4 inShape;
    layout(location = 6) in vec4 inUv;
    VV_GLSL_VARYINGS(out)
    void main() {
        vec2 corner = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
        at = inRect.xy + corner * inRect.zw + (corner * 2.0 - 1.0) * inShape.z;
        gl_Position = vec4(at / view.size * 2.0 - 1.0, 0, 1);
        rect = inRect; clip = inClip; top = inTop; bottom = inBottom;
        stroke = inStroke; shape = inShape; uv = inUv;
    }
);

static const char vv_glsl_fragment[] = "#version 450\n"
VV_SHADER(
    layout(binding = 0) uniform sampler2D atlas;
    VV_GLSL_VARYINGS(in)
    layout(location = 0) out vec4 outColor;
    vec4 shade() {
        VV_SHADE_BODY(vec2, vec4, mix, VV_GLSL_SAMPLE, VV_GLSL_SAT)
    }
    void main() {
        if (any(lessThan(at, clip.xy)) || any(greaterThanEqual(at, clip.xy + clip.zw))) discard;
        outColor = shade();
    }
);
#undef VV_GLSL_VARYINGS
#undef VV_GLSL_SAT
#undef VV_GLSL_SAMPLE
#endif
