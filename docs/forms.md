# Forms

A `VividForm` holds the values of a form, the rules for them and what is wrong. It comes with the kit's inputs, and also works with inputs of your own.

## Build a form

Keep the form in your state. Give each input the name of its field as its key, and pass every event to `vivid_form_event`.

```c
#include <vivid/kit.h>

enum { TYPED = 1, SAVE };
typedef struct { VividForm *form; bool saved; } State;

static const VividRule email[] = {{.kind = VV_RULE_REQUIRED}, {.kind = VV_RULE_EMAIL}};
static const VividRule seats[] = {{.kind = VV_RULE_MIN, .limit = 1}, {.kind = VV_RULE_MAX, .limit = 20}};
static const VividFormField fields[] = {
    {.name = "email", .rules = email, .count = 2},
    {.name = "seats", .value = "1", .rules = seats, .count = 2},
};

static void view(Vivid *ui, const void *data) {
    const State *state = data;
    const VividForm *form = state->form;
    Column(.width = VV_FILL, .height = VV_FILL, .padding = 24, .gap = 14, .fill = vivid_theme(ui)->body) {
        TextInput("Email", .key = "email", .action = TYPED, .required = true,
                  .value = vivid_form_value(form, "email"), .error = vivid_form_error(form, "email"));
        TextInput("Seats", .key = "seats", .action = TYPED, .note = "Between 1 and 20",
                  .value = vivid_form_value(form, "seats"), .error = vivid_form_error(form, "seats"));
        PushButton("Save", .action = SAVE, .disabled = !vivid_form_dirty(form, NULL));
        if (state->saved) Alert("Saved", .color = VV_SUCCESS);
    }
}

static bool update(void *data, VividEvent event) {
    State *state = data;
    if (vivid_form_event(state->form, event)) return true;
    if (event.action == SAVE || event.kind == VV_SUBMIT) {
        state->saved = vivid_form_submit(state->form);
        return true;
    }
    return false;
}

int main(int argc, char **argv) {
    State state = {.form = vivid_form(fields, 2)};
    const VividApp app = {.title = "Seats", .width = 480, .height = 360, .view = view, .update = update};
    const int result = vivid_run(&app, &state, argc, argv);
    vivid_form_free(state.form);
    return result;
}
```

The inputs need an action, because `vivid_form_event` reads events that reach your update. The form copies names and values. Rules, their options and their messages must outlive it.

## Know when errors show

| Moment | What the form does |
| --- | --- |
| A field changes | Takes the value. It checks the field only if it shows an error already. |
| A field loses focus | Checks it. A field that was never filled in stays quiet. |
| `vivid_form_submit` | Checks every field, and returns true when all of them pass. |

So a person isn't told about a mistake while typing, and sees it disappear as soon as it is fixed. When a field changes, a field that must equal it is checked again too, if it shows an error.

A server can reject a value that your rules accept. `vivid_form_fail(form, "email", "This address is taken")` shows that message until the field changes.

## Choose rules

A field shows the message of its first rule that fails. Every rule except `VV_RULE_REQUIRED`, `VV_RULE_SAME` and `VV_RULE_CUSTOM` accepts an empty value, so an optional field only needs the rules for its content.

| Rule | Passes when the value | Message |
| --- | --- | --- |
| `VV_RULE_REQUIRED` | Has more than spaces | Fill in this field |
| `VV_RULE_MIN_LENGTH` | Has at least `limit` characters | Use at least 8 characters |
| `VV_RULE_MAX_LENGTH` | Has at most `limit` characters | Use at most 80 characters |
| `VV_RULE_EMAIL` | Looks like an address | Enter an email address, such as name@example.com |
| `VV_RULE_NUMBER` | Is a number with a point for decimals | Enter a number |
| `VV_RULE_MIN`, `VV_RULE_MAX` | Is a number of at least or at most `limit` | Enter a number of at least 1 |
| `VV_RULE_ONE_OF` | Is one of `options` | Choose one of the options |
| `VV_RULE_SAME` | Equals the field named by `other` | These don't match |
| `VV_RULE_CUSTOM` | Makes `valid` or `check` return true | This isn't valid |

The messages are English. Set `.message` to replace one. A custom rule can read other fields:

```c
static bool later(const char *value, const VividForm *form, void *context) {
    (void)context;
    return strcmp(value, vivid_form_value(form, "start")) > 0; /* Dates such as 2026-05-01. */
}

static const VividRule end[] = {
    {.kind = VV_RULE_REQUIRED},
    {.kind = VV_RULE_CUSTOM, .valid = later, .message = "The end must come after the start"},
};
```

For a message that depends on the value, use `.check` in place of `.valid`. It writes into the buffer that it gets:

```c
static bool even(const char *value, const VividForm *form, void *context, char *message, size_t room) {
    (void)form; (void)context;
    const long n = strtol(value, NULL, 10);
    if (n % 2 == 0) return true;
    snprintf(message, room, "%ld is odd. Try %ld", n, n + 1);
    return false;
}
```

These rules help a person fill in a form. A server still has to check what it receives.

## Pick the inputs

Every input of the kit has `.label`, `.note`, `.error` and `.required`. An error replaces the note and colors the border. `.required` only adds a mark, so give the field the rule too. `Field` puts the same label and messages around a control of your own.

A form stores text. `vivid_form_event` takes a `VV_CHANGE` that has text, so it works with `TextInput`, `PasswordInput`, `TextArea`, `NumberInput`, `PinInput`, `Autocomplete`, `ColorInput`, and with `Select` and `Combobox`, which send the label of the choice. A checkbox or a switch sends no text. Set its field yourself:

```c
if (event.kind == VV_CHANGE && event.key == vivid_key("terms"))
    vivid_form_set(state->form, "terms", event.value > 0 ? "yes" : "");
```

Pass `.value` to keep the text in your state or in the form. Without a value, the input keeps its own text for as long as it is shown. [Components](components.md#inputs) lists every input with its events.

## Read the result

`vivid_form_value` returns the current text of a field. `vivid_form_valid` tests every rule without showing errors, `vivid_form_dirty` tells whether something changed, and `vivid_form_reset` returns to the first values.

A form keeps its values in ordinary memory, and erases them when they change and when you free it. [Security](security.md#handle-secrets) has more about passwords.
