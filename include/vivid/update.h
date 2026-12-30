#ifndef VIVID_UPDATE_H
#define VIVID_UPDATE_H

#include <vivid/event.h>

/* An installed .app and an AppImage are updated in place. Any other install opens the page of the
   release. */
typedef struct VividUpdater VividUpdater;

typedef struct {
    const char *app, *version;  /* The name and version of this application, such as 1.4.0. */
    const char *github;         /* "owner/name". Its latest release is used. */
    const char *url;            /* An https address that answers like GitHub does. Replaces github. */
    /* The codesign requirement for an update on macOS, such as anchor apple generic and certificate
       leaf[subject.OU] = "TEAMID". Without one, macOS opens the page. */
    const char *requirement;
    bool checksum; /* Refuses a release that has no SHA-256 for its file. */
    /* 64 hexadecimal digits of an Ed25519 key. Each file then needs a signature in a .sig file next
       to it. A checksum only finds damage. See docs/update.md. */
    const char *public_key;
    bool stay;                  /* Doesn't restart by itself after an install. */
    const char *title;          /* Of the kit's window. "Software update" by default. */
    const char *agent;          /* The User-Agent header. The app's name and -updater by default. A
                                   title or an agent with control characters is refused. */
} VividUpdaterOptions;

typedef enum {
    VV_UPDATE_IDLE,
    VV_UPDATE_CHECKING,
    VV_UPDATE_CURRENT,     /* This is the latest version. */
    VV_UPDATE_PENDING,     /* A new version exists, but not for this system yet. */
    VV_UPDATE_UNREACHABLE, /* The check failed. See error. */
    VV_UPDATE_READY,       /* A new version can be installed or downloaded. */
    VV_UPDATE_DOWNLOADING, VV_UPDATE_VERIFYING, VV_UPDATE_PREPARING, VV_UPDATE_INSTALLING,
    VV_UPDATE_INSTALLED,   /* The next start runs the new version. */
    VV_UPDATE_FAILED       /* The install failed, and the old version is still in place. */
} VividUpdateStage;

typedef struct {
    VividUpdateStage stage;
    bool asked;          /* The last check came from the user, so its answer should show. */
    bool installable;    /* False when only the page can be opened. */
    char version[48];
    char page[512];
    char error[256];
    uint64_t done, total; /* Bytes of the download. Total is zero when it is unknown. */
} VividUpdateStatus;

/* Copies the options. The application frees it after its windows close. That stops a download,
   and waits for an install to finish. */
VividUpdater *vivid_updater(const VividUpdaterOptions *options);
void vivid_updater_free(VividUpdater *update);
const char *vivid_update_app(const VividUpdater *update);
const char *vivid_update_version(const VividUpdater *update);

/* Checks now, and then every so many seconds. Zero selects an hour. Each new version sends one
   message. */
void vivid_update_start(Vivid *ui, VividUpdater *update, unsigned action, double every);
/* Both work in the background and send a VV_MESSAGE after each step. False while another one is
   running, but both take over from a check by the timer. */
bool vivid_update_check(Vivid *ui, VividUpdater *update, unsigned action, bool asked);
bool vivid_update_install(Vivid *ui, VividUpdater *update, unsigned action);
VividUpdateStatus vivid_update_status(VividUpdater *update);
bool vivid_update_busy(VividUpdater *update);
/* Shows a state of your own, for an application with its own installer. Returns false while the
   updater works. Vivid still installs only what its own check found. */
bool vivid_update_present(Vivid *ui, VividUpdater *update, VividUpdateStatus status);
/* Pass on the timer and message events of the action. Restarts after an install, which sends
   VV_QUIT first. */
bool vivid_update_event(VividUpdater *update, VividEvent event);
bool vivid_update_restart(Vivid *ui, VividUpdater *update);

/* Compares versions such as 1.10.2, with or without a v. False when either isn't one. */
bool vivid_newer(const char *latest, const char *current);

#endif
