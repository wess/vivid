#include "../kit.h"
#include "../../animate/animate.h"
#include <vivid/kit/motion.h>

#define BOX(p) (VividNode){.flow = (p).flow, .gap = (p).gap, .align = (p).align}

enum { REST, MOVING, DONE };

static int *stage(Vivid *ui, const VvWire *wire) {
    return wire->on || wire->action ? vivid_state(ui, vivid_subkey(wire->key, "stage"), sizeof(int), NULL) :
        NULL;
}

static void tell(Vivid *ui, const VvWire *wire, int *last, int next, float value) {
    if (!last || *last == next) return;
    *last = next;
    vv_send_after(ui, wire, (VividEvent){.kind = VV_CHANGE, .value = value});
}

static void settle(Vivid *ui, VvWire wire, bool open, float at) {
    int *last = stage(ui, &wire);
    if (at == (float)open) tell(ui, &wire, last, open ? DONE : REST, open);
}

VividId vivid_transition(Vivid *ui, VividId parent, VividTransition p) {
    VividNode n = BOX(p);
    n.id = VV_KEYED(ui, parent, p, "transition");
    VividMotion m = vivid_motion_enter(p.effect, p.distance);
    const float duration = vv_curve_length(p.curve, p.duration);
    if (duration > 0) m.duration = duration;
    m.delay = p.delay;
    m.ease = p.ease;
    m.curve = p.curve;
    VV_PLACE(n, p);
    const VividPose pose = vivid_play(ui, n.id, &m);
    vivid_pose(&n, &pose);
    const VvWire wire = VV_WIRE(n.id, p);
    int *last = stage(ui, &wire);
    if (pose.finished) tell(ui, &wire, last, DONE, 1);
    return vivid_node(ui, parent, n);
}

VividId vivid_presence(Vivid *ui, VividId parent, VividPresence p) {
    VividNode n = BOX(p);
    n.id = VV_KEYED(ui, parent, p, "presence");
    const float duration = vv_curve_length(p.curve, p.duration);
    const float seen = vv_visibility(ui, n.id, p.open, duration > 0 ? duration : 0.18f, p.curve, p.ease);
    settle(ui, VV_WIRE(n.id, p), p.open, seen);
    if (seen <= 0) return VV_NONE;
    const VividMotion m = vivid_motion_enter(p.effect, p.distance);
    VV_PLACE(n, p);
    n.fade = 1 - vv_clamp(seen, 0, 1);
    if (m.count > 1)
        *(m.tracks[1].prop == VV_PROP_X ? &n.shift.x : &n.shift.y) = m.tracks[1].from * m.travel * (1 - seen);
    return vivid_node(ui, parent, n);
}

VividId vivid_collapse(Vivid *ui, VividId parent, VividCollapse p) {
    const VividKey key = VV_KEYED(ui, parent, p, "collapse"), content = vivid_subkey(key, "content");
    const float duration = vv_curve_length(p.curve, p.duration);
    const float open = vv_tween(ui, vivid_subkey(key, "open"), p.open,
        duration > 0 ? duration : 0.18f, p.curve, p.ease);
    settle(ui, VV_WIRE(key, p), p.open, open);
    if (!p.open && open == 0) return VV_NONE;
    VividNode n = {.id = key, .clip = true, .align = p.align ? p.align : VV_STRETCH};
    VV_PLACE(n, p);
    VividRect last = {0};
    if (open != 1) {
        vivid_rect(ui, content, &last);
        n.height = fmaxf(0.01f, last.h * open);
        n.min_height = 0;
        n.fade = 1 - vv_clamp(open, 0, 1);
    }
    return vivid_node(ui, vivid_node(ui, parent, n), (VividNode){
        .id = content, .rigid = true, .gap = p.gap, .align = p.align ? p.align : VV_STRETCH});
}

VividId vivid_animated(Vivid *ui, VividId parent, VividAnimated p) {
    VividNode n = BOX(p);
    n.id = VV_KEYED(ui, parent, p, "animated");
    VV_PLACE(n, p);
    VividPose pose;
    bool moving, done;
    if (p.player) {
        const float length = p.sequence ? vivid_sequence_length(p.sequence) : vivid_motion_length(p.motion);
        const double at = vv_player_time(ui, p.player, length);
        pose = p.sequence ? vv_sequence_pose(p.sequence, at) : vv_motion_pose(p.motion, at);
        moving = vivid_player_running(ui, p.player, length);
        done = p.player->playing && !moving;
    } else {
        pose = p.sequence ? vivid_play_sequence(ui, n.id, p.sequence) : vivid_play(ui, n.id, p.motion);
        done = pose.finished;
        moving = !done;
    }
    const VvWire wire = VV_WIRE(n.id, p);
    int *last = stage(ui, &wire);
    if (moving || (done && last && *last == REST)) tell(ui, &wire, last, MOVING, 0);
    if (done) tell(ui, &wire, last, DONE, 1);
    vivid_pose(&n, &pose);
    return vivid_node(ui, parent, n);
}
