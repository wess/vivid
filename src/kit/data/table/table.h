#ifndef VV_KIT_TABLE_H
#define VV_KIT_TABLE_H

#include "../data.h"

VividNode vv_cell(const VividTheme *theme, const VividColumn *column, float width, VividEdges pad);
float vv_columns_width(const VividColumn *columns, const float *widths, size_t count);
VividId vv_table_sheet(Vivid *ui, VividId parent, VividKey key, float width, bool grow);
VividEdges vv_cell_pad(const VividTheme *theme, VividScale step);

typedef struct {
    VvOrder order;
    VividRows own;
    float *widths;
    size_t columns;
    int sort, given;
    bool begun;
    size_t cursor, anchor;
    size_t header;
    float from;
} VvTableState;
VvTableState *vv_table_state(Vivid *ui, VividKey key);

typedef struct {
    VvWire wire;
    VividSelectMode select;
    VividRows *selection;
    size_t rows, column_count;
    const VividColumn *columns;
    float width;
} VvTable;
bool vv_table_event(Vivid *ui, const VividEvent *event, void *context);
bool vv_table_row(Vivid *ui, const VividEvent *event, void *context);
void vv_table_sort(Vivid *ui, const VvTable *table, VvTableState *state, size_t column);
void vv_table_resize(Vivid *ui, const VvTable *table, VvTableState *state, size_t column, float width);
void vv_table_head(Vivid *ui, VividId parent, const VvTable *table, const VvTableState *state,
                   const VividColumn *columns, float size, VividEdges pad, float end, bool lines);

#endif
