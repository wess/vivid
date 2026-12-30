#ifndef VIVID_ANIMATE_H
#define VIVID_ANIMATE_H

#include <vivid/motion.h>
#include <vivid/node.h>

/* Times are in seconds. For a single value that follows its target, see vivid/motion.h. */

typedef enum {
    VV_PROP_OPACITY, /* From zero to one. */
    VV_PROP_X, VV_PROP_Y, /* Points away from the node's place. Its siblings stay put. */
    VV_PROP_WIDTH, VV_PROP_HEIGHT,
    VV_PROP_MARGIN_TOP, VV_PROP_MARGIN_RIGHT, VV_PROP_MARGIN_BOTTOM, VV_PROP_MARGIN_LEFT,
    VV_PROP_PAD_TOP, VV_PROP_PAD_RIGHT, VV_PROP_PAD_BOTTOM, VV_PROP_PAD_LEFT,
    VV_PROP_RADIUS, VV_PROP_BORDER, VV_PROP_GAP, VV_PROP_FONT_SIZE,
    VV_PROP_TURN,    /* Degrees. */
    VV_PROP_SCALE,   /* This and the custom values are for the application to read. */
    VV_PROP_CUSTOM, VV_PROP_CUSTOM2, VV_PROP_CUSTOM3, VV_PROP_CUSTOM4, /* VV_PROP_CUSTOM + 15 is the last. */
    VV_PROP_FILL = VV_PROP_CUSTOM + 16, VV_PROP_INK, VV_PROP_OUTLINE,
    VV_PROPS
} VividProp;

typedef struct {
    float to;
    VividColor color;  /* Takes the place of to for a color. */
    float duration;    /* Zero shares what is left of the motion's duration. */
    float delay;       /* Holds the last value first. */
    VividEase ease;    /* VV_EASE_AUTO uses the motion's. */
    VividCurve curve;  /* Goes before the ease, and before the motion's steps. */
} VividKeyframe;

/* The path of one property. Give a single destination in to, or several in frames. */
typedef struct {
    VividProp prop;
    float from, to;
    VividColor from_color, to_color;
    const VividKeyframe *frames;
    size_t count;
} VividTrack;

enum { VV_FOREVER = -1 };

typedef struct {
    const VividTrack *tracks;
    size_t count;
    float duration; /* 0.3 by default. */
    float delay;
    float end_delay; /* Holds the last pose at the end of each pass. */
    VividEase ease;
    unsigned steps; /* Jumps between this many positions instead of gliding. */
    float stiffness, damping; /* A spring. It takes the place of duration and ease. */
    VividCurve curve;     /* Goes before the motion's ease. */
    int loops;            /* Zero and one run once. VV_FOREVER never ends. */
    bool alternate;       /* Every other pass runs backwards. */
    bool reversed;
    float travel; /* Multiplies x and y. One by default. */
} VividMotion;

/* Where a motion starts in a sequence. The offset moves it, and may be negative. */
typedef enum {
    VV_STEP_AFTER, /* After everything before it. */
    VV_STEP_WITH,  /* Together with the step before it. */
    VV_STEP_AT,    /* From the start of the sequence. */
    VV_STEP_LABEL  /* At the step whose name is label. */
} VividPlacement;
typedef struct {
    const VividMotion *motion; /* NULL only marks a place, with a name. */
    VividPlacement place;
    float offset;
    const char *name, *label;
} VividStep;

/* A later step wins when two set the same property. A step that loops forever makes the length
   infinite. */
typedef struct {
    const VividStep *steps;
    size_t count;
    int loops;
    bool alternate, reversed;
} VividSequence;

typedef struct {
    uint64_t set; /* One bit for each property that has a value. */
    float values[VV_PROPS];
    VividColor colors[3]; /* Fill, ink and outline. */
    float progress;
    bool finished;
} VividPose;

/* The length of every pass together. Infinite when it, or a step of the sequence, loops forever. */
float vivid_motion_length(const VividMotion *motion);
float vivid_sequence_length(const VividSequence *sequence);
/* The pose at a time. These keep no state. */
VividPose vivid_motion_pose(const VividMotion *motion, float seconds);
VividPose vivid_sequence_pose(const VividSequence *sequence, float seconds);
float vivid_pose_value(const VividPose *pose, VividProp prop, float fallback);
VividColor vivid_pose_color(const VividPose *pose, VividProp prop, VividColor fallback);
/* Writes a pose into a node, except for scale and the custom values. */
void vivid_pose(VividNode *node, const VividPose *pose);

/* Plays once, from the first frame that asks for the key. */
VividPose vivid_play(Vivid *ui, VividKey key, const VividMotion *motion);
VividPose vivid_play_sequence(Vivid *ui, VividKey key, const VividSequence *sequence);

/* A clock to play, pause and scrub, kept in the application's state. With an infinite length,
   reversing goes back to the start. */
typedef struct {
    double since;
    float at;
    float speed; /* Zero means one. */
    bool playing, reversed;
} VividPlayer;
void vivid_player_play(const Vivid *ui, VividPlayer *player, float length);
void vivid_player_pause(const Vivid *ui, VividPlayer *player, float length);
void vivid_player_toggle(const Vivid *ui, VividPlayer *player, float length);
void vivid_player_restart(const Vivid *ui, VividPlayer *player, float length);
void vivid_player_stop(VividPlayer *player, float length);
void vivid_player_seek(const Vivid *ui, VividPlayer *player, float seconds, float length);
void vivid_player_reverse(const Vivid *ui, VividPlayer *player, float length);
void vivid_player_speed(const Vivid *ui, VividPlayer *player, float speed, float length);
/* The position now. Asks for more frames while the clock runs. */
float vivid_player_time(Vivid *ui, const VividPlayer *player, float length);
bool vivid_player_running(const Vivid *ui, const VividPlayer *player, float length);

typedef enum { VV_FADE, VV_SLIDE_UP, VV_SLIDE_DOWN, VV_SLIDE_LEFT, VV_SLIDE_RIGHT } VividEffect;
VividMotion vivid_motion_enter(VividEffect effect, float distance); /* Zero moves 8 points. */
VividMotion vivid_motion_exit(VividEffect effect, float distance);
VividMotion vivid_motion_pulse(void);

/* From zero to one. It stays above zero until the exit has finished, so keep building the content
   while it is. */
float vivid_visibility(Vivid *ui, VividKey key, bool open, float duration, VividEase ease);
float vivid_visibility_curve(Vivid *ui, VividKey key, bool open, float duration, VividCurve curve);

typedef enum { VV_FROM_FIRST, VV_FROM_LAST, VV_FROM_CENTER, VV_FROM_INDEX } VividOrigin;
typedef enum { VV_AXIS_BOTH, VV_AXIS_X, VV_AXIS_Y } VividAxis;
typedef struct {
    float step, start; /* Seconds between neighbors, and before the first. */
    VividOrigin from;
    size_t index;      /* For VV_FROM_INDEX. */
    size_t columns;    /* Lays the items out as a grid. */
    VividAxis axis;
    VividEase ease;    /* Reshapes the spacing. VV_EASE_AUTO keeps it even. */
    VividCurve curve;  /* Goes before the ease. */
    bool reversed;
} VividStagger;
float vivid_stagger(const VividStagger *stagger, size_t index, size_t total);
float vivid_stagger_length(const VividStagger *stagger, size_t total);
/* Spreads a value instead of a delay. */
float vivid_stagger_value(const VividStagger *stagger, size_t index, size_t total, float from, float to);

#endif
