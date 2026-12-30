#include "../page.h"

#include <string.h>

enum { TERMS = 1, UPDATES, ALL, TOPPINGS, PLAN, SHIP, LIVE, TOPIC, SORT, VIEW, SPAN, ICONS, VOLUME, HEAT,
    QUALITY, PRICE, HOURS, STARS, HALVES };

static struct {
    bool terms, updates, toppings[5], topics[5], live;
    int64_t plan, ship, sort, view, span, icon;
    double volume, heat, quality, price[2], hours[2];
    float stars, halves;
} form = {
    .terms = true, .toppings = {true, false, true}, .topics = {false, true, true}, .live = true, .plan = 1,
    .sort = 0, .view = 1, .span = 2, .volume = 64, .heat = 21.5, .quality = 75, .price = {120, 480},
    .hours = {9, 17}, .stars = 4, .halves = 3.5f,
};

static const VividOption toppings[] = {
    {.label = "Olives"}, {.label = "Mushrooms"}, {.label = "Basil"}, {.label = "Anchovies", .disabled = true},
    {.label = "Extra cheese", .detail = "Adds $1.50"},
};
static const VividOption plans[] = {
    {.label = "Personal", .detail = "One vault on two devices"}, {.label = "Team",
    .detail = "Shared vaults for up to ten people"},
    {.label = "Business", .detail = "Single sign-on and audit logs"},
};
static const VividOption ships[] = {{.label = "Standard"}, {.label = "Express"},
    {.label = "Pickup", .disabled = true}};
static const VividOption topics[] = {{.label = "Design"}, {.label = "Engineering"}, {.label = "Research"},
    {.label = "Support"}, {.label = "Legal", .disabled = true}};
static const VividOption sorts[] = {{.label = "Newest"}, {.label = "Oldest"}, {.label = "Most used"}};
static const VividOption views[] = {{.label = "Preview"}, {.label = "Code"}, {.label = "Export settings"}};
static const VividOption spans[] = {{.label = "Day"}, {.label = "Week"},
    {.label = "Month"}, {.label = "Year"}};
static const VividOption icons[] = {{.label = "List", .icon = "list"}, {.label = "Grid",
    .icon = "layout-grid"}, {.label = "Map", .icon = "map", .disabled = true}};
static const VividSliderMark quality[] = {{0, "Low"}, {25, NULL}, {50, "Medium"}, {75, NULL}, {100, "High"}};
static const VividSliderMark hours[] = {{0, "12 AM"}, {6, "6 AM"}, {12, "Noon"}, {18, "6 PM"}, {24, "12 AM"}};

static void boxes(Vivid *ui, VividId parent) {
    const bool some = form.toppings[0] || form.toppings[1] || form.toppings[2] || form.toppings[4];
    const bool all = form.toppings[0] && form.toppings[1] && form.toppings[2] && form.toppings[4];
    Section("Checkbox") Column(.gap = 12) {
        Checkbox("Accept the terms", .checked = form.terms, .action = TERMS);
        Checkbox("Product updates", .note = "About once a month. You can stop at any time.",
            .checked = form.updates, .action = UPDATES);
        Checkbox("All toppings", .checked = all, .indeterminate = some && !all, .action = ALL);
        Examples() {
            Checkbox("Off and disabled", .disabled = true);
            Checkbox("On and disabled", .checked = true, .disabled = true);
            for (VividScale s = VV_XS; s <= VV_XL; ++s)
                Checkbox(NULL, .id = vivid_indexkey(11, s), .checked = true, .size = s, .color = VV_GRAPE,
                    .tooltip = "Size", .action = 99);
        }
    }
    Section("CheckboxGroup") Row(.row_gap = 16, .column_gap = 48, .align = VV_START, .wrap = true) {
        CheckboxGroup("Toppings", .options = toppings, .count = 5, .checked = form.toppings,
            .action = TOPPINGS, .note = "Choose as many as you like.", .width = 220);
        CheckboxGroup("Toppings in a row", .options = toppings, .count = 4, .checked = form.toppings,
            .action = TOPPINGS, .across = true, .error = "One topping is out of stock.", .width = 400);
    }
    Section("Radio") Examples() {
        Radio("On", .checked = true);
        Radio("Off", .action = 99);
        Radio("Disabled", .disabled = true);
        for (VividScale s = VV_XS; s <= VV_XL; ++s)
            Radio(NULL, .alt = "Teal", .id = vivid_indexkey(12, s), .checked = true,
                .size = s, .color = VV_TEAL);
    }
    Section("RadioGroup") Row(.row_gap = 16, .column_gap = 48, .align = VV_START, .wrap = true) {
        RadioGroup("Plan", .options = plans, .count = 3, .selected = form.plan, .action = PLAN,
            .required = true, .width = 280);
        RadioGroup("Delivery", .options = ships, .count = 3, .selected = form.ship, .action = SHIP,
            .across = true, .width = 320);
    }
}

static void pills(Vivid *ui, VividId parent) {
    Section("Chip") Examples() {
        Chip("Live updates", .checked = form.live, .action = LIVE);
        Chip("Disabled", .key = "chipoff", .disabled = true);
        for (VividScale s = VV_XS; s <= VV_XL; ++s)
            Chip("Sized", .id = vivid_indexkey(13, s), .checked = true, .size = s,
                .color = VV_ORANGE, .action = 99);
    }
    Section("ChipGroup") Row(.row_gap = 16, .column_gap = 48, .align = VV_START, .wrap = true) {
        ChipGroup("Sort by", .options = sorts, .count = 3, .selected = form.sort,
            .clearable = true, .action = SORT);
        ChipGroup("Topics", .options = topics, .count = 5, .multiple = true, .checked = form.topics,
            .color = VV_TEAL, .action = TOPIC);
    }
    Section("SegmentedControl") Column(.gap = 12, .align = VV_START) {
        SegmentedControl(views, .count = 3, .selected = form.view, .action = VIEW, .label = "View");
        SegmentedControl(icons, .count = 3, .selected = form.icon, .action = ICONS, .label = "Layout",
            .size = VV_MD, .radius = VV_XL);
        SegmentedControl(spans, .count = 4, .selected = form.span, .action = SPAN, .label = "Span",
            .full = true, .width = 420);
        SegmentedControl(spans, .count = 4, .selected = 1, .label = "Disabled span",
            .disabled = true, .size = VV_XS);
    }
}

static void sliders(Vivid *ui, VividId parent) {
    Section("ValueSlider") Column(.gap = 20, .max_width = 420, .align = VV_STRETCH) {
        ValueSlider("Volume", .value = form.volume, .suffix = "%", .action = VOLUME);
        ValueSlider("Temperature", .value = form.heat, .min = 16, .max = 28, .step = 0.5,
            .suffix = " \u00b0C", .color = VV_ORANGE, .note = "Half a degree at a time.", .action = HEAT);
        ValueSlider("Quality", .value = form.quality, .step = 25, .marks = quality, .mark_count = 5,
            .no_value = true, .action = QUALITY);
        ValueSlider("Disabled", .key = "slideroff", .value = 30, .disabled = true);
    }
    const char *open = vivid_format(ui, "%d:00 to %d:00", (int)form.hours[0], (int)form.hours[1]);
    Section("RangeSlider") Column(.gap = 20, .max_width = 420, .align = VV_STRETCH) {
        RangeSlider("Price", .low = form.price[0], .high = form.price[1], .max = 1000, .step = 10, .gap = 50,
            .prefix = "$", .action = PRICE);
        RangeSlider("Opening hours", .low = form.hours[0], .high = form.hours[1], .max = 24, .marks = hours,
            .mark_count = 5, .display = open, .color = VV_TEAL, .size = VV_LG, .action = HOURS);
        RangeSlider("Disabled range", .low = 20, .high = 60, .disabled = true, .size = VV_XS);
    }
    Section("Rating") Column(.gap = 12, .align = VV_START) {
        Rating("Rate this trip", .value = form.stars, .clearable = true, .action = STARS);
        Rating("Rate the food", .value = form.halves, .fractions = 2, .size = VV_LG,
            .color = VV_RED, .action = HALVES);
        Examples() {
            Rating("Average rating", .value = 3.7f, .readonly = true, .size = VV_SM);
            Label("3.7 from 1,204 reviews", .size = VV_SM);
        }
        Rating("Disabled rating", .value = 2, .disabled = true, .size = VV_XS);
    }
}

static void view(Vivid *ui, VividId parent) {
    boxes(ui, parent);
    pills(ui, parent);
    sliders(ui, parent);
}

static bool update(VividEvent e) {
    const bool on = e.value > 0;
    if (e.kind != VV_CHANGE) return false;
    switch (e.action) {
        case TERMS: form.terms = on; return true;
        case UPDATES: form.updates = on; return true;
        case ALL: for (int i = 0; i < 5; ++i) form.toppings[i] = on && i != 3; return true;
        case TOPPINGS: form.toppings[e.index] = on; return true;
        case PLAN: form.plan = e.index; return true;
        case SHIP: form.ship = e.index; return true;
        case LIVE: form.live = on; return true;
        case TOPIC: form.topics[e.index] = on; return true;
        case SORT: form.sort = e.index; return true;
        case VIEW: form.view = e.index; return true;
        case SPAN: form.span = e.index; return true;
        case ICONS: form.icon = e.index; return true;
        case VOLUME: form.volume = *(const double *)e.data; return true;
        case HEAT: form.heat = *(const double *)e.data; return true;
        case QUALITY: form.quality = *(const double *)e.data; return true;
        case PRICE: memcpy(form.price, e.data, sizeof(form.price)); return true;
        case HOURS: memcpy(form.hours, e.data, sizeof(form.hours)); return true;
        case STARS: form.stars = e.value; return true;
        case HALVES: form.halves = e.value; return true;
        default: return false;
    }
}

const Page page_choice = {"Choices", "square-check", view, update};
