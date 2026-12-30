#ifndef VV_KIT_DEVTOOLS_TREE_H
#define VV_KIT_DEVTOOLS_TREE_H

#include "../store/store.h"

/* Parents come before children, and end is the position after the last node inside. */
typedef struct {
    uint64_t name_id;
    VividKey key;
    const char *name, *file;
    uint32_t parent, end, key_text, label, words;
    uint32_t options, option_count;
    int line, layer;
    uint16_t depth;
    uint8_t role;
    bool marked, disabled, hidden, focusable;
    bool shown, seen;
    bool twice;
    VividRect rect, clip;
    VividEdges margin, border, padding;
} VvElement;

typedef struct {
    uint8_t severity, rule;
    uint32_t element;
    char message[128];
} VvFinding;
enum { VV_DEV_FINDINGS = 2000 };

typedef struct {
    VvElement *items;
    VividId *ids;
    unsigned count, capacity, id_capacity;
    char *text;
    size_t used, room;
    uint32_t *slots;
    unsigned slot_count, slot_capacity;
    uint32_t *places;
    unsigned place_count, place_capacity;
    VvFinding *findings;
    unsigned finding_count, finding_capacity, finding_total, finding_limit;
} VvTree;

typedef struct {
    bool (*skip)(const void *context, const Vivid *ui, VividId id);
    const void *context;
    const struct VvPanel *panel;
} VvReader;
bool vv_dev_tree_read(VvTree *tree, const Vivid *ui, const VvReader *reader);
unsigned vv_dev_tree_count(const Vivid *ui, const VvReader *reader);
void vv_dev_tree_free(VvTree *tree);
bool vv_dev_tree_same(const VvTree *a, const VvTree *b);

static inline const char *vv_dev_tree_text(const VvTree *t, uint32_t at) {
    return at < t->used ? t->text + at : "";
}

static inline bool vv_dev_edged(VividEdges e) {
    return e.top != 0 || e.right != 0 || e.bottom != 0 || e.left != 0;
}

uint32_t vv_dev_tree_find(const VvTree *tree, uint64_t name_id);
uint32_t vv_dev_tree_place(const VvTree *tree, VividId id);
VividId vv_dev_tree_at(const Vivid *ui, float x, float y, const VvReader *reader);
const char *vv_dev_node_name(const VividNode *node);
extern const char *const vv_dev_role_names[VV_ROLES];

void vv_dev_tree_audit(VvTree *tree, const Vivid *ui);
typedef enum {
    VV_DEV_RULE_CONTRAST, VV_DEV_RULE_LABEL, VV_DEV_RULE_KEY, VV_DEV_RULE_REACH, VV_DEV_RULE_COLLAPSED,
    VV_DEV_RULE_TARGET, VV_DEV_RULE_CUT,
    VV_DEV_RULE_OVERFLOW, VV_DEV_RULE_SMALL, VV_DEV_RULE_DEEP, VV_DEV_RULES
} VvRule;
extern const char *const vv_dev_rule_names[VV_DEV_RULES];
void vv_dev_finding(VvTree *tree, VvRule rule, VividDevSeverity severity, uint32_t element,
    const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 5, 6)))
#endif
    ;
typedef struct { VividRect rect; int layer; uint32_t code; } VvSpot;
typedef struct { VvSpot *items; struct VvBounds *bounds; int *layers; unsigned count; } VvSpots;
bool vv_dev_spots_index(VvSpots *spots);
void vv_dev_spots_free(VvSpots *spots);
bool vv_dev_small_target(VividRect rect);
bool vv_dev_spots_crowded(const VvSpots *spots, uint32_t element, VividRect rect);
void vv_dev_audit_contrast(VvTree *tree, const Vivid *ui);

typedef struct { char name[24], value[104]; VividColor color; bool swatch; } VvFact;
typedef struct { VvFact items[80]; unsigned count; } VvFacts;
typedef struct {
    bool live;
    VvFacts styles, layout, attributes, options;
    VividRect rect;
} VvDetail;
void vv_dev_detail_read(VvDetail *detail, const Vivid *ui, VividId id);
void vv_dev_styles_read(VvFacts *facts, const VividNode *node);
void vv_dev_fact(VvFacts *facts, const char *name, const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 3, 4)))
#endif
    ;
void vv_dev_fact_color(VvFacts *facts, const char *name, VividColor color);
bool vv_dev_color(char out[10], VividColor color);
void vv_dev_fact_number(VvFacts *facts, const char *name, double value);
void vv_dev_fact_edges(VvFacts *facts, const char *name, VividEdges edges);
const char *vv_dev_short(char out[VV_DECIMAL], double value);

#endif
