#include "tree.h"

const char *const vv_dev_role_names[VV_ROLES] = {
    "Group", "Text", "Button", "Toggle", "Slider", "Textbox", "Scroll", "Image", "Checkbox", "Radio", "Link",
    "Tab", "TabList", "Menu", "MenuItem", "List", "ListItem", "Table", "TableRow", "TableCell", "Tree",
    "TreeItem", "Dialog", "Alert", "Progress", "Heading", "Separator", "Tooltip", "Combobox", "Canvas"
};

const char *vv_dev_node_name(const VividNode *d) {
    static const char *const flows[] = {"Column", "Row", "Grid", "Overlay"};
    if (d->role == VV_GROUP) return (unsigned)d->flow < 4 ? flows[d->flow] : flows[0];
    return (unsigned)d->role < VV_ROLES && vv_dev_role_names[d->role] ? vv_dev_role_names[d->role] : "Group";
}
