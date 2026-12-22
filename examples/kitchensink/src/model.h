#ifndef KITCHEN_MODEL_H
#define KITCHEN_MODEL_H
#include <vivid.h>

enum {
    RUN = 1, MOTION, DENSITY, NAME, MODE, RESET, SCROLL, TOP, CONTROLS, DETAILS, STRESS
};

typedef struct {
    float density, scroll;
    unsigned runs, mode, cursor, section;
    bool motion, stress;
    char name[96];
} Kitchen;

Kitchen kitchen_initial(void);
bool kitchen_update(void *state, VividEvent event);
void kitchen_view(Vivid *ui, const void *state);
#endif
