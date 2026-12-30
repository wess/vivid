#include "../page.h"

#include <string.h>

#define Fields() Row(.gap = 16, .align = VV_START, .wrap = true)

enum { NAME = 1, SEARCH, SECRET, NOTES, GUESTS, PRICE, CODE, TAGS, FRUIT, CITY, ZONE, TEAM, BRAND, GLASS,
    PHOTO, FILES, DROP, ACCESS, ON };
enum { ZONES = 10000, MOST = 32 };

static struct {
    char name[64], search[64], notes[1024], city[64], photo[1024], files[2048],
        tags[MOST][32], zones[ZONES][20];
    const char *shown[MOST];
    VividOption options[ZONES];
    size_t tag_count, team_count, access_count;
    double guests, price;
    int64_t fruit, zone, team[MOST], access[MOST];
    VividColor brand, glass;
    bool on, ready;
} form = {
    .name = "Ada Lovelace", .fruit = VV_NO_OPTION, .on = true, .guests = 2, .price = 24.5, .zone = 4200,
    .notes = "Two rooms on the same floor, please.\nWe arrive late on Friday.",
    .tags = {"design", "travel"}, .tag_count = 2, .team = {0, 3}, .team_count = 2,
    .access = {1, 4}, .access_count = 2,
    .brand = {0.13f, 0.55f, 0.9f, 1}, .glass = {0.07f, 0.72f, 0.53f, 0.6f},
};

static const VividOption fruits[] = {
    {"Apple", .group = "Common"}, {"Banana", .group = "Common"}, {"Cherry", .detail = "In season",
    .group = "Common"}, {"Dragon fruit", .group = "Tropical"}, {"Mango", .group = "Tropical",
    .disabled = true}, {"Papaya", .group = "Tropical"},
};
static const VividOption cities[] = {
    {"Amsterdam"}, {"Athens"}, {"Barcelona"}, {"Berlin"}, {"Bern"}, {"Copenhagen"}, {"Dublin"}, {"Edinburgh"},
    {"Helsinki"}, {"Lisbon"}, {"London"}, {"Madrid"}, {"Oslo"}, {"Paris"}, {"Prague"}, {"Rome"},
    {"Stockholm"}, {"Vienna"}, {"Warsaw"}, {"Zürich"},
};
static const VividOption people[] = {
    {"Grace Hopper", .detail = "Compilers"}, {"Alan Turing", .detail = "Research"}, {"Katherine Johnson",
    .detail = "Navigation"}, {"Dennis Ritchie", .detail = "Systems"}, {"Barbara Liskov",
    .detail = "Languages"}, {"Edsger Dijkstra", .detail = "On leave", .disabled = true},
};
static const VividOption rights[] = {
    {"Read files"}, {"Write files"}, {"Delete files"}, {"Invite members"}, {"Manage billing"},
    {"View reports"}, {"Close the account", .disabled = true},
};
static const VividColor inks[] = {
    {0.90f, 0.29f, 0.24f, 1}, {0.95f, 0.61f, 0.07f, 1}, {0.18f, 0.80f, 0.44f, 1}, {0.20f, 0.60f, 0.86f, 1},
    {0.61f, 0.35f, 0.71f, 1}, {0.07f, 0.72f, 0.53f, 0.6f},
};
static const char *const pictures[] = {"png", "jpg", "jpeg", "webp", NULL};

static void prepare(void) {
    if (form.ready) return;
    form.ready = true;
    for (int i = 0; i < ZONES; ++i) {
        snprintf(form.zones[i], sizeof(form.zones[i]), "Sensor %05d", i + 1);
        form.options[i].label = form.zones[i];
    }
}

static void texts(Vivid *ui, VividId parent) {
    Section("TextInput") Fields() {
        TextInput("Name", .value = form.name, .action = NAME, .note = "As it appears on your passport.",
            .required = true, .width = 300);
        TextInput("Search", .value = form.search, .action = SEARCH, .icon = "search", .clearable = true,
            .placeholder = "Search memories", .width = 300);
        TextInput("Email", .value = "not an address", .error = "Enter a valid email address.", .width = 300);
        TextInput("Disabled", .key = "textoff", .value = "Can't change", .disabled = true, .width = 300);
    }
    Section("PasswordInput") Fields() {
        PasswordInput("Password", .action = SECRET, .placeholder = "At least 12 characters", .width = 300);
        PasswordInput("Access key", .value = "sk-1f0c-77a2-9be4", .icon = "key",
            .readonly = true, .width = 300);
    }
    Section("TextArea") Fields() {
        TextArea("Notes", .value = form.notes, .action = NOTES, .autosize = true, .rows = 3, .max_rows = 8,
            .note = "Grows up to eight lines.", .width = 300);
        TextArea("Feedback", .placeholder = "What could be better?", .max_length = 280,
            .rows = 4, .width = 300);
    }
}

static void values(Vivid *ui, VividId parent) {
    Section("NumberInput") Fields() {
        NumberInput("Guests", .value = form.guests, .min = 1, .max = 12, .whole = true,
            .action = GUESTS, .width = 140);
        NumberInput("Price", .value = form.price, .min = 0, .max = INFINITY, .step = 0.5, .precision = 2,
            .padded = true, .icon = "dollar-sign", .action = PRICE, .width = 160);
        NumberInput("Weight", .value = NAN, .optional = true, .placeholder = "Optional",
            .no_steppers = true, .width = 140);
        NumberInput("Disabled", .key = "numberoff", .value = 3, .disabled = true, .width = 140);
    }
    Section("PinInput") Fields() {
        PinInput("Code from your phone", .length = 6, .digits = true, .action = CODE);
        PinInput("PIN", .masked = true, .value = "12");
        PinInput("Expired", .value = "9041", .error = "This code no longer works.");
    }
    Section("ColorInput") Fields() {
        ColorInput("Brand color", .value = form.brand, .action = BRAND, .width = 220);
        ColorInput("Overlay", .value = form.glass, .action = GLASS, .alpha = true, .swatches = inks,
            .swatch_count = 6, .width = 220);
        ColorInput("Disabled", .key = "coloroff", .value = VV_COLOR(0xfab005),
            .disabled = true, .width = 220);
    }
}

static void picks(Vivid *ui, VividId parent) {
    Section("Select") Fields() {
        Select("Fruit", .options = fruits, .count = 6, .selected = form.fruit, .action = FRUIT, .width = 300);
        Select("Out of 10,000", .options = form.options, .count = ZONES, .selected = form.zone,
            .action = ZONE, .width = 300);
    }
    Section("Autocomplete") Fields() {
        Autocomplete("City", .value = form.city, .options = cities, .count = 20, .action = CITY,
            .icon = "map-pin", .width = 300);
        Autocomplete("Any airport", .options = cities, .count = 20, .loose = true, .eager = true,
            .placeholder = "Where to?", .width = 300);
    }
    Section("Combobox") Fields() {
        Combobox("Sensor", .options = form.options, .count = ZONES, .selected = form.zone, .action = ZONE,
            .clearable = true, .width = 300);
        Combobox("Reviewers", .options = people, .count = 6, .multiple = true, .chosen = form.team,
            .chosen_count = form.team_count, .action = TEAM, .create = true,
            .placeholder = "Add someone", .width = 300);
    }
    Section("TagsInput") Fields() {
        TagsInput("Topics", .tags = form.shown, .count = form.tag_count, .most = MOST, .action = TAGS,
            .placeholder = "Add a topic", .note = "Press Enter or a comma after each one.", .width = 300);
        TagsInput("Disabled", .key = "tagsoff", .tags = form.shown, .count = form.tag_count,
            .disabled = true, .width = 300);
    }
    Section("Transfer") Transfer(NULL, .key = "access", .options = rights, .count = 7, .chosen = form.access,
        .chosen_count = form.access_count, .left = "Everything", .right = "Editors can", .action = ACCESS,
        .max_width = 612, .height = 240);
}

static void files(Vivid *ui, VividId parent) {
    Section("FileInput") Fields() {
        FileInput("Photo", .files = form.photo, .accept = pictures, .action = PHOTO, .width = 300);
        FileInput("Attachments", .files = "/tmp/contract.pdf\n/tmp/scan.png\n/tmp/notes.txt",
            .multiple = true, .width = 300);
    }
    Section("Dropzone") Fields() {
        Dropzone("Drop pictures here",
            .hint = *form.files ? form.files : "PNG, JPG or WebP. Click to browse.", .accept = pictures,
            .action = DROP, .width = 300);
        Dropzone("Uploads are closed", .hint = "They open again on Monday.", .icon = "lock",
            .disabled = true, .width = 300);
    }
    Section("ToggleSwitch") Examples() {
        ToggleSwitch("Notifications", .checked = form.on, .action = ON);
        ToggleSwitch("Off", .action = 99);
        ToggleSwitch("Disabled", .checked = true, .disabled = true, .key = "toggleoff");
        for (VividScale s = VV_XS; s <= VV_XL; ++s)
            ToggleSwitch(NULL, .alt = "Teal", .id = vivid_indexkey(7, s), .checked = true, .size = s,
                .color = VV_TEAL, .action = 99);
    }
}

static void view(Vivid *ui, VividId parent) {
    prepare();
    for (size_t i = 0; i < form.tag_count; ++i) form.shown[i] = form.tags[i];
    texts(ui, parent);
    values(ui, parent);
    picks(ui, parent);
    files(ui, parent);
    Section("Field") Fields() Field("How was your stay?",
        .note = "A label, a note and errors for a control of your own.", .width = 300)
        Rating("How was your stay?", .value = 4);
}

static void keep(char *to, size_t size, const char *text) { snprintf(to, size, "%s", text ? text : ""); }

static void retag(VividEvent e) {
    if (e.kind != VV_CHANGE) return;
    if (e.value > 0) {
        if (form.tag_count < MOST) keep(form.tags[form.tag_count++], sizeof(*form.tags), e.text);
    } else if (e.index >= 0 && (size_t)e.index < form.tag_count) {
        memmove(form.tags + e.index, form.tags + e.index + 1,
            (--form.tag_count - (size_t)e.index) * sizeof(*form.tags));
    }
}

static size_t copy(int64_t to[MOST], const VividChoices *from) {
    const size_t count = from->count < MOST ? from->count : MOST;
    if (count) memcpy(to, from->items, count * sizeof(*to));
    return count;
}

static bool update(VividEvent e) {
    const bool change = e.kind == VV_CHANGE;
    switch (e.action) {
        case NAME: if (change) keep(form.name, sizeof(form.name), e.text); return true;
        case SEARCH: if (change) keep(form.search, sizeof(form.search), e.text); return true;
        case NOTES: if (change) keep(form.notes, sizeof(form.notes), e.text); return true;
        case CITY: if (change) keep(form.city, sizeof(form.city), e.text); return true;
        case GUESTS: if (change) form.guests = *(const double *)e.data; return true;
        case PRICE: if (change) form.price = *(const double *)e.data; return true;
        case BRAND: if (change) form.brand = *(const VividColor *)e.data; return true;
        case GLASS: if (change) form.glass = *(const VividColor *)e.data; return true;
        case FRUIT: if (change) form.fruit = e.index; return true;
        case ZONE: if (change) form.zone = e.index; return true;
        case TAGS: retag(e); return true;
        case TEAM: if (change) form.team_count = copy(form.team, e.data); return true;
        case ACCESS: if (change) form.access_count = copy(form.access, e.data); return true;
        case PHOTO: if (e.kind == VV_FILES && e.text) keep(form.photo, sizeof(form.photo), e.text);
        return true;
        case DROP: if (e.kind == VV_FILES && e.text) keep(form.files, sizeof(form.files), e.text);
        return true;
        case ON: form.on = e.value > 0; return true;
        default: return false;
    }
}

const Page page_inputs = {"Inputs", "text-cursor-input", view, update};
