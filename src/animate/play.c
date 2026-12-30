#include "animate.h"

typedef struct { double start; bool started; } Play;

static double elapsed(Vivid *ui, VividKey key, float length) {
    if (!ui || !key) return INFINITY;
    Play *p = vivid_state(ui, vivid_subkey(key, "play"), sizeof(*p), NULL);
    if (!p) return INFINITY;
    if (!p->started) *p = (Play){ui->time, true};
    if (ui->hub->reduced_motion) return isfinite(length) ? length : 0;
    const double t = ui->time - p->start;
    if (t < length) vivid_animate(ui);
    return t;
}

VividPose vivid_play(Vivid *ui, VividKey key, const VividMotion *m) {
    return vv_motion_pose(m, elapsed(ui, key, vivid_motion_length(m)));
}

VividPose vivid_play_sequence(Vivid *ui, VividKey key, const VividSequence *s) {
    return vv_sequence_pose(s, elapsed(ui, key, vivid_sequence_length(s)));
}

static double position(const Vivid *ui, const VividPlayer *p, float length) {
    const double moved = p->playing ? fmax(0, vv_clock(ui) - p->since) * (p->speed > 0 ? p->speed : 1) : 0;
    return fmin(fmax(0, p->reversed ? p->at - moved : p->at + moved), length);
}

static float first(const VividPlayer *p, float length) {
    return p->reversed && isfinite(length) ? length : 0;
}

static bool settled(const Vivid *ui, const VividPlayer *p, float length) {
    const double at = position(ui, p, length);
    return p->reversed ? at <= 0 : at >= length;
}

static void anchor(const Vivid *ui, VividPlayer *p, double at) {
    p->at = (float)at;
    p->since = vv_clock(ui);
}

bool vivid_player_running(const Vivid *ui, const VividPlayer *p, float length) {
    return ui && p && p->playing && !settled(ui, p, length);
}

void vivid_player_play(const Vivid *ui, VividPlayer *p, float length) {
    if (!ui || !p || vivid_player_running(ui, p, length)) return;
    anchor(ui, p, settled(ui, p, length) ? first(p, length) : position(ui, p, length));
    p->playing = true;
}

void vivid_player_pause(const Vivid *ui, VividPlayer *p, float length) {
    if (!ui || !p) return;
    anchor(ui, p, position(ui, p, length));
    p->playing = false;
}

void vivid_player_toggle(const Vivid *ui, VividPlayer *p, float length) {
    if (vivid_player_running(ui, p, length)) vivid_player_pause(ui, p, length);
    else vivid_player_play(ui, p, length);
}

void vivid_player_restart(const Vivid *ui, VividPlayer *p, float length) {
    if (!ui || !p) return;
    anchor(ui, p, first(p, length));
    p->playing = true;
}

void vivid_player_stop(VividPlayer *p, float length) {
    if (!p) return;
    p->at = first(p, length);
    p->playing = false;
}

void vivid_player_seek(const Vivid *ui, VividPlayer *p, float seconds, float length) {
    if (ui && p && isfinite(seconds)) anchor(ui, p, vv_clamp(seconds, 0, length));
}

void vivid_player_reverse(const Vivid *ui, VividPlayer *p, float length) {
    if (!ui || !p) return;
    anchor(ui, p, position(ui, p, length));
    p->reversed = !p->reversed;
}

void vivid_player_speed(const Vivid *ui, VividPlayer *p, float speed, float length) {
    if (!ui || !p || !(speed > 0) || !isfinite(speed)) return;
    anchor(ui, p, position(ui, p, length));
    p->speed = speed;
}

double vv_player_time(Vivid *ui, const VividPlayer *p, float length) {
    if (!ui || !p) return 0;
    if (vivid_player_running(ui, p, length)) vivid_animate(ui);
    return position(ui, p, length);
}

float vivid_player_time(Vivid *ui, const VividPlayer *p, float length) {
    return (float)vv_player_time(ui, p, length);
}

typedef struct { float from, value; double since; uint64_t frame; bool open, started; } Presence;

static Presence *presence(Vivid *ui, VividKey key, bool open) {
    Presence *p = vivid_state(ui, vivid_subkey(key, "presence"), sizeof(*p), NULL);
    if (p && p->started && p->frame == ui->frame && p->open != open)
        p = vivid_state(ui, vivid_subkey(key, "presence twin"), sizeof(*p), NULL);
    return p;
}

float vivid_visibility(Vivid *ui, VividKey key, bool open, float duration, VividEase ease) {
    return vv_min(1, vv_visibility(ui, key, open, duration, (VividCurve){0}, ease));
}

float vivid_visibility_curve(Vivid *ui, VividKey key, bool open, float duration, VividCurve curve) {
    return vv_min(1, vv_visibility(ui, key, open, duration, curve, VV_EASE_AUTO));
}

float vv_visibility(Vivid *ui, VividKey key, bool open, float duration, VividCurve curve, VividEase ease) {
    duration = vv_curve_length(curve, duration);
    if (!ui || !key || !(duration > 0) || ui->hub->reduced_motion) return open;
    Presence *p = presence(ui, key, open);
    if (!p) return open;
    if (!p->started || p->open != open) {
        *p = (Presence){.from = p->value, .value = p->value, .since = ui->time,
            .open = open, .started = true};
    }
    p->frame = ui->frame;
    const float t = vv_clamp((float)((ui->time - p->since) / duration), 0, 1);
    p->value = t >= 1 ? open : p->from + ((float)open - p->from) * vv_curved(curve, ease, t);
    if (p->value == (float)open) return p->value;
    vivid_animate(ui);
    return vv_max(p->value, 0.001f);
}
