#include "animate.h"

static bool colored(VividProp prop) { return prop >= VV_PROP_FILL && prop < VV_PROPS; }

static float lasting(float seconds) { return seconds > 0 ? fminf(seconds, 86400) : 0; }

typedef struct { float value; VividColor color; } Value;

static Value blend(Value a, Value b, float t) {
    return (Value){a.value + (b.value - a.value) * t, vivid_mix(a.color, b.color, t)};
}

typedef struct { float each, length; } Legs;

static Legs legs(const VividTrack *t, float duration) {
    if (!t->frames || !t->count) return (Legs){duration, duration};
    float fixed = 0;
    size_t open = 0;
    for (size_t i = 0; i < t->count; ++i) {
        const float own = lasting(vv_curve_length(t->frames[i].curve, t->frames[i].duration));
        fixed += lasting(t->frames[i].delay) + own;
        open += !(own > 0);
    }
    const float each = open ? fmaxf(0, duration - fixed) / (float)open : 0;
    return (Legs){each, fixed + each * (float)open};
}

static bool sprung(const VividMotion *m) { return m->stiffness > 0; }

static float duration(const VividMotion *m) {
    if (sprung(m)) return vv_spring_length(m->stiffness, m->damping);
    const float own = vv_curve_length(m->curve, m->duration);
    return own > 0 ? lasting(own) : 0.3f;
}

static float curve(const VividMotion *m, const VividKeyframe *f, float t) {
    if (f->curve.kind) return vivid_curve(f->curve, t);
    if (m->steps) return vivid_steps(m->steps, t);
    if (f->ease) return vivid_ease(f->ease, t);
    if (sprung(m)) return t >= 1 ? 1 : vv_spring_at(m->stiffness, m->damping, t * duration(m));
    return vv_curved(m->curve, m->ease, t);
}

static Value sample(const VividMotion *m, const VividTrack *t, float at) {
    Value value = {t->from, t->from_color};
    const VividKeyframe only = {.to = t->to, .color = t->to_color};
    const bool list = t->frames && t->count;
    const VividKeyframe *frames = list ? t->frames : &only;
    const float each = legs(t, duration(m)).each;
    float cursor = 0;
    for (size_t i = 0; i < (list ? t->count : 1); ++i) {
        const VividKeyframe *f = &frames[i];
        const float own = lasting(vv_curve_length(f->curve, f->duration)), leg = own > 0 ? own : each,
            start = cursor + lasting(f->delay);
        const Value to = {f->to, f->color};
        if (at <= start && (at < start || leg > 0)) return value;
        if (at < start + leg) return blend(value, to, curve(m, f, (at - start) / leg));
        value = to;
        cursor = start + leg;
    }
    return value;
}

static float pass(const VividMotion *m) {
    float longest = 0;
    for (size_t i = 0; i < m->count; ++i) longest = fmaxf(longest, legs(&m->tracks[i], duration(m)).length);
    return lasting(m->delay) + longest + lasting(m->end_delay);
}

static float whole(float pass, int loops) {
    return loops < 0 ? pass > 0 ? INFINITY : 0 : pass * (float)(loops > 1 ? loops : 1);
}

typedef struct { double at; float progress; bool finished; } Folded;

static Folded fold(double t, float pass, int loops, bool alternate, bool reversed) {
    const float total = whole(pass, loops);
    t = isfinite(t) ? fmax(0, t) : t > 0 && isfinite(total) ? total : 0;
    if (!(pass > 0)) return (Folded){0, 1, true};
    const bool finished = t >= total;
    const double rest = fmod(t, pass);
    const double turn = finished ? loops > 1 ? loops - 1 : 0 : round((t - rest) / pass);
    double at = finished ? pass : rest;
    if (alternate && fmod(turn, 2) >= 1) at = pass - at;
    if (reversed) at = pass - at;
    return (Folded){at, (float)(isfinite(total) ? fmin(1, t / total) : rest / pass), finished};
}

static void motion_into(const VividMotion *m, double t, VividPose *pose) {
    const Folded f = fold(t, pass(m), m->loops, m->alternate, m->reversed);
    for (size_t i = 0; i < m->count; ++i) {
        const VividTrack *track = &m->tracks[i];
        if ((unsigned)track->prop >= VV_PROPS) continue;
        Value v = sample(m, track, (float)f.at - lasting(m->delay));
        if (track->prop == VV_PROP_X || track->prop == VV_PROP_Y) v.value *= m->travel != 0 ? m->travel : 1;
        pose->set |= UINT64_C(1) << track->prop;
        pose->values[track->prop] = isfinite(v.value) ? v.value : 0;
        if (colored(track->prop)) pose->colors[track->prop - VV_PROP_FILL] = v.color;
    }
    pose->progress = f.progress;
    pose->finished = f.finished;
}

float vivid_motion_length(const VividMotion *m) { return m ? whole(pass(m), m->loops) : 0; }

VividPose vv_motion_pose(const VividMotion *m, double seconds) {
    VividPose pose = {0};
    if (m) motion_into(m, seconds, &pose);
    return pose;
}

VividPose vivid_motion_pose(const VividMotion *m, float seconds) { return vv_motion_pose(m, seconds); }

static bool labelled(const VividStep *step) { return step->place == VV_STEP_LABEL && step->label; }

static bool any_label(const VividSequence *s) {
    for (size_t i = 0; i < s->count; ++i)
        if (labelled(&s->steps[i])) return true;
    return false;
}

static float find(const VividStep *steps, size_t i, const float *starts) {
    for (size_t n = starts ? i : 0; n-- > 0;)
        if (steps[n].name && !strcmp(steps[n].name, steps[i].label)) return starts[n];
    return 0;
}

typedef struct { float pass; bool endless; } Span;

static Span walk(const VividSequence *s, double at, VividPose *pose) {
    enum { FEW = 32 };
    float few[FEW], *starts = s->count <= FEW ? few :
        any_label(s) ? malloc(s->count * sizeof(*starts)) : NULL;
    Span span = {0};
    float last = 0;
    for (size_t i = 0; i < s->count; ++i) {
        const VividStep *step = &s->steps[i];
        const float from = step->place == VV_STEP_AFTER ? span.pass : step->place == VV_STEP_WITH ? last :
                           labelled(step) ? find(s->steps, i, starts) : 0;
        const float start = lasting(from + step->offset);
        if (starts) starts[i] = start;
        if (!step->motion) continue;
        last = start;
        const float one = pass(step->motion), full = whole(one, step->motion->loops);
        span.endless |= isinf(full);
        span.pass = fmaxf(span.pass, start + (isinf(full) ? one : full));
        if (pose && at >= start) motion_into(step->motion, at - start, pose);
    }
    if (starts != few) free(starts);
    return span;
}

static bool endless(const VividSequence *s, Span span) { return span.endless && s->loops >= 0; }

float vivid_sequence_length(const VividSequence *s) {
    const Span span = s ? walk(s, 0, NULL) : (Span){0};
    return !s ? 0 : endless(s, span) ? INFINITY : whole(span.pass, s->loops);
}

static Folded onward(double t, float pass) {
    t = isfinite(t) ? fmax(0, t) : 0;
    return (Folded){t, (float)fmin(1, t / pass), false};
}

VividPose vv_sequence_pose(const VividSequence *s, double seconds) {
    VividPose pose = {0};
    if (!s) return pose;
    const Span span = walk(s, 0, NULL);
    const Folded f = endless(s, span) ? onward(seconds, span.pass) : fold(seconds, span.pass, s->loops,
        s->alternate, s->reversed);
    walk(s, f.at, &pose);
    pose.progress = f.progress;
    pose.finished = f.finished;
    return pose;
}

VividPose vivid_sequence_pose(const VividSequence *s, float seconds) { return vv_sequence_pose(s, seconds); }
