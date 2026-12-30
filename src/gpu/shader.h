#ifndef VIVID_SHADER_H
#define VIVID_SHADER_H

/* Compilers warn above the C99 minimum of 4,095 bytes. */
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Woverlength-strings"
#endif

#define VV_SHADER_INNER(...) #__VA_ARGS__
#define VV_SHADER(...) VV_SHADER_INNER(__VA_ARGS__)

/* src/paint/raster.c repeats this on the CPU, so change both. Colors leave premultiplied. */

#define VV_SHADE_OKLAB(MIX) \
    float4 vividlab(float4 c) { \
        float3 low = c.xyz / 12.92; \
        float3 high = pow((c.xyz + float3(0.055, 0.055, 0.055)) / 1.055, float3(2.4, 2.4, 2.4)); \
        float3 s = MIX(low, high, step(float3(0.04045, 0.04045, 0.04045), c.xyz)); \
        float3 cone = float3(dot(s, float3(0.4122214708, 0.5363325363, 0.0514459929)), \
                             dot(s, float3(0.2119034982, 0.6806995451, 0.1073969566)), \
                             dot(s, float3(0.0883024619, 0.2817188376, 0.6299787005))); \
        cone = pow(max(cone, float3(0.0, 0.0, 0.0)), float3(0.33333333, 0.33333333, 0.33333333)); \
        return float4(dot(cone, float3(0.2104542553, 0.7936177850, -0.0040720468)), \
                      dot(cone, float3(1.9779984951, -2.4285922050, 0.4505937099)), \
                      dot(cone, float3(0.0259040371, 0.7827717662, -0.8086757660)), c.w); \
    } \
    float4 vividrgb(float4 c) { \
        float3 lab = c.xyz / max(c.w, 1.0e-5); \
        float3 cone = float3(dot(lab, float3(1.0, 0.3963377774, 0.2158037573)), \
                             dot(lab, float3(1.0, -0.1055613458, -0.0638541728)), \
                             dot(lab, float3(1.0, -0.0894841775, -1.2914855480))); \
        cone = cone * cone * cone; \
        float3 s = float3(dot(cone, float3(4.0767416621, -3.3077115913, 0.2309699292)), \
                          dot(cone, float3(-1.2684380046, 2.6097574011, -0.3413193965)), \
                          dot(cone, float3(-0.0041960863, -0.7034186147, 1.7076147010))); \
        s = clamp(s, float3(0.0, 0.0, 0.0), float3(1.0, 1.0, 1.0)); \
        float3 high = pow(s, float3(0.41666667, 0.41666667, 0.41666667)) * 1.055 - float3(0.055, 0.055, 0.055); \
        return float4(MIX(s * 12.92, high, step(float3(0.0031308, 0.0031308, 0.0031308), s)) * c.w, c.w); \
    }
#define VV_SHADE_DASHES(SAT, FRACT, ATAN2) \
    float vividdashes(float2 p, float2 halfSize, float4 corners, float4 borders, float2 q, float radius, float upright, float aa) { \
        float4 none = float4(0.0, 0.0, 0.0, 0.0); \
        float most = min(halfSize.x, halfSize.y); \
        float4 arcs = clamp(corners, none, float4(most, most, most, most)); \
        float4 pace = sign(max(borders, none)) / max(borders * 6.0, float4(6.0, 6.0, 6.0, 6.0)); \
        float4 other = pace.yzwx; \
        float4 slow = min(pace, other); \
        float4 bend = slow + max(pace, other) * (float4(1.0, 1.0, 1.0, 1.0) - sign(slow)); \
        float2 at = p + halfSize; \
        float2 size = halfSize * 2.0; \
        float4 along = float4(at.x - arcs.x, at.y - arcs.y, size.x - at.x - arcs.z, size.y - at.y - arcs.w) * pace; \
        float4 sides = (float4(size.x, size.y, size.x, size.y) - arcs - arcs.yzwx) * pace; \
        float right = p.x >= 0.0 ? 1.0 : 0.0; \
        float below = p.y >= 0.0 ? 1.0 : 0.0; \
        float turning = min(q.x, q.y) > 0.0 && radius > 0.0 ? 1.0 : 0.0; \
        float level = turning > 0.5 ? abs(right - below) : 1.0 - upright; \
        float4 top = float4(1.0, 0.0, 0.0, 0.0); \
        float4 pick = right > 0.5 ? top.wxyz : top.yzwx; \
        if (level > 0.5) pick = below > 0.5 ? top.zwxy : top; \
        float speed = dot(pick, pace); \
        float t = dot(pick, along); \
        float whole = dot(pick, sides); \
        float fit = max(floor(whole - 0.1), 1.0) + 0.6; \
        if (dot(arcs, float4(1.0, 1.0, 1.0, 1.0)) > 0.0) { \
            float4 parts = sides + arcs.yzwx * bend * 1.5707963; \
            if (turning > 0.5) { \
                float angle = ATAN2(q.y, q.x); \
                speed = dot(pick, bend); \
                t = dot(pick, sides) + (level > 0.5 ? 1.5707963 - angle : angle) * radius * speed; \
                speed = speed * radius / length(q); \
            } \
            t += dot(pick, float4(0.0, parts.x, parts.x + parts.y, parts.x + parts.y + parts.z)); \
            whole = dot(parts, float4(1.0, 1.0, 1.0, 1.0)); \
            fit = max(floor(whole + 0.5), 1.0); \
        } \
        fit = fit / max(whole, 1.0e-6); \
        return SAT((0.3 - abs(FRACT(t * fit + 0.2) - 0.5)) / max(speed * fit * aa, 1.0e-6) + 0.5); \
    }
#define VV_SHADE_IS_OKLAB(params) ((params).y < 1.5 && ((params).w > 3.5 ? (params).w - 4.0 : (params).w) > 1.5)

#define VV_SHADE_BODY(F2, F4, MIX, MASK, IMAGE, SAT, FRACT, ATAN2) \
    F2 halfSize = rect.zw * 0.5; \
    F2 unit = (at - rect.xy) / rect.zw; \
    F2 p = at - rect.xy - halfSize; \
    float aa = max(fwidth(at.x), fwidth(at.y)); \
    float kind = params.y; \
    F4 color = F4(fill.xyz * fill.w, fill.w); \
    float coverage = 1.0; \
    if (kind < 1.5) { \
        F4 brush = kind < 0.5 ? uv : borders; \
        float blend = params.w > 3.5 ? params.w - 4.0 : params.w; \
        if (blend > 0.5) { \
            F4 end = F4(gradient.xyz * gradient.w, gradient.w); \
            color = MIX(color, end, SAT(dot(unit - F2(0.5, 0.5), brush.xy) + offset)); \
            if (blend > 1.5) color = vividrgb(color); \
        } \
        if (brush.z > 0.0) { \
            float stripe = FRACT((at.x + at.y) / brush.w); \
            color = color * SAT((brush.z * 0.7 - abs(stripe - 0.5) * brush.w) / (aa * 1.4) + 0.5); \
        } \
    } \
    if (kind < 2.5) { \
        float radius = p.x < 0.0 ? (p.y < 0.0 ? corners.x : corners.w) : (p.y < 0.0 ? corners.y : corners.z); \
        radius = clamp(radius, 0.0, min(halfSize.x, halfSize.y)); \
        F2 q = abs(p) - halfSize + F2(radius, radius); \
        float outside = length(max(q, F2(0.0, 0.0))) + min(max(q.x, q.y), 0.0) - radius; \
        if (kind > 1.5) { \
            F4 texel = IMAGE(uv.xy + unit * uv.zw); \
            if (params.w > 1.5) color = color * texel.w; \
            else { \
                if (params.w > 0.5) { \
                    float gray = dot(texel.xyz, float3(0.299, 0.587, 0.114)); \
                    texel = F4(gray, gray, gray, texel.w); \
                } \
                color = F4(texel.xyz * fill.xyz, texel.w) * fill.w; \
            } \
            if (radius > 0.0) coverage = SAT(0.5 - outside / aa); \
        } else if (kind > 0.5) { \
            coverage = MASK(uv.xy + unit * uv.zw); \
        } else if (params.x > 0.0) { \
            coverage = SAT(1.0 - outside / params.x); \
            coverage = coverage * coverage; \
        } else { \
            F2 inset = F2(p.x < 0.0 ? borders.w : borders.y, p.y < 0.0 ? borders.x : borders.z); \
            if (inset.x + inset.y > 0.0) { \
                F2 thin = F2(inset.x > 0.0 ? inset.x : aa * -0.5, inset.y > 0.0 ? inset.y : aa * -0.5); \
                F2 inner = abs(p) - halfSize + thin; \
                F2 curve = F2(radius, radius) - thin; \
                F2 arm = inner + curve; \
                if (inset.x <= 0.0) inner.x = -1.0e5; \
                if (inset.y <= 0.0) inner.y = -1.0e5; \
                float edge = max(inner.x, inner.y); \
                if (min(curve.x, curve.y) > 0.0 && min(arm.x, arm.y) > 0.0) { \
                    float ratio = length(arm / curve); \
                    edge = ratio * (ratio - 1.0) / length(arm / (curve * curve)); \
                } \
                float border = SAT(0.5 + edge / aa); \
                if (params.w > 3.5) \
                    border = border * vividdashes(p, halfSize, corners, borders, q, radius, \
                                                  inner.x > inner.y ? 1.0 : 0.0, aa); \
                F4 rim = F4(stroke.xyz * stroke.w, stroke.w) * border; \
                color = rim + color * (1.0 - rim.w); \
            } \
            coverage = SAT(0.5 - outside / aa); \
        } \
    } else if (kind < 3.5) { \
        F2 along = borders.zw - borders.xy; \
        F2 from = at - borders.xy; \
        float span = max(dot(along, along), 1.0e-6); \
        float t = SAT(dot(from, along) / span); \
        coverage = SAT(0.5 - (length(from - along * t) - params.w * 0.5) / aa) * min(params.w / aa, 1.0); \
        if (uv.x > 0.0) { \
            float run = FRACT(t * sqrt(span) / (uv.x * 2.0)); \
            coverage = coverage * SAT((0.25 - abs(run - 0.25)) * uv.x * 2.0 / aa + 0.5); \
        } \
    } else { \
        float reach = length(p); \
        float ring = borders.z > 0.0 ? abs(reach - borders.w + borders.z * 0.5) - borders.z * 0.5 : reach - borders.w; \
        if (borders.y < 6.2831) { \
            F2 first = F2(sin(borders.x), -cos(borders.x)); \
            F2 last = F2(sin(borders.x + borders.y), -cos(borders.x + borders.y)); \
            float before = p.x * first.y - p.y * first.x; \
            float after = p.y * last.x - p.x * last.y; \
            ring = max(ring, borders.y > 3.14159 ? min(before, after) : max(before, after)); \
        } \
        coverage = SAT(0.5 - ring / aa); \
    } \
    return color * coverage;

#endif
