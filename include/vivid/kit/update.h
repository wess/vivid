#ifndef VIVID_KIT_UPDATE_H
#define VIVID_KIT_UPDATE_H

#include <vivid/kit/base.h>
#include <vivid/update.h>

/* Sends VV_DISMISS when the user puts it off, and passes the action on to vivid_update_install. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VividUpdater *updater;
    bool own;        /* The application installs. The button sends VV_SUBMIT, and then
                        vivid_update_present shows how far it is. */
} VividUpdatePrompt;
VividId vivid_updateprompt(Vivid *ui, VividId parent, VividUpdatePrompt p);
#define UpdatePrompt(...) VV_MAKE_TEXT(vivid_updateprompt, VividUpdatePrompt, updater, __VA_ARGS__)

/* Answers a check that found nothing to install, or failed. It sends VV_DISMISS. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VividUpdater *updater;
} VividUpdateNotice;
VividId vivid_updatenotice(Vivid *ui, VividId parent, VividUpdateNotice p);
#define UpdateNotice(...) VV_MAKE_TEXT(vivid_updatenotice, VividUpdateNotice, updater, __VA_ARGS__)

/* Shows whichever of the two fits in a window of its own, or raises that window. Call it from
   update when a VV_MESSAGE arrives and vivid_update_wanted is true. */
bool vivid_update_show(Vivid *ui, VividUpdater *updater);
/* A version is ready, or the user asked and the answer is there. */
bool vivid_update_wanted(VividUpdater *updater);

#endif
