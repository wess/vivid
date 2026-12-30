#ifndef VV_KIT_PAGES_H
#define VV_KIT_PAGES_H

#include "../kit.h"

/* Zero is a gap. Every page has the same number of cells, so the buttons don't move. */
enum { VV_PAGE_RUN = 10, VV_PAGE_CELLS = VV_PAGE_RUN * 4 + 5 };
size_t vv_pages(int64_t cells[VV_PAGE_CELLS], int64_t page, int64_t total, int siblings, int boundaries);

#endif
