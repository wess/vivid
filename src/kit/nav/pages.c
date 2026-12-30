#include "pages.h"

size_t vv_pages(int64_t cells[VV_PAGE_CELLS], int64_t page, int64_t total, int siblings, int boundaries) {
    const int64_t side = siblings < 0 ? 0 : siblings > VV_PAGE_RUN ? VV_PAGE_RUN : siblings;
    const int64_t ends = boundaries < 0 ? 0 : boundaries > VV_PAGE_RUN ? VV_PAGE_RUN : boundaries;
    const int64_t most = side * 2 + 3 + ends * 2, middle = side * 2 + 1;
    size_t n = 0;
    if (total <= 0) return 0;
    if (total <= most) {
        for (int64_t i = 1; i <= total; ++i) cells[n++] = i;
        return n;
    }
    int64_t from = page < 1 ? 1 : page > total ? total : page;
    from = from <= ends + side + 2 ? ends + 2 : from >= total - ends - side - 1 ? total -
        ends - middle : from - side;
    const bool before = from > ends + 2, after = from + middle - 1 < total - ends - 1;
    for (int64_t i = 1; i <= ends; ++i) cells[n++] = i;
    cells[n++] = before ? 0 : ends + 1;
    for (int64_t i = 0; i < middle; ++i) cells[n++] = from + i;
    cells[n++] = after ? 0 : total - ends;
    for (int64_t i = ends; i > 0; --i) cells[n++] = total - i + 1;
    return n;
}
