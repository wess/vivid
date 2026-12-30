#include "../check.h"

#include <vivid/kit.h>

#include "code/scan.h"
#include "code/command.h"
#include "code/edit.h"
#include "code/view.h"
#include "code/store.h"

int main(void) {
    languages();
    tables();
    incremental();
    commands();
    typing();
    finding();
    problems();
    pointer();
    modes();
    limits();
    store();
    colored();
    return REPORT("code");
}
