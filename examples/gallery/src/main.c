#include "page.h"

static const Page *const pages[] = {
    &page_text, &page_buttons, &page_inputs, &page_choice, &page_date, &page_surface, &page_shell, &page_data,
    &page_pane, &page_nav, &page_overlays, &page_feedback, &page_chart, &page_code, &page_markdown, &page_ai,
    &page_settings, &page_motion, &page_media, &page_devtools,
};
enum { PAGES = sizeof(pages) / sizeof(*pages), GO = GALLERY_ACTIONS, SCHEME };

typedef struct { int64_t page; bool dark; } Gallery;

VividId page_section(Vivid *ui, VividId parent, const char *title) {
    const VividId id = vivid_node(ui, parent, (VividNode){.gap = 12, .align = VV_STRETCH});
    vivid_title(ui, id, (VividTitle){.text = title, .order = 5});
    return id;
}

static void view(Vivid *ui, const void *state) {
    const Gallery *g = state;
    const VividTheme *t = vivid_theme(ui);
    Row(.width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH, .fill = t->body) {
        Column(.width = 190, .padding = 12, .gap = 12, .align = VV_STRETCH, .rigid = true, .fill = t->surface,
               .borders = {0, 1, 0, 0}, .outline = t->border) {
            Scroll(.key = "pages", .keep_scroll = true, .height = VV_FLEX(1), .gap = 2, .align = VV_STRETCH)
            for (int64_t i = 0; i < PAGES; ++i) {
                const bool here = i == g->page;
                Row(.key = pages[i]->name, .action = GO, .index = i, .gap = 10, .padding = 8, .radius = 6,
                        .align = VV_CENTER, .role = VV_TAB_ITEM, .checked = here, .fill = here ||
                        vivid_hovered(ui, pages[i]->name) ? t->hover : (VividColor){0}) {
                    Icon(pages[i]->icon, .color = here ? VV_ACCENT : VV_DIMMED);
                    Label(pages[i]->name, .size = VV_SM);
                }
            }
            ToggleSwitch("Dark", .key = "dark", .checked = t->dark, .action = SCHEME);
        }
        Scroll(.key = "page", .keep_scroll = true, .width = VV_FLEX(1), .padding = 28,
                .gap = 28, .align = VV_STRETCH) {
            Title(pages[g->page]->name, .order = 2);
            if (pages[g->page]->view) pages[g->page]->view(ui, parent);
        }
    }
}

static bool update(void *state, VividEvent e) {
    Gallery *g = state;
    if (e.action == GO) {
        g->page = e.index;
        vivid_scroll_set(e.ui, vivid_key("page"), (VividPoint){0, 0});
        return true;
    }
    if (e.action == SCHEME) {
        vivid_theme_scheme(e.ui, e.value > 0 ? VV_SCHEME_DARK : VV_SCHEME_LIGHT);
        return true;
    }
    return pages[g->page]->update && pages[g->page]->update(e);
}

int main(int argc, char **argv) {
    Gallery state = {0};
    const VividApp app = {.title = "Gallery", .width = 1100, .height = 780, .view = view, .update = update,
                          .clear = VV_COLOR(0x242424)};
    return vivid_run(&app, &state, argc, argv);
}
