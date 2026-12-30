#ifndef VIVID_KIT_INPUT_H
#define VIVID_KIT_INPUT_H

#include <math.h> /* NAN and INFINITY, for NumberInput. */
#include <vivid/kit/base.h>

/* A label above a control and a note below it. An error replaces the note. */
#define VV_FIELD \
    const char *label, *note, *error; \
    bool required

typedef struct {
    VV_BOX;
    VV_FIELD;
} VividField;
/* Returns the node that takes the control. */
VividId vivid_field(Vivid *ui, VividId parent, VividField p);
#define Field(...) VV_MAKE_TEXT(vivid_field, VividField, label, __VA_ARGS__)

/* Inputs that hold text send VV_CHANGE on each edit, VV_SUBMIT on Enter, and VV_FOCUS with one or
   zero in value. Their size and radius are VV_SM by default. */

typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const char *value;    /* The text to show. NULL leaves the text to the input. */
    VividEditor *editor;  /* Holds the text instead, and must outlive the input. */
    const char *placeholder;
    const char *icon, *trailing; /* Names or short text. See Icon. */
    VividScale size, radius;
    size_t limit;         /* Largest size in bytes. */
    size_t max_length;    /* Most characters. A longer paste is cut. */
    bool readonly, autofocus, mono;
    bool clearable; /* Shows a button that removes the text. */
} VividTextInput;
VividId vivid_textinput(Vivid *ui, VividId parent, VividTextInput p);
#define TextInput(...) VV_MAKE_TEXT(vivid_textinput, VividTextInput, label, __VA_ARGS__)

/* Hides its text, blocks copying it, and has a button that shows it. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const char *value;    /* NULL leaves the text to the input. */
    VividEditor *editor;  /* Holds the text instead, and must outlive the input. Make it with secret set. */
    const char *placeholder, *icon;
    VividScale size, radius;
    size_t limit, max_length; /* In bytes, and in characters. */
    bool readonly, autofocus;
    bool visible; /* Starts with the text on show. */
} VividPasswordInput;
VividId vivid_passwordinput(Vivid *ui, VividId parent, VividPasswordInput p);
#define PasswordInput(...) VV_MAKE_TEXT(vivid_passwordinput, VividPasswordInput, label, __VA_ARGS__)

/* Several lines of text. It scrolls when the text is taller. Command and Enter, or Control and
   Enter outside macOS, sends VV_SUBMIT. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const char *value;    /* NULL leaves the text to the input. */
    VividEditor *editor;  /* Holds the text instead, and must outlive the input. */
    const char *placeholder;
    VividScale size, radius;
    size_t limit, max_length; /* In bytes, and in characters. */
    unsigned rows;        /* Height in lines. 3 by default. */
    bool autosize;        /* Grows from rows to max_rows with the text. */
    unsigned max_rows;    /* No limit by default. */
    bool readonly, autofocus, mono;
    bool submit; /* Enter alone sends VV_SUBMIT too. Shift and Enter starts a line. */
} VividTextArea;
VividId vivid_textarea(Vivid *ui, VividId parent, VividTextArea p);
#define TextArea(...) VV_MAKE_TEXT(vivid_textarea, VividTextArea, label, __VA_ARGS__)

/* Sends VV_CHANGE with the number in value and a double in data. A number outside the limits waits
   until the field loses focus, which moves it inside. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    double value;         /* NAN is an empty field. */
    double min, max;      /* No limits when both are zero. INFINITY leaves one side open. */
    double step;          /* 1 by default. */
    unsigned precision;   /* Most digits after the point. No limit by default. */
    bool padded;          /* Writes zeros up to the precision. */
    bool whole;
    bool optional; /* An empty field sends NAN, instead of going back to the last number. */
    const char *placeholder, *icon;
    VividScale size, radius;
    bool readonly, autofocus;
    bool no_steppers;
} VividNumberInput;
VividId vivid_numberinput(Vivid *ui, VividId parent, VividNumberInput p);
#define NumberInput(...) VV_MAKE_TEXT(vivid_numberinput, VividNumberInput, label, __VA_ARGS__)

/* One box for each character of a code. Sends VV_CHANGE with the characters so far, and
   VV_SUBMIT when the last box fills. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const char *value;    /* NULL leaves the code to the input. */
    unsigned length;      /* 4 by default, and at most 32. */
    bool masked;          /* Shows dots, and blocks copying. */
    bool digits;          /* Takes nothing else. */
    bool autofocus;
    VividScale size, radius;
} VividPinInput;
VividId vivid_pininput(Vivid *ui, VividId parent, VividPinInput p);
#define PinInput(...) VV_MAKE_TEXT(vivid_pininput, VividPinInput, label, __VA_ARGS__)

/* Enter, a separator, or leaving the field adds a tag. Sends VV_CHANGE with the tag in text and its
   position in index. Value is one for a new tag, and zero for one to remove. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const char *const *tags;
    size_t count;
    const char *placeholder;
    const char *separators; /* Characters that end a tag. "," by default, and "" for none. */
    size_t most;          /* Most tags. No limit by default. */
    size_t max_length;    /* Most characters in a tag. */
    bool duplicates;      /* Allows a tag twice. */
    bool autofocus;
    VividScale size, radius;
} VividTagsInput;
VividId vivid_tagsinput(Vivid *ui, VividId parent, VividTagsInput p);
#define TagsInput(...) VV_MAKE_TEXT(vivid_tagsinput, VividTagsInput, label, __VA_ARGS__)

/* A list that opens below its button. Sends VV_CHANGE with the option's position in index and
   its label in text. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const VividOption *options;
    size_t count;
    int64_t selected; /* VV_NO_OPTION shows the placeholder. */
    const char *placeholder, *icon; /* "Pick one" by default. */
    VividScale size, radius;
} VividSelect;
VividId vivid_select(Vivid *ui, VividId parent, VividSelect p);
#define Select(...) VV_MAKE_TEXT(vivid_select, VividSelect, label, __VA_ARGS__)

/* Free text with suggestions. Sends VV_CHANGE on each edit, and VV_SUBMIT with the suggestion's
   position in index, or VV_NO_OPTION for other text. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const VividOption *options;
    size_t count;
    const char *value;    /* NULL leaves the text to the input. */
    VividEditor *editor;  /* Holds the text instead, and must outlive the input. */
    const char *placeholder, *icon; /* "Type…" by default. */
    size_t shown; /* Most suggestions. 8 by default. */
    size_t limit, max_length; /* In bytes, and in characters. */
    bool loose;           /* Enter keeps the typed text until a suggestion is highlighted. */
    bool eager;           /* Suggests before there is any text. */
    bool readonly, autofocus;
    VividScale size, radius;
} VividAutocomplete;
VividId vivid_autocomplete(Vivid *ui, VividId parent, VividAutocomplete p);
#define Autocomplete(...) VV_MAKE_TEXT(vivid_autocomplete, VividAutocomplete, label, __VA_ARGS__)

/* The positions of several options, from first to last. */
typedef struct {
    const int64_t *items;
    size_t count;
} VividChoices;

/* A select with a search field. Sends VV_CHANGE with the option's position in index and its
   label in text. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const VividOption *options;
    size_t count;
    int64_t selected; /* VV_NO_OPTION shows the placeholder. */
    /* Picks several, shown as chips. An event has one or zero in value as its option comes or
       goes, and the new VividChoices in data. */
    bool multiple;
    const int64_t *chosen;
    size_t chosen_count;
    size_t shown; /* Most chips. The others are counted. 100 by default. */
    /* Offers to add text that isn't an option. Sends VV_SUBMIT with it and VV_NO_OPTION. */
    bool create;
    bool clearable; /* A button that selects nothing, which sends VV_NO_OPTION. */
    const char *placeholder, *icon; /* "Search…" by default. */
    const char *empty; /* "No matches" by default. */
    bool autofocus;
    VividScale size, radius;
} VividCombobox;
VividId vivid_combobox(Vivid *ui, VividId parent, VividCombobox p);
#define Combobox(...) VV_MAKE_TEXT(vivid_combobox, VividCombobox, label, __VA_ARGS__)

/* Takes any CSS color as text. The swatch, or Down, opens a picker. Sends VV_CHANGE with the
   color as #rrggbb in text and a VividColor in data. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    VividColor value;
    const VividColor *swatches; /* The theme's palette by default. */
    size_t swatch_count;
    bool alpha; /* Adds an opacity slider, and writes #rrggbbaa. */
    bool no_picker;
    bool readonly, autofocus;
    VividScale size, radius;
} VividColorInput;
VividId vivid_colorinput(Vivid *ui, VividId parent, VividColorInput p);
#define ColorInput(...) VV_MAKE_TEXT(vivid_colorinput, VividColorInput, label, __VA_ARGS__)

/* The picker answers update with VV_FILES and the action, so it needs one. Text has the paths,
   separated by newlines, or is NULL when the user cancels. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const char *files; /* The chosen paths, separated by newlines. */
    const char *const *accept; /* Extensions such as "png", ending with NULL. NULL allows every file. */
    bool multiple;
    bool folders; /* Picks folders. */
    const char *placeholder, *icon; /* "Choose a file" and "paperclip" by default. */
    VividScale size, radius;
} VividFileInput;
VividId vivid_fileinput(Vivid *ui, VividId parent, VividFileInput p);
#define FileInput(...) VV_MAKE_TEXT(vivid_fileinput, VividFileInput, label, __VA_ARGS__)

/* Takes files that are dropped on it, and opens a picker when it is pressed. Sends VV_FILES as
   FileInput does. Drops with other extensions are left out. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label; /* "Drop files here" by default. */
    const char *hint, *icon; /* A second line, and "cloud-upload" by default. */
    const char *const *accept; /* Extensions such as "png", ending with NULL. NULL allows every file. */
    bool single; /* Takes the first file only. */
    bool no_click;
} VividDropzone;
VividId vivid_dropzone(Vivid *ui, VividId parent, VividDropzone p);
#define Dropzone(...) VV_MAKE_TEXT(vivid_dropzone, VividDropzone, label, __VA_ARGS__)

/* Sends VV_CHANGE with one in value for a move to the right and zero for one to the left, and the
   options that are now on the right as VividChoices in data. */
typedef struct {
    VV_BOX; /* Height is that of the lists. 200 by default. */
    VV_SEND;
    const char *label;
    const VividOption *options;
    size_t count;
    const int64_t *chosen; /* The options on the right. */
    size_t chosen_count;
    const char *left, *right; /* Titles. "Available" and "Chosen" by default. */
    bool no_search;
    VividScale size; /* VV_SM by default. */
} VividTransfer;
VividId vivid_transfer(Vivid *ui, VividId parent, VividTransfer p);
#define Transfer(...) VV_MAKE_TEXT(vivid_transfer, VividTransfer, label, __VA_ARGS__)

/* Sends VV_CHANGE with one or zero in value. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *note;
    bool checked;
    VividColor color;
    VividScale size; /* VV_SM by default. */
} VividToggleSwitch;
VividId vivid_toggleswitch(Vivid *ui, VividId parent, VividToggleSwitch p);
#define ToggleSwitch(...) VV_MAKE_TEXT(vivid_toggleswitch, VividToggleSwitch, label, __VA_ARGS__)

#endif
