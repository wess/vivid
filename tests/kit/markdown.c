#include "../check.h"

#include <time.h>
#include <vivid/kit.h>

#include "../../src/kit/code/highlight.h"
#include "../../src/kit/markdown/view.h"
#include "markdown/line.h"
#include "markdown/block.h"
#include "markdown/drive.h"
#include "markdown/read.h"
#include "markdown/write.h"
#include "markdown/parse.h"

int main(void) {
    parsing();
    inlines();
    lines();
    blocks();
    growing();
    hostile();
    pressing();
    reading();
    contrast();
    wheels();
    huge();
    writing();
    showing();
    reading_only();
    edges();
    return REPORT("markdown");
}
