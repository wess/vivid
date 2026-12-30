#ifndef VIVID_LINUX_BUS_H
#define VIVID_LINUX_BUS_H

#include "host.h"

typedef struct BusLink BusLink;
typedef struct BusMessage BusMessage;
typedef struct BusPending BusPending;
typedef union { void *align; unsigned char bytes[128]; } BusIter;
enum { BUS_STRING = 's', BUS_PATH = 'o', BUS_BOOL = 'b', BUS_UINT = 'u', BUS_BYTE = 'y', BUS_ARRAY = 'a',
       BUS_VARIANT = 'v', BUS_STRUCT = 'r', BUS_ENTRY = 'e' };

typedef struct {
    int (*threads)(void);
    BusLink *(*open)(int, void *);
    void (*exits)(BusLink *, unsigned);
    void (*close)(BusLink *);
    void (*unref)(BusLink *);
    const char *(*name)(BusLink *);
    unsigned (*descriptor)(BusLink *, int *);
    unsigned (*read)(BusLink *, int);
    unsigned (*wait)(BusLink *, int);
    int (*dispatch)(BusLink *);
    void (*flush)(BusLink *);
    unsigned (*filter)(BusLink *, int (*)(BusLink *, BusMessage *, void *), void *, void (*)(void *));
    void (*match)(BusLink *, const char *, void *);
    unsigned (*send)(BusLink *, BusMessage *, uint32_t *);
    unsigned (*later)(BusLink *, BusMessage *, BusPending **, int);
    BusMessage *(*ask)(BusLink *, BusMessage *, int, void *);
    unsigned (*notify)(BusPending *, void (*)(BusPending *, void *), void *, void (*)(void *));
    BusMessage *(*steal)(BusPending *);
    void (*forget)(BusPending *);
    BusMessage *(*call)(const char *, const char *, const char *, const char *);
    void (*drop)(BusMessage *);
    int (*type)(BusMessage *);
    const char *(*path)(BusMessage *);
    unsigned (*signal)(BusMessage *, const char *, const char *);
    unsigned (*first)(BusMessage *, BusIter *);
    int (*kind)(BusIter *);
    void (*get)(BusIter *, void *);
    void (*enter)(BusIter *, BusIter *);
    unsigned (*next)(BusIter *);
    void (*append)(BusMessage *, BusIter *);
    unsigned (*basic)(BusIter *, int, const void *);
    unsigned (*begin)(BusIter *, int, const char *, BusIter *);
    unsigned (*end)(BusIter *, BusIter *);
} BusApi;
extern BusApi bus;

typedef struct BusPick { struct BusPick *next; Vivid *ui; unsigned action; char *path; } BusPick;

struct LinuxBus {
    BusLink *link;
    int fd;
    BusPick *picks;
    unsigned tokens;
    bool settled;
};

/* Runs once, with NULL when the call failed. */
typedef void (*BusReply)(LinuxApp *app, BusMessage *reply, void *data);

bool bus_has(LinuxBus *b, const char *name);
bool bus_later(LinuxApp *app, BusMessage *message, BusReply reply, void *data);
void bus_text(BusIter *to, int type, const char *text);
void bus_option(BusIter *options, const char *key, int type, const void *value);
bool bus_take(BusIter *from, int type, void *value);

#define BUS_PORTAL "org.freedesktop.portal.Desktop"
#define BUS_PORTAL_PATH "/org/freedesktop/portal/desktop"
void bus_answered(LinuxApp *app, BusMessage *signal);

void bus_setting(LinuxApp *app, BusMessage *signal);

#endif
