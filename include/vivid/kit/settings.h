#ifndef VIVID_KIT_SETTINGS_H
#define VIVID_KIT_SETTINGS_H

#include <vivid/kit/base.h>

/* Settings in pages, with a sidebar to choose one. The block is the page, which scrolls. Sends
   VV_CHANGE with the new page in index and its label in text. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const VividOption *pages; /* Their label and icon. A group is a heading above its first page. */
    size_t count;
    int64_t page;
    unsigned search;     /* An action that shows a search field and receives its events, as from a
                            TextInput. Vivid only sends them. See vivid_settings_match. */
    const char *query;   /* The text to search for. NULL leaves it to the field. */
    float sidebar;       /* The sidebar's width. 190 points by default. */
    bool plain;          /* The sidebar has the color of the page. */
    const char *label;
} VividSettingsView;
VividId vivid_settingsview(Vivid *ui, VividId parent, VividSettingsView p);
#define SettingsView(...) VV_MAKE(vivid_settingsview, VividSettingsView, __VA_ARGS__)

/* A row below the page that stays in place, for buttons. Put it anywhere in a SettingsView. */
typedef struct {
    VV_BOX;
    VividScale gap; /* VV_SM by default. */
    VividAlign justify;
} VividSettingsFooter;
VividId vivid_settingsfooter(Vivid *ui, VividId parent, VividSettingsFooter p);
#define SettingsFooter(...) VV_MAKE(vivid_settingsfooter, VividSettingsFooter, __VA_ARGS__)

/* A titled group of rows. */
typedef struct {
    VV_BOX;
    const char *title, *note;
    bool no_rule; /* Leaves out the line below the title. */
} VividSettingsSection;
VividId vivid_settingssection(Vivid *ui, VividId parent, VividSettingsSection p);
#define SettingsSection(...) VV_MAKE_TEXT(vivid_settingssection, VividSettingsSection, title, __VA_ARGS__)

/* The block is the control. A changed setting shows a button that sends VV_PRESS to reset it, or a
   dot when there is no action. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label, *note;
    bool modified;
    bool no_divider;
} VividSettingsRow;
VividId vivid_settingsrow(Vivid *ui, VividId parent, VividSettingsRow p);
#define SettingsRow(...) VV_MAKE_TEXT(vivid_settingsrow, VividSettingsRow, label, __VA_ARGS__)

/* Whether text has every word of a query, in any order and case. An empty query matches. */
bool vivid_settings_match(const char *query, const char *text);

/* Applies the choice, then sends VV_CHANGE with it in text, as vivid_themes_choice returns it. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VividThemes *themes;
    const char *label;   /* For assistive technology. "Theme" by default. */
    bool grid;           /* Cards that wrap instead of rows. */
    bool no_system;      /* Leaves out the choice that follows the system. */
} VividThemePicker;
VividId vivid_themepicker(Vivid *ui, VividId parent, VividThemePicker p);
#define ThemePicker(...) VV_MAKE(vivid_themepicker, VividThemePicker, __VA_ARGS__)

#endif
