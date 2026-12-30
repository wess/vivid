#include "../internal.h"

static float bounce_out(float t) {
    const float n = 7.5625f, d = 2.75f;
    if (t < 1 / d) return n * t * t;
    if (t < 2 / d) { t -= 1.5f / d; return n * t * t + 0.75f; }
    if (t < 2.5f / d) { t -= 2.25f / d; return n * t * t + 0.9375f; }
    t -= 2.625f / d;
    return n * t * t + 0.984375f;
}

static float in(unsigned family, float t) {
    const float pi = 3.14159265f;
    switch (family) {
        case 0: return t * t;
        case 1: return t * t * t;
        case 2: return t * t * t * t;
        case 3: return t * t * t * t * t;
        case 4: return 1 - cosf(t * pi / 2);
        case 5: return t <= 0 ? 0 : powf(2, 10 * t - 10);
        case 6: return 1 - sqrtf(fmaxf(0, 1 - t * t));
        case 7: return 2.70158f * t * t * t - 1.70158f * t * t;
        case 8: return t <= 0 ? 0 : t >= 1 ? 1 : -powf(2, 10 * t - 10) * sinf((t * 10 - 10.75f) * 2 * pi / 3);
        default: return 1 - bounce_out(1 - t);
    }
}

float vv_spring_at(float stiffness, float damping, float seconds) {
    if (!(seconds > 0)) return 0;
    const float rate = sqrtf(fmaxf(1, stiffness)), zeta = fmaxf(0, damping) / (2 * rate);
    if (zeta >= 1) return 1 - expf(-rate * seconds) * (1 + rate * seconds);
    const float ring = rate * sqrtf(1 - zeta * zeta);
    return 1 - expf(-zeta * rate * seconds) *
        (cosf(ring * seconds) + zeta * rate / ring * sinf(ring * seconds));
}

float vv_spring_length(float stiffness, float damping) {
    const float rate = sqrtf(fmaxf(1, stiffness)), zeta = fminf(1, fmaxf(0, damping) / (2 * rate));
    return fminf(10, (4.6f + 2 * zeta) / fmaxf(0.5f, zeta * rate));
}

float vivid_ease(VividEase ease, float t) {
    t = vv_clamp(t, 0, 1);
    if (ease == VV_EASE_AUTO) ease = VV_EASE_OUT;
    if (ease == VV_EASE_SPRING) return t >= 1 ? 1 : vv_spring_at(180, 18, t * vv_spring_length(180, 18));
    if (ease < VV_EASE_IN || ease >= VV_EASES) return t;
    const unsigned family = (unsigned)(ease - VV_EASE_IN) / 3, shape = (unsigned)(ease - VV_EASE_IN) % 3;
    if (shape == 0) return in(family, t);
    if (shape == 1) return 1 - in(family, 1 - t);
    return t < 0.5f ? in(family, 2 * t) / 2 : 1 - in(family, 2 - 2 * t) / 2;
}

float vivid_steps(unsigned count, float t) {
    t = vv_clamp(t, 0, 1);
    return t >= 1 || !count ? t : floorf(t * (float)count) / (float)count;
}

float vivid_bezier(float x1, float y1, float x2, float y2, float progress) {
    const float x = vv_clamp(progress, 0, 1);
    x1 = vv_clamp(x1, 0, 1);
    x2 = vv_clamp(x2, 0, 1);
    float low = 0, high = 1, t = x;
    for (unsigned i = 0; i < 24; ++i) {
        const float u = 1 - t;
        const float at = 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t;
        if (fabsf(at - x) < 1e-5f) break;
        if (at < x) low = t; else high = t;
        t = (low + high) / 2;
    }
    const float u = 1 - t;
    return 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t;
}

float vivid_curve(VividCurve c, float t) {
    t = vv_clamp(t, 0, 1);
    float v = t;
    switch (c.kind) {
        case VV_CURVE_BEZIER: v = vivid_bezier(c.a, c.b, c.c, c.d, t); break;
        case VV_CURVE_STEPS: v = vivid_steps((unsigned)vv_clamp(c.a, 1, 65536), t); break;
        case VV_CURVE_SPRING: v = t >= 1 ? 1 : vv_spring_at(c.a, c.b, t * vv_spring_length(c.a, c.b)); break;
        default: return vivid_ease(VV_EASE_AUTO, t);
    }
    return isfinite(v) ? v : t;
}

float vv_curved(VividCurve c, VividEase ease, float t) {
    return c.kind ? vivid_curve(c, t) : vivid_ease(ease, t);
}

float vv_curve_length(VividCurve c, float duration) {
    return c.kind == VV_CURVE_SPRING && !(duration > 0) ? vv_spring_length(c.a, c.b) : duration;
}

static VvSpring *spring(Vivid *ui, VividKey key, bool *fresh) {
    VvSpring *free_slot = NULL;
    for (unsigned i = 0; ui->spring_capacity && i < ui->spring_capacity; ++i) {
        VvSpring *s = &ui->springs[(vv_mix(key) + i) & (ui->spring_capacity - 1)];
        if (s->key == key) {
            *fresh = ui->frame - s->seen > 1;
            return s;
        }
        if (!free_slot && (!s->key || ui->frame - s->seen > 120)) free_slot = s;
        if (!s->key) break;
    }
    *fresh = true;
    if (!free_slot || (ui->spring_count + 1) * 2 > ui->spring_capacity) {
        const unsigned capacity = ui->spring_capacity ? ui->spring_capacity * 2 : 32;
        VvSpring *next = capacity <= 65536 ? calloc(capacity, sizeof(*next)) : NULL;
        if (!next) { if (!free_slot) return NULL; }
        else {
            ui->spring_count = 0;
            for (unsigned i = 0; i < ui->spring_capacity; ++i) {
                const VvSpring s = ui->springs[i];
                if (!s.key || ui->frame - s.seen > 1) continue;
                unsigned at = (unsigned)vv_mix(s.key) & (capacity - 1);
                while (next[at].key) at = (at + 1) & (capacity - 1);
                next[at] = s;
                ui->spring_count++;
            }
            free(ui->springs);
            ui->springs = next;
            ui->spring_capacity = capacity;
            unsigned at = (unsigned)vv_mix(key) & (capacity - 1);
            while (next[at].key) at = (at + 1) & (capacity - 1);
            free_slot = &next[at];
        }
    }
    if (!free_slot->key) ui->spring_count++;
    *free_slot = (VvSpring){.key = key};
    return free_slot;
}

float vivid_bounce(Vivid *ui, VividKey key, float target, float response, float damping) {
    if (!ui || !ui->building || !key || !isfinite(target)) return target;
    bool fresh;
    VvSpring *s = spring(ui, key, &fresh);
    if (!s) return target;
    if (fresh || response <= 0 || ui->hub->reduced_motion) {
        *s = (VvSpring){.key = key, .value = target, .target = target, .response = response,
                        .time = ui->time, .seen = ui->frame};
        return target;
    }
    if (s->seen == ui->frame) return s->value;
    const float dt = (float)fmin(60, fmax(0, ui->time - s->time));
    const float rate = 6 / vv_clamp(s->response, 0.01f, 10);
    const float zeta = vv_clamp(damping, 0.05f, 1), distance = s->value - s->target;
    if (zeta > 0.999f) {
        const float slope = s->velocity + rate * distance, decay = expf(-rate * dt);
        s->value = s->target + (distance + slope * dt) * decay;
        s->velocity = (s->velocity - rate * slope * dt) * decay;
    } else {
        const float ring = rate * sqrtf(1 - zeta * zeta), fall = zeta * rate, decay = expf(-fall * dt);
        const float b = (s->velocity + fall * distance) / ring;
        const float c = cosf(ring * dt), n = sinf(ring * dt);
        s->value = s->target + decay * (distance * c + b * n);
        s->velocity = decay * ((b * ring - fall * distance) * c - (distance * ring + fall * b) * n);
    }
    s->target = target;
    s->response = response;
    s->time = ui->time;
    s->seen = ui->frame;
    if (fabsf(s->value - target) > 0.001f || fabsf(s->velocity) > 0.01f) ui->active = true;
    else { s->value = target; s->velocity = 0; }
    return s->value;
}

float vivid_spring(Vivid *ui, VividKey key, float target, float response) {
    return vivid_bounce(ui, key, target, response, 1);
}

float vivid_tween(Vivid *ui, VividKey key, float target, float duration, VividEase ease) {
    return vv_tween(ui, key, target, duration, (VividCurve){0}, ease);
}

float vivid_tween_curve(Vivid *ui, VividKey key, float target, float duration, VividCurve curve) {
    return vv_tween(ui, key, target, duration, curve, VV_EASE_AUTO);
}

/* With one value, a key used for two targets would swing between them and never rest. */
static VvSpring *turned(Vivid *ui, VividKey key, float target, bool *fresh) {
    enum { TWINS = 8 };
    for (unsigned twin = 0; twin < TWINS; ++twin) {
        VvSpring *s = spring(ui, twin ? vivid_indexkey(vivid_subkey(key, "twin"), twin) : key, fresh);
        if (!s || *fresh || s->seen != ui->frame || s->target == target) return s;
    }
    return NULL;
}

float vv_tween(Vivid *ui, VividKey key, float target, float duration, VividCurve curve, VividEase ease) {
    if (!ui || !ui->building || !key || !isfinite(target)) return target;
    duration = vv_curve_length(curve, duration);
    bool fresh;
    VvSpring *s = turned(ui, key, target, &fresh);
    if (!s) return target;
    if (fresh || duration <= 0 || ui->hub->reduced_motion)
        *s = (VvSpring){.key = s->key, .value = target, .target = target, .from = target,
                        .start = ui->time};
    if (s->target != target) {
        s->from = s->value;
        s->target = target;
        s->start = ui->time;
    }
    const float t = duration > 0 ? (float)fmin(1, (ui->time - s->start) / duration) : 1;
    s->value = t >= 1 ? target : s->from + (target - s->from) * vv_curved(curve, ease, t);
    s->seen = ui->frame;
    if (t < 1 && s->from != target) ui->active = true;
    return s->value;
}

VividColor vivid_tween_color(Vivid *ui, VividKey key, VividColor target, float duration) {
    return (VividColor){
        vivid_tween(ui, vivid_indexkey(key, 0), target.r, duration, VV_EASE_OUT),
        vivid_tween(ui, vivid_indexkey(key, 1), target.g, duration, VV_EASE_OUT),
        vivid_tween(ui, vivid_indexkey(key, 2), target.b, duration, VV_EASE_OUT),
        vivid_tween(ui, vivid_indexkey(key, 3), target.a, duration, VV_EASE_OUT)};
}

static float enter(Vivid *ui, VividKey key, float duration, VividCurve curve, VividEase ease) {
    if (!ui || !ui->building || !key) return 1;
    duration = vv_curve_length(curve, duration);
    bool fresh;
    VvSpring *s = spring(ui, key, &fresh);
    if (!s || duration <= 0 || ui->hub->reduced_motion) return 1;
    if (fresh) s->start = ui->time;
    s->seen = ui->frame;
    const float t = (float)vv_clamp((float)((ui->time - s->start) / duration), 0, 1);
    if (t < 1) ui->active = true;
    return vv_curved(curve, ease, t);
}

float vivid_enter(Vivid *ui, VividKey key, float duration, VividEase ease) {
    return enter(ui, key, duration, (VividCurve){0}, ease);
}

float vivid_enter_curve(Vivid *ui, VividKey key, float duration, VividCurve curve) {
    return enter(ui, key, duration, curve, VV_EASE_AUTO);
}

float vivid_cycle(Vivid *ui, float period) {
    if (!ui || period <= 0 || ui->hub->reduced_motion) return 0;
    vivid_animate_at(ui, ui->time + 1.0 / 60 - 0.002);
    return (float)(fmod(ui->time, period) / period);
}
