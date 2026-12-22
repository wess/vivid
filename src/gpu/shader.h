#ifndef VIVID_SHADER_H
#define VIVID_SHADER_H

#define VV_SHADER_INNER(...) #__VA_ARGS__
#define VV_SHADER(...) VV_SHADER_INNER(__VA_ARGS__)

#define VV_SHADE_BODY(F2, F4, MIX, SAMPLE, SAT) \
    F2 local = (at - rect.xy) / rect.zw; \
    F4 color = MIX(top, bottom, SAT(local.y)); \
    if (shape.x > 0 || shape.y > 0 || shape.z > 0) { \
        F2 halfSize = rect.zw * 0.5; \
        float radius = clamp(shape.x, 0.0, min(halfSize.x, halfSize.y)); \
        F2 q = abs(at - rect.xy - halfSize) - halfSize + radius; \
        float distance = length(max(q, F2(0.0, 0.0))) + min(max(q.x, q.y), 0.0) - radius; \
        float aa = max(fwidth(at.x), fwidth(at.y)); \
        float coverage = shape.z > 0 ? SAT(1.0 - distance / shape.z) : SAT(0.5 - distance / aa); \
        if (shape.y > 0) color = MIX(stroke, color, SAT(0.5 - (distance + shape.y) / aa)); \
        color.a *= shape.z > 0 ? coverage * coverage : coverage; \
    } \
    if (shape.w > 0) color *= SAMPLE(uv.xy + local * uv.zw); \
    return color;

#endif
