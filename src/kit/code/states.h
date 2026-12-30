#ifndef VV_CODE_STATES_H
#define VV_CODE_STATES_H

#include "../../editor/view.h"
#include "scan.h"

/* An edit scans again from its line until the state is what it was before. */
typedef struct {
    uint64_t source, revision;
    VividLanguage language;
    VvScan *states;
    unsigned capacity, filled;
    unsigned lines;
    unsigned from;
    unsigned to;
    unsigned changed, changed_end;
} VvStates;

void vv_states_free(VvStates *s);
/* Scans at most about budget bytes. Returns true while lines are left. */
bool vv_states_run(VvStates *s, const VividEditor *e, VividLanguage language, size_t budget);
VvScan vv_states_at(const VvStates *s, size_t line);

#endif
