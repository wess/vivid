#ifndef VIVID_KIT_CHOICE_H
#define VIVID_KIT_CHOICE_H

#include <vivid/kit/input.h>

/* Sends VV_CHANGE with one or zero in value. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *note;
    bool checked;
    bool indeterminate; /* Shows a dash, such as above a list that is partly selected. */
    VividColor color;
    VividScale size; /* VV_SM by default. */
} VividCheckbox;
VividId vivid_checkbox(Vivid *ui, VividId parent, VividCheckbox p);
#define Checkbox(...) VV_MAKE_TEXT(vivid_checkbox, VividCheckbox, label, __VA_ARGS__)

/* Checkboxes that share a label. Sends VV_CHANGE with the option's position in index, its label
   in text, and one or zero in value. Arrow keys move between the options. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const VividOption *options;
    size_t count;
    const bool *checked;
    VividColor color;
    VividScale size; /* VV_SM by default. */
    bool across;     /* Lays the options out in a row that wraps. */
} VividCheckboxGroup;
VividId vivid_checkboxgroup(Vivid *ui, VividId parent, VividCheckboxGroup p);
#define CheckboxGroup(...) VV_MAKE_TEXT(vivid_checkboxgroup, VividCheckboxGroup, label, __VA_ARGS__)

/* Sends VV_CHANGE with one in value, unless it is checked already. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *note;
    bool checked;
    VividColor color;
    VividScale size; /* VV_SM by default. */
} VividRadio;
VividId vivid_radio(Vivid *ui, VividId parent, VividRadio p);
#define Radio(...) VV_MAKE_TEXT(vivid_radio, VividRadio, label, __VA_ARGS__)

/* Sends VV_CHANGE with the option's position in index and its label in text. Arrow keys change
   the choice. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const VividOption *options;
    size_t count;
    int64_t selected; /* VV_NO_OPTION leaves every option off. */
    VividColor color;
    VividScale size;  /* VV_SM by default. */
    bool across;      /* Lays the options out in a row that wraps. */
} VividRadioGroup;
VividId vivid_radiogroup(Vivid *ui, VividId parent, VividRadioGroup p);
#define RadioGroup(...) VV_MAKE_TEXT(vivid_radiogroup, VividRadioGroup, label, __VA_ARGS__)

/* A pill that is on or off. Sends VV_CHANGE with one or zero in value. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label;
    bool checked;
    VividColor color;
    VividScale size; /* VV_MD by default. */
} VividChip;
VividId vivid_chip(Vivid *ui, VividId parent, VividChip p);
#define Chip(...) VV_MAKE_TEXT(vivid_chip, VividChip, label, __VA_ARGS__)

/* Sends VV_CHANGE with the option's position in index and its label in text. With multiple set,
   value is one or zero. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const VividOption *options;
    size_t count;
    bool multiple;
    int64_t selected;    /* For one choice. VV_NO_OPTION leaves every chip off. */
    const bool *checked; /* For several, one for each option. */
    bool clearable;      /* A press on the only choice sends VV_NO_OPTION. */
    VividColor color;
    VividScale size; /* VV_MD by default. */
} VividChipGroup;
VividId vivid_chipgroup(Vivid *ui, VividId parent, VividChipGroup p);
#define ChipGroup(...) VV_MAKE_TEXT(vivid_chipgroup, VividChipGroup, label, __VA_ARGS__)

/* One choice of a few, side by side. Sends VV_CHANGE with the option's position in index and its
   label in text. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const VividOption *options;
    size_t count;
    int64_t selected;
    const char *label; /* Describes the control to assistive technology. */
    VividScale size, radius; /* VV_SM by default. */
    bool full; /* Fills the parent's width, with segments of equal width. */
} VividSegmentedControl;
VividId vivid_segmentedcontrol(Vivid *ui, VividId parent, VividSegmentedControl p);
#define SegmentedControl(...) VV_MAKE_TEXT(vivid_segmentedcontrol, VividSegmentedControl, options, __VA_ARGS__)

/* A dot on a slider's track, with an optional label below it. */
typedef struct { double value; const char *label; } VividSliderMark;

/* Sends VV_CHANGE with the new value in value. Data points to the same number as a double. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *note;
    double value;
    double min, max; /* 0 to 100 by default. */
    double step;     /* 1 by default. */
    const VividSliderMark *marks;
    size_t mark_count;
    const char *prefix, *suffix; /* Around the value on screen, such as "$" or "%". */
    const char *display; /* Shown in place of the value, such as "9:30 AM". */
    bool no_value;
    VividColor color;
    VividScale size; /* VV_MD by default. */
} VividValueSlider;
VividId vivid_valueslider(Vivid *ui, VividId parent, VividValueSlider p);
#define ValueSlider(...) VV_MAKE_TEXT(vivid_valueslider, VividValueSlider, label, __VA_ARGS__)

/* Sends VV_CHANGE with the low end in value and the high end in value_x. Data points to both as
   doubles. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *note;
    double low, high;
    double min, max; /* 0 to 100 by default. */
    double step;     /* 1 by default. */
    double gap;      /* The smallest distance between the ends. */
    const VividSliderMark *marks;
    size_t mark_count;
    const char *prefix, *suffix; /* Around the values on screen, such as "$" or "%". */
    const char *display; /* Shown in place of the values, such as "9 AM to 5 PM". */
    bool no_value;
    VividColor color;
    VividScale size; /* VV_MD by default. */
} VividRangeSlider;
VividId vivid_rangeslider(Vivid *ui, VividId parent, VividRangeSlider p);
#define RangeSlider(...) VV_MAKE_TEXT(vivid_rangeslider, VividRangeSlider, label, __VA_ARGS__)

/* Stars. Sends VV_CHANGE with the new rating in value. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label; /* Describes the rating to assistive technology. */
    float value;       /* Shown exactly, so an average can fill part of a star. */
    unsigned count;    /* 5 by default, and at most 20. */
    unsigned fractions; /* Choices for each star: 1 by default, 2 for halves. */
    bool readonly;
    bool clearable;    /* A press on the current rating sends zero. */
    VividColor color;  /* VV_YELLOW by default. */
    VividScale size;   /* VV_MD by default. */
} VividRating;
VividId vivid_rating(Vivid *ui, VividId parent, VividRating p);
#define Rating(...) VV_MAKE_TEXT(vivid_rating, VividRating, label, __VA_ARGS__)

#endif
