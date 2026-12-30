#ifndef GALLERY_PAGE_H
#define GALLERY_PAGE_H

#include <vivid.h>
#include <vivid/kit.h>

typedef struct {
    const char *name, *icon;
    void (*view)(Vivid *ui, VividId parent);
    bool (*update)(VividEvent event);
} Page;

/* The application's own actions start here. Pages use smaller numbers. */
enum { GALLERY_ACTIONS = 100000 };

extern const Page page_text, page_buttons, page_inputs, page_choice, page_date, page_surface, page_shell,
    page_data, page_pane, page_nav, page_overlays, page_feedback, page_chart, page_code, page_markdown,
    page_ai, page_settings, page_motion, page_media, page_devtools;

VividId page_section(Vivid *ui, VividId parent, const char *title);
#define Section(title) VV_INSIDE(page_section(ui, parent, title))
#define Examples(...) Row(.gap = 12, .align = VV_CENTER, .wrap = true, __VA_ARGS__)

#endif
