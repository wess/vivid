#include "../check.h"

#include <vivid/kit.h>
#include "../../src/kit/choice/slider.h"

typedef struct {
    bool on, some, live, picks[4], topics[4], disabled, big;
    int64_t plan, sort, view;
    double volume, price[2];
    float stars, halves;
    unsigned sent;
    VividEvent last;
    char text[32];
} State;
enum { ON = 1, SOME, LIVE, PICKS, PLAN, SORT, TOPICS, VIEW, VOLUME, PRICE, STARS, HALVES, DOT };

static const VividOption four[] = {
    {.label = "One"}, {.label = "Two", .disabled = true}, {.label = "Three"}, {.label = "Four"},
};

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.padding = 20, .gap = 10, .width = 400, .align = VV_STRETCH) {
        Checkbox("On", .checked = s->on, .action = ON, .key = "on", .disabled = s->disabled);
        Checkbox("Some", .indeterminate = s->some, .action = SOME, .key = "some", .index = 5);
        Radio("Dot", .checked = s->on, .action = DOT, .key = "dot");
        CheckboxGroup("Picks", .options = four, .count = 4, .checked = s->picks, .action = PICKS,
            .key = "picks", .disabled = s->disabled);
        RadioGroup("Plan", .options = four, .count = 4, .selected = s->plan, .action = PLAN, .key = "plan",
            .disabled = s->disabled);
        Chip("Live", .checked = s->live, .action = LIVE, .key = "live");
        ChipGroup("Sort", .options = four, .count = 4, .selected = s->sort, .clearable = true,
            .action = SORT, .key = "sort");
        ChipGroup("Topics", .options = four, .count = 4, .multiple = true, .checked = s->topics,
            .action = TOPICS, .key = "topics");
        SegmentedControl(four, .count = 4, .selected = s->view, .action = VIEW, .key = "view",
            .label = "View", .disabled = s->disabled);
        ValueSlider("Volume", .value = s->volume, .action = VOLUME, .key = "volume",
            .disabled = s->disabled, .suffix = "%");
        RangeSlider("Price", .low = s->price[0], .high = s->price[1], .gap = 10, .step = 5,
            .action = PRICE, .key = "price");
        Rating("Stars", .value = s->stars, .clearable = true, .action = STARS, .key = "stars",
            .disabled = s->disabled);
        Rating("Halves", .value = s->halves, .fractions = 2, .action = HALVES, .key = "halves",
            .self = VV_SELF_START);
        Rating("Fixed", .value = 2.5f, .readonly = true, .action = STARS, .key = "fixed");
        CheckboxGroup("None", .action = ON);
        RadioGroup("None", .options = four, .selected = 99, .key = "nothing");
        ChipGroup(NULL, .count = 3);
        SegmentedControl(NULL, .count = 7, .selected = 3);
        SegmentedControl(four, .count = 4, .selected = -7, .key = "off");
        ValueSlider("Bad", .value = NAN, .min = INFINITY, .max = -4, .step = -1, .key = "bad");
        ValueSlider("Flat", .value = 900, .min = 7, .max = 7, .step = 0, .key = "flat");
        RangeSlider("Swapped", .low = 90, .high = -INFINITY, .gap = 1e9, .key = "swapped");
        Rating("Odd", .value = NAN, .count = 4000000000u, .fractions = 4000000000u, .key = "odd");
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.kind != VV_CHANGE) return false;
    s->sent++;
    s->last = e;
    snprintf(s->text, sizeof(s->text), "%s", e.text ? e.text : "");
    const bool on = e.value > 0;
    switch (e.action) {
        case ON: s->on = on; return true;
        case SOME: s->some = !on; return true;
        case LIVE: s->live = on; return true;
        case DOT: return true;
        case PICKS: s->picks[e.index] = on; return true;
        case PLAN: s->plan = e.index; return true;
        case SORT: s->sort = e.index; return true;
        case TOPICS: s->topics[e.index] = on; return true;
        case VIEW: s->view = e.index; return true;
        case VOLUME: s->volume = *(const double *)e.data; return true;
        case PRICE: memcpy(s->price, e.data, sizeof(s->price)); return true;
        case STARS: s->stars = e.value; return true;
        case HALVES: s->halves = e.value; return true;
        default: return false;
    }
}

static double now;
static bool still(const Vivid *ui) { return !vivid_changed(ui) && !isfinite(vivid_deadline(ui)); }
static void frame(Vivid *ui) { vivid_frame(ui, 440, 1400, 1, now += 0.016); }
static void settle(Vivid *ui) { for (int i = 0; i < 60; ++i) frame(ui); }
static void point(Vivid *ui, float x, float y, int held) {
    static int before;
    vivid_pointer(ui, x, y, held == before ? -1 : held);
    before = held;
    frame(ui);
}

static void click(Vivid *ui, float x, float y) { point(ui, x, y, 1); point(ui, x, y, 0); }
static void click_rect(Vivid *ui, VividRect r) { click(ui, r.x + r.w / 2, r.y + r.h / 2); }
static void press(Vivid *ui, VividKeyboardKey k) { vivid_keyboard(ui, k, 0); frame(ui); }

static VividKey option(const char *key, size_t i) {
    return vivid_indexkey(vivid_subkey(vivid_key(key), "option"), i);
}

static VividRect option_rect(Vivid *ui, const char *key, size_t i) {
    VividRect r = {-1, -1, 0, 0};
    CHECK(vivid_rect(ui, option(key, i), &r));
    return r;
}

static void figures(void) {
    static const struct { double value; VvFigure style; const char *text; } all[] = {
        {0, {0}, "0"}, {-0.001, {.decimals = 2}, "0.00"}, {-0.006, {.decimals = 2}, "-0.01"},
        {1234567, {.group = true}, "1,234,567"}, {999.5, {.group = true}, "1,000"}, {-1234.5, {.decimals = 1,
        .group = true}, "-1,234.5"}, {0.1, {.decimals = 9, .trim = true}, "0.1"},
        {2.50, {.decimals = 2, .trim = true}, "2.5"}, {3, {.decimals = 2, .trim = true}, "3"}, {1.25e15, {0},
        "1.25e15"}, {9.999e99, {0}, "1e100"}, {12, {.prefix = "$", .suffix = "!"}, "$12!"}, {INFINITY, {0},
        "\u221e"}, {-INFINITY, {0}, "-\u221e"}, {NAN, {.prefix = "$"}, "\u2013"}, {99999999999.5,
        {.decimals = 9, .group = true}, "99,999,999,999.5000"},
    };
    char out[64], tiny[4];
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        vv_figure(out, sizeof(out), all[i].value, all[i].style);
        CHECK(!strcmp(out, all[i].text));
        if (strcmp(out, all[i].text)) fprintf(stderr, "  %s, not %s\n", out, all[i].text);
    }
    CHECK(!strcmp(vv_figure(tiny, sizeof(tiny), 123456, (VvFigure){0}), "123"));
    CHECK(vv_figure_places(1) == 0 && vv_figure_places(0.5) == 1 && vv_figure_places(0.25) == 2 &&
        vv_figure_places(0.1) == 1);
    CHECK(vv_figure_places(0) == 0 && vv_figure_places(NAN) == 0 && vv_figure_places(1e300) == 0 &&
        vv_figure_places(1e-30) == 9);
}

static void tracks(void) {
    VvTrack t = {.min = 0, .max = 100, .step = 1, .gap = 10, .low = 20, .high = 50,
        .pair = true, .thumb = 16};
    vv_slider_move(&t, false, 60);
    CHECK(t.low == 40 && t.high == 50);
    vv_slider_move(&t, true, 10);
    CHECK(t.low == 40 && t.high == 50);
    vv_slider_move(&t, true, 999);
    CHECK(t.high == 100);
    VvTrack swapped = {.low = 80, .high = 20, .pair = true};
    vv_slider_settle(&swapped);
    CHECK(swapped.max == 100 && swapped.step == 1 && swapped.low == 20 && swapped.high == 80);
    VvTrack close = {.max = 100, .low = 40, .high = 45, .gap = 10, .pair = true};
    vv_slider_settle(&close);
    CHECK(close.low == 40 && close.high == 50);
    VvTrack wide = {.max = 100, .low = 40, .high = 45, .gap = 500, .pair = true};
    vv_slider_settle(&wide);
    CHECK(wide.low == 0 && wide.high == 100);
    VvTrack odd = {.min = 1, .max = 10, .step = 4, .high = 6};
    vv_slider_settle(&odd);
    CHECK(odd.high == 5 && vv_slider_snap(&odd, 9.9) == 9 && vv_slider_snap(&odd, 10) == 10);
    CHECK(vv_slider_step(&odd, 10, -1) == 5 || vv_slider_step(&odd, 10, -1) == 9);
    CHECK(vv_slider_step(&odd, 9, 1) == 10 && vv_slider_step(&odd, 1, -1) == 1 &&
        vv_slider_snap(&odd, NAN) == 1);
    const VividRect r = {10, 0, 116, 20};
    NEAR(vv_slider_x(&t, r, 0), 18);
    NEAR(vv_slider_x(&t, r, 100), 118);
    NEAR(vv_slider_value(&t, r, 68), 50);
    CHECK(vv_slider_value(&t, (VividRect){0, 0, 4, 20}, 2) == 0);
}

static void boxes(Vivid *ui, State *s) {
    click_rect(ui, rect_of(ui, "on"));
    CHECK(s->on && s->last.action == ON && s->last.value == 1);
    click_rect(ui, rect_of(ui, "on"));
    CHECK(!s->on && s->last.value == 0);
    vivid_focus(ui, "on");
    press(ui, VV_SPACE);
    CHECK(s->on);
    s->some = true;
    frame(ui);
    click_rect(ui, rect_of(ui, "some"));
    CHECK(s->last.action == SOME && s->last.value == 1 && s->last.index == 5 && !s->some);
    const unsigned sent = s->sent;
    click_rect(ui, rect_of(ui, "dot"));
    CHECK(s->sent == sent);
    s->on = false;
    frame(ui);
    click_rect(ui, rect_of(ui, "dot"));
    CHECK(s->sent == sent + 1 && s->last.action == DOT && s->last.value == 1);
    click_rect(ui, rect_of(ui, "live"));
    CHECK(s->live && s->last.action == LIVE);
}

static void groups(Vivid *ui, State *s) {
    click_rect(ui, option_rect(ui, "picks", 2));
    CHECK(s->picks[2] && s->last.index == 2 && !strcmp(s->text, "Three") && s->last.value == 1);
    unsigned sent = s->sent;
    click_rect(ui, option_rect(ui, "picks", 1));
    CHECK(s->sent == sent);
    vivid_focus_key(ui, option("picks", 0));
    press(ui, VV_DOWN);
    CHECK(vivid_key_focused(ui, option("picks", 2)) && s->sent == sent);
    press(ui, VV_SPACE);
    CHECK(!s->picks[2] && s->sent == sent + 1);
    press(ui, VV_END);
    CHECK(vivid_key_focused(ui, option("picks", 3)));
    press(ui, VV_DOWN);
    CHECK(vivid_key_focused(ui, option("picks", 0)));
    press(ui, VV_UP);
    vivid_keyboard(ui, VV_TAB, 0);
    frame(ui);
    CHECK(vivid_key_focused(ui, option("plan", 0)));
    vivid_keyboard(ui, VV_TAB, VV_SHIFT);
    frame(ui);
    CHECK(vivid_key_focused(ui, option("picks", 3)));
    vivid_focus_key(ui, option("plan", 0));
    press(ui, VV_RIGHT);
    CHECK(s->plan == 2 && s->last.action == PLAN && !strcmp(s->text, "Three"));
    press(ui, VV_LEFT);
    CHECK(s->plan == 0);
    sent = s->sent;
    click_rect(ui, option_rect(ui, "plan", 0));
    CHECK(s->sent == sent);
    click_rect(ui, option_rect(ui, "plan", 3));
    CHECK(s->plan == 3);
    click_rect(ui, option_rect(ui, "sort", 2));
    CHECK(s->sort == 2);
    click_rect(ui, option_rect(ui, "sort", 2));
    CHECK(s->sort == VV_NO_OPTION);
    click_rect(ui, option_rect(ui, "topics", 0));
    click_rect(ui, option_rect(ui, "topics", 3));
    CHECK(s->topics[0] && s->topics[3] && !s->topics[2]);
    click_rect(ui, option_rect(ui, "topics", 0));
    CHECK(!s->topics[0] && s->topics[3]);
}

static void segments(Vivid *ui, State *s) {
    click_rect(ui, option_rect(ui, "view", 3));
    CHECK(s->view == 3 && !strcmp(s->text, "Four"));
    CHECK(vivid_changed(ui));
    settle(ui);
    CHECK(still(ui));
    vivid_focus_key(ui, option("view", 3));
    press(ui, VV_RIGHT);
    CHECK(s->view == 0);
    press(ui, VV_RIGHT);
    CHECK(s->view == 2);
    press(ui, VV_HOME);
    CHECK(s->view == 0);
}

static void sliders(Vivid *ui, State *s) {
    const VividRect r = rect_of(ui, "volume");
    const float y = r.y + 10, thumb = 16, span = r.w - thumb;
    point(ui, r.x + thumb / 2 + span / 2, y, 1);
    CHECK(s->volume == 50);
    point(ui, r.x + thumb / 2 + span * 0.8f, y, 1);
    CHECK(s->volume == 80);
    point(ui, r.x + 5000, y + 300, 1);
    CHECK(s->volume == 100);
    point(ui, r.x + 5000, y + 300, 0);
    const unsigned sent = s->sent;
    point(ui, r.x + r.w - 3, y, 1);
    point(ui, r.x + r.w - 3, y, 0);
    CHECK(s->sent == sent);
    CHECK(vivid_key_focused(ui, vivid_key("volume")));
    press(ui, VV_LEFT);
    CHECK(s->volume == 99);
    press(ui, VV_PAGE_DOWN);
    CHECK(s->volume == 89);
    press(ui, VV_HOME);
    CHECK(s->volume == 0);
    press(ui, VV_DOWN);
    CHECK(s->volume == 0);
    press(ui, VV_UP);
    CHECK(s->volume == 1 && s->last.value == 1);
    press(ui, VV_END);
    CHECK(s->volume == 100);
}

static void ranges(Vivid *ui, State *s) {
    const VividKey low = vivid_subkey(vivid_key("price"), "low"),
        high = vivid_subkey(vivid_key("price"), "high");
    const VividRect r = rect_of(ui, "price");
    const float y = r.y + 10, left = r.x + 8, span = r.w - 16;
    point(ui, left + span * 0.25f, y, 1);
    point(ui, left + span * 0.1f, y, 1);
    CHECK(s->price[0] == 10 && s->price[1] == 75 && s->last.value == 10 && s->last.value_x == 75);
    point(ui, left + span * 0.9f, y, 1);
    CHECK(s->price[0] == 65 && s->price[1] == 75);
    point(ui, left + span * 0.2f, y, 1);
    point(ui, left + span * 0.2f, y, 0);
    CHECK(s->price[0] == 20 && vivid_key_focused(ui, low));
    point(ui, left + span * 0.5f, y, 1);
    point(ui, left + span * 0.6f, y, 1);
    CHECK(s->price[0] == 30 && s->price[1] == 85);
    point(ui, left + span * 3, y, 1);
    CHECK(s->price[0] == 45 && s->price[1] == 100);
    point(ui, left + span * 0.4f, y, 1);
    CHECK(s->price[0] == 10 && s->price[1] == 65);
    point(ui, left + span * 0.4f, y, 0);
    click(ui, left + span * 0.6f, y);
    CHECK(s->price[0] == 10 && s->price[1] == 60 && vivid_key_focused(ui, high));
    press(ui, VV_LEFT);
    CHECK(s->price[1] == 55);
    press(ui, VV_SPACE);
    CHECK(vivid_key_focused(ui, low));
    press(ui, VV_RIGHT);
    CHECK(s->price[0] == 15);
    press(ui, VV_END);
    CHECK(s->price[0] == 45 && s->price[1] == 55);
    press(ui, VV_HOME);
    CHECK(s->price[0] == 0);
}

static void stars(Vivid *ui, State *s) {
    const VividRect r = rect_of(ui, "stars"), h = rect_of(ui, "halves");
    NEAR(r.w, 5 * 24 - 2);
    point(ui, r.x + 24 * 2 + 5, r.y + 5, 0);
    CHECK(s->stars == 0);
    click(ui, r.x + 24 * 2 + 5, r.y + 5);
    CHECK(s->stars == 3);
    click(ui, r.x + 24 * 2 + 5, r.y + 5);
    CHECK(s->stars == 0);
    point(ui, r.x + 5, r.y + 5, 1);
    point(ui, r.x + 5, r.y + 90, 1);
    point(ui, r.x + 5, r.y + 90, 0);
    CHECK(s->stars == 0);
    vivid_focus(ui, "stars");
    press(ui, VV_RIGHT);
    CHECK(s->stars == 1);
    press(ui, VV_END);
    CHECK(s->stars == 5);
    vivid_text(ui, "2");
    frame(ui);
    CHECK(s->stars == 2);
    press(ui, VV_BACKSPACE);
    CHECK(s->stars == 0);
    click(ui, h.x + 24 + 4, h.y + 5);
    CHECK(s->halves == 1.5f);
    click(ui, h.x + 24 + 18, h.y + 5);
    CHECK(s->halves == 2);
    vivid_focus(ui, "halves");
    press(ui, VV_LEFT);
    CHECK(s->halves == 1.5f);
    press(ui, VV_HOME);
    CHECK(s->halves == 0.5f);
    press(ui, VV_LEFT);
    press(ui, VV_BACKSPACE);
    CHECK(s->halves == 0.5f);
    const unsigned sent = s->sent;
    click_rect(ui, rect_of(ui, "fixed"));
    CHECK(s->sent == sent);
}

static void disabled(Vivid *ui, State *s) {
    s->disabled = true;
    settle(ui);
    const unsigned sent = s->sent;
    click_rect(ui, rect_of(ui, "on"));
    click_rect(ui, option_rect(ui, "picks", 2));
    click_rect(ui, option_rect(ui, "plan", 2));
    click_rect(ui, option_rect(ui, "view", 2));
    click_rect(ui, rect_of(ui, "volume"));
    click_rect(ui, rect_of(ui, "stars"));
    CHECK(s->sent == sent);
    CHECK(!vivid_focus(ui, "volume"));
    point(ui, 0, 0, 0);
    settle(ui);
    CHECK(still(ui));
}

static void tree(Vivid *ui) {
    char *text = tree_text(ui);
    CHECK(strstr(text, "\"Price minimum\"") && strstr(text, "\"Price maximum\""));
    CHECK(strstr(text, "\"Three\"") && strstr(text, "checkbox") && strstr(text, "radio"));
    free(text);
}

int main(void) {
    State s = {.volume = 20, .price = {25, 75}, .plan = 0, .sort = VV_NO_OPTION};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    figures();
    tracks();
    frame(ui);
    boxes(ui, &s);
    groups(ui, &s);
    segments(ui, &s);
    sliders(ui, &s);
    ranges(ui, &s);
    stars(ui, &s);
    tree(ui);
    disabled(ui, &s);
    vivid_destroy(ui);
    return REPORT("Choice");
}
