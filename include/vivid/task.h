#ifndef VIVID_TASK_H
#define VIVID_TASK_H

#include <vivid/types.h>

/* Delivers a VV_MESSAGE with this action and data on the UI thread. Drop runs once after it, or
   when the window closed first. Any thread may call it while ui exists. */
bool vivid_post(Vivid *ui, unsigned action, void *data, void (*drop)(void *data));
/* Wakes the loop and requests a frame. Any thread may call it while ui exists. */
void vivid_wake(Vivid *ui);

/* A sender stays valid after its window closes, so a detached thread can own one. */
typedef struct VividSender VividSender;
VividSender *vivid_sender(Vivid *ui);
bool vivid_send(VividSender *sender, unsigned action, void *data, void (*drop)(void *data));
void vivid_sender_free(VividSender *sender);

/* Runs work on a background thread, then delivers its result as a VV_MESSAGE. A NULL result is
   delivered too. Work must not call Vivid except through a sender. */
typedef void *(*VividWork)(void *input);
bool vivid_spawn(Vivid *ui, VividWork work, void *input, unsigned action,
                 void (*drop)(void *result));

/* Runs work once for a key on a background thread, and again when the input changes. Keeps the
   result while each frame asks for it. NULL means that it failed. */
typedef enum { VV_ASSET_LOADING, VV_ASSET_READY, VV_ASSET_FAILED } VividAssetStage;
typedef struct {
    VividAssetStage stage;
    void *data;    /* The result. Vivid owns it. */
    double waited; /* Seconds since the first frame that asked. */
} VividAsset;
VividAsset vivid_asset(Vivid *ui, VividKey key, VividWork work, const void *input, size_t bytes,
                       void (*drop)(void *result));
/* Forgets a result, so the next frame that asks for it starts again. */
void vivid_asset_drop(Vivid *ui, VividKey key);
/* For work that takes long: false once no frame asks for its result any more. */
bool vivid_asset_wanted(void);

/* Reads what a URL points to, on a background thread. The data comes from malloc, and NULL means
   that it failed. */
typedef void *(*VividFetcher)(const char *url, size_t *bytes, void *context);
/* Pictures with a URL ask this function, and fail without it, so a document can't open connections.
   Several threads may call it at once, for as long as a window is open. */
void vivid_fetcher(Vivid *ui, VividFetcher fetcher, void *context);
/* A fetcher that runs the system's curl. It takes only https and at most 64 MB. The context is the
   text of the User-Agent header, or NULL. */
void *vivid_fetch(const char *url, size_t *bytes, void *context);

/* Sends a VV_TIMER with this action after a delay in seconds. Starting a timer with an action
   that is already waiting replaces it. */
bool vivid_timer(Vivid *ui, unsigned action, double delay, bool repeat);
void vivid_timer_stop(Vivid *ui, unsigned action);

#endif
