#include "model.h"
#include <string.h>

Kitchen kitchen_initial(void) {
    return (Kitchen){.density = 0.64f, .motion = true, .cursor = 6, .name = "Aurora"};
}

static unsigned previous(const Kitchen *model, unsigned at) {
    if (at) --at;
    while (at && ((unsigned char)model->name[at] & 0xc0) == 0x80) --at;
    return at;
}

static unsigned next(const Kitchen *model, unsigned at) {
    if (model->name[at]) ++at;
    while (((unsigned char)model->name[at] & 0xc0) == 0x80) ++at;
    return at;
}

static void edit(Kitchen *model, VividEvent e) {
    const unsigned length = (unsigned)strlen(model->name);
    unsigned at = model->cursor > length ? length : model->cursor;
    if (e.kind == VV_TEXT_INPUT) {
        size_t amount = strcspn(e.text, "\r\n\t");
        if (amount > sizeof(model->name) - length - 1) {
            amount = sizeof(model->name) - length - 1;
            while (amount && ((unsigned char)e.text[amount] & 0xc0) == 0x80) --amount;
        }
        memmove(model->name + at + amount, model->name + at, length - at + 1);
        memcpy(model->name + at, e.text, amount);
        at += (unsigned)amount;
    } else if (e.kind == VV_KEY_DOWN) {
        if (e.keyboard == VV_LEFT) at = previous(model, at);
        else if (e.keyboard == VV_RIGHT) at = next(model, at);
        else if (e.keyboard == VV_HOME) at = 0;
        else if (e.keyboard == VV_END) at = length;
        else if (e.keyboard == VV_BACKSPACE || e.keyboard == VV_DELETE) {
            const unsigned from = e.keyboard == VV_BACKSPACE ? previous(model, at) : at;
            const unsigned to = e.keyboard == VV_DELETE ? next(model, at) : at;
            memmove(model->name + from, model->name + to, length - to + 1);
            at = from;
        }
    }
    model->cursor = at;
}

static Kitchen reduce(Kitchen model, VividEvent e) {
    switch (e.action) {
        case RUN: if (e.kind == VV_PRESS) model.runs++; break;
        case MOTION: if (e.kind == VV_PRESS) model.motion = !model.motion; break;
        case DENSITY: if (e.kind == VV_CHANGE) model.density = e.value; break;
        case NAME: edit(&model, e); break;
        case MODE: if (e.kind == VV_PRESS) model.mode = (model.mode + 1) % 3; break;
        case RESET: if (e.kind == VV_PRESS) model = kitchen_initial(); break;
        case SCROLL: if (e.kind == VV_WHEEL) model.scroll = e.value; break;
        case TOP: if (e.kind == VV_PRESS) { model.scroll = 0; model.section = 0; } break;
        case CONTROLS: if (e.kind == VV_PRESS) { model.scroll = 216; model.section = 1; } break;
        case DETAILS: if (e.kind == VV_PRESS) { model.scroll = 720; model.section = 2; } break;
        case STRESS: if (e.kind == VV_PRESS) model.stress = !model.stress; break;
        default: break;
    }
    return model;
}

bool kitchen_update(void *state, VividEvent event) {
    Kitchen *model = state;
    if (event.kind == VV_KEY_DOWN && event.action != NAME) return false;
    if (event.kind == VV_KEY_DOWN && event.action == NAME &&
        (event.keyboard == VV_SPACE || event.keyboard == VV_ENTER)) return false;
    *model = reduce(*model, event);
    return true;
}
