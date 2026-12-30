#ifndef VIVID_KIT_AI_H
#define VIVID_KIT_AI_H

#include <vivid/kit/input.h>

/* The application sends the requests. The text of a turn comes from outside, so its links only send
   VV_URL and its pictures only show their words. Check an address before you open it. */

/* What a request used, in tokens, and what a million of them cost in dollars. */
typedef struct { uint64_t input, output, cached; } VividUsage;
typedef struct { double input, output, cached; } VividPricing;
/* Sums stop at the largest number. */
uint64_t vivid_usage_total(VividUsage usage);
VividUsage vivid_usage_add(VividUsage a, VividUsage b);
double vivid_usage_cost(VividUsage usage, VividPricing pricing);
/* Writes dollars, with more digits for less than one. Returns out. */
enum { VV_COST_TEXT = 32 };
const char *vivid_cost_text(char out[VV_COST_TEXT], double dollars);

/* The cost of a conversation so far. */
typedef struct {
    VV_BOX;
    const char *label; /* Before the amount, such as "Session". */
    VividUsage usage;
    VividPricing pricing;
    bool breakdown;       /* Adds a line with the tokens of each kind. */
    VividScale size;      /* VV_XS by default. */
} VividCost;
VividId vivid_cost(Vivid *ui, VividId parent, VividCost p);
#define Cost(...) VV_MAKE_TEXT(vivid_cost, VividCost, label, __VA_ARGS__)

/* How full a model's context window is. It warns from 75 percent, and more so from 90. */
typedef struct {
    VV_BOX;
    const char *label; /* Before the numbers, such as "Context". */
    uint64_t used, limit;
    bool no_bar;
    VividScale size; /* VV_XS by default. */
} VividTokenMeter;
VividId vivid_tokenmeter(Vivid *ui, VividId parent, VividTokenMeter p);
#define TokenMeter(...) VV_MAKE_TEXT(vivid_tokenmeter, VividTokenMeter, label, __VA_ARGS__)
/* From zero to one. Zero when the limit is. */
float vivid_tokenmeter_fraction(uint64_t used, uint64_t limit);

/* The wait before the first words. It moves while it is on screen. */
typedef struct {
    VV_BOX;
    const char *label;    /* What is going on, such as "Searching the web". */
    VividColor color;     /* Of the dots. Dimmed by default. */
    VividScale size;      /* VV_SM by default. */
} VividThinking;
VividId vivid_thinking(Vivid *ui, VividId parent, VividThinking p);
#define Thinking(...) VV_MAKE_TEXT(vivid_thinking, VividThinking, label, __VA_ARGS__)

/* Markdown that is still being written, with a blinking caret after its last word. Takes the whole
   text in every frame. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *text;
    const char *label; /* For assistive technology. */
    bool no_caret;
    bool breaks; /* Keeps the line breaks inside a paragraph. */
    VividColor ink;
    VividScale size; /* VV_SM by default. */
} VividStreamingText;
VividId vivid_streamingtext(Vivid *ui, VividId parent, VividStreamingText p);
#define StreamingText(...) VV_MAKE_TEXT(vivid_streamingtext, VividStreamingText, text, __VA_ARGS__)

/* What a model thought before its answer, folded away. Sends VV_CHANGE with one as its value to
   open, and VV_URL for links. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *text;
    const char *label; /* "Reasoning" by default, and "Thinking…" while streaming. */
    bool open;
    bool streaming;       /* Still being written. */
    VividScale size;      /* VV_SM by default. */
} VividReasoning;
VividId vivid_reasoning(Vivid *ui, VividId parent, VividReasoning p);
#define Reasoning(...) VV_MAKE_TEXT(vivid_reasoning, VividReasoning, text, __VA_ARGS__)

typedef enum {
    VV_TOOL_QUEUED, VV_TOOL_RUNNING, VV_TOOL_DONE,
    VV_TOOL_FAILED /* It returned an error, or never returned. */
} VividToolStatus;
/* One use of a tool. Its details unfold when it has an action. Sends VV_CHANGE with one as its
   value to open. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *name;
    VividToolStatus status;
    const char *arguments;  /* Shown as they are. JSON gets colors. */
    const char *result;     /* What came back, or the error. */
    const char *meta;       /* A detail such as the time it took. */
    bool open;
    bool expandable;        /* Unfolds before it has arguments or a result. */
    VividScale size;        /* VV_SM by default. */
} VividToolCall;
VividId vivid_toolcall(Vivid *ui, VividId parent, VividToolCall p);
#define ToolCall(...) VV_MAKE_TEXT(vivid_toolcall, VividToolCall, name, __VA_ARGS__)

/* Where an answer came from. */
typedef struct {
    const char *title; /* The name of a page or a file. */
    const char *location;
    const char *excerpt; /* The passage that the model used. */
} VividSource;

/* A small numbered reference. With an action it is a button, which sends VV_PRESS. */
typedef struct {
    VV_BOX;
    VV_SEND;
    unsigned number;      /* As in the list of sources, from one. */
    const char *label;    /* Such as the name of the source. */
    VividScale size;      /* VV_XS by default. */
} VividCitation;
VividId vivid_citation(Vivid *ui, VividId parent, VividCitation p);
#define Citation(...) VV_MAKE(vivid_citation, VividCitation, __VA_ARGS__)

/* The numbered list that citations refer to. With an action, a press on a source sends VV_PRESS
   with its position in index and its location in text. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const VividSource *sources;
    size_t count;
    const char *title;
    bool excerpts;
    VividScale size; /* VV_XS by default. */
} VividSources;
VividId vivid_sources(Vivid *ui, VividId parent, VividSources p);
#define Sources(...) VV_MAKE(vivid_sources, VividSources, __VA_ARGS__)

/* Who a turn is from. */
typedef enum { VV_CHAT_USER, VV_CHAT_ASSISTANT, VV_CHAT_SYSTEM, VV_CHAT_TOOL } VividChatRole;
/* One turn of a conversation. Its block goes under the text, for tool calls, buttons and the
   like. Sends what a MarkdownView sends. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *text;
    VividChatRole role;
    const char *name;     /* "You", "Assistant", "System" or "Tool" by default. */
    const char *meta;     /* After the name, such as the time. */
    const char *error;    /* Why the turn failed. The text stays above it. */
    bool streaming;       /* Still being written, so it ends in a caret. */
    bool no_avatar;       /* Leaves out the icon beside the turn. */
    VividScale size;      /* VV_SM by default. */
} VividChatMessage;
VividId vivid_chatmessage(Vivid *ui, VividId parent, VividChatMessage p);
#define ChatMessage(...) VV_MAKE_TEXT(vivid_chatmessage, VividChatMessage, text, __VA_ARGS__)

/* Enter sends VV_SUBMIT with the text, then VV_CHANGE as the box empties. While busy, the button
   and Escape send VV_DISMISS. The button to attach sends VV_PRESS. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *placeholder; /* "Send a message…" by default. */
    const char *value;       /* The text to show. NULL leaves the text to the box. */
    VividEditor *editor;     /* Holds the text instead, as in a TextArea. */
    const char *hint;        /* A line under the box. */
    bool busy;               /* An answer is on its way. */
    bool attachments;        /* Shows the button to attach. */
    bool autofocus;
    unsigned max_rows;       /* The box grows with its text up to 12 lines by default. */
    size_t limit;            /* Largest size of the text in bytes. */
    VividScale size;
} VividComposer;
VividId vivid_composer(Vivid *ui, VividId parent, VividComposer p);
#define Composer(...) VV_MAKE_TEXT(vivid_composer, VividComposer, placeholder, __VA_ARGS__)

typedef struct {
    const char *id;
    const char *label;    /* What people read. The id by default. */
    const char *detail;   /* What it is good at. */
    uint64_t context;     /* The size of its context window in tokens. Zero is unknown. */
    VividPricing pricing;
} VividModel;
/* A list of models to choose from. Sends VV_CHANGE with the model's position in index, its id in
   text, and the VividModel in data. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const VividModel *models;
    size_t count;
    const char *selected;    /* The id of the model in use. */
    const char *placeholder; /* "Select a model" by default. */
    VividScale size, radius; /* VV_SM by default. */
} VividModelPicker;
VividId vivid_modelpicker(Vivid *ui, VividId parent, VividModelPicker p);
#define ModelPicker(...) VV_MAKE_TEXT(vivid_modelpicker, VividModelPicker, label, __VA_ARGS__)

/* How a model answers. Sends VV_CHANGE with one of these in index, and the new value in value.
   Data points to the same value as a double. */
enum { VV_MODEL_TEMPERATURE = 1, VV_MODEL_TOKENS };
typedef struct {
    VV_BOX;
    VV_SEND;
    double temperature;   /* From 0 to 2. */
    uint64_t max_tokens;  /* The longest answer. 1,024 by default. */
    uint64_t ceiling;     /* The longest that the model allows. 4,096 by default. */
    VividScale size;      /* VV_SM by default. */
} VividModelSettings;
VividId vivid_modelsettings(Vivid *ui, VividId parent, VividModelSettings p);
#define ModelSettings(...) VV_MAKE(vivid_modelsettings, VividModelSettings, __VA_ARGS__)
/* The number of tokens to ask for: at least one, and no more than the ceiling. It is what the
   component shows, also after a change to a model with a lower ceiling. */
uint64_t vivid_modelsettings_tokens(double wanted, uint64_t ceiling);

/* One use of a tool in a turn. */
typedef struct {
    const char *name, *arguments, *result, *meta;
    VividToolStatus status;
    bool open; /* Unfolded at first. */
} VividToolUse;
typedef struct {
    VividChatRole role;
    const char *text;
    const char *reasoning;
    const char *name, *meta, *error; /* As in a ChatMessage. */
    const VividToolUse *tools;
    size_t tool_count;
    const VividSource *sources;
    size_t source_count;
    bool streaming;
    bool reasoning_open;
} VividTurn;

/* A conversation, for applications that don't keep one of their own. It copies what it gets. False
   means that nothing changed. */
typedef struct VividChat VividChat;
VividChat *vivid_chat(void);
void vivid_chat_free(VividChat *chat);
void vivid_chat_clear(VividChat *chat);
size_t vivid_chat_count(const VividChat *chat);
/* The turn at an index, or NULL. It stays valid until the next change. */
const VividTurn *vivid_chat_turn(const VividChat *chat, size_t index);
bool vivid_chat_add(VividChat *chat, VividTurn turn);
/* Replaces a turn, such as a changed copy of what vivid_chat_turn returns. */
bool vivid_chat_set(VividChat *chat, size_t index, VividTurn turn);
/* Adds an empty turn of the assistant, which the functions below write to until its end. Words that
   arrive later return false. */
bool vivid_chat_reply(VividChat *chat);
bool vivid_chat_write(VividChat *chat, const char *text);
bool vivid_chat_think(VividChat *chat, const char *text);
bool vivid_chat_end(VividChat *chat, const char *error); /* The error is NULL when all went well. */

/* Follows new text until someone scrolls up. Sends VV_PRESS for a source, VV_URL and VV_CHANGE as a
   MarkdownView does, and VV_WHEEL when it scrolls. Index is that of the turn. */
typedef struct {
    VV_BOX; /* It fills its parent. */
    VV_SEND;
    const char *label; /* "Conversation" by default. */
    const VividChat *chat;
    /* An application with its own store leaves out chat, and describes a turn when asked. */
    size_t count;
    VividTurn (*turn)(Vivid *ui, size_t index, void *data);
    uint64_t (*identify)(size_t index, void *data); /* As in VirtualList. */
    void (*footer)(Vivid *ui, VividId parent, size_t index, void *data);
    void *data;
    const char *pending;   /* Shows a Thinking after the last turn. */
    const char *empty;     /* Shown before there are turns. */
    float reading;         /* The widest that turns get, in the middle of the view. No limit by default. */
    VividScale size;       /* VV_SM by default. */
} VividChatView;
VividId vivid_chatview(Vivid *ui, VividId parent, VividChatView p);
#define ChatView(...) VV_MAKE(vivid_chatview, VividChatView, __VA_ARGS__)
/* Goes to the end and stays there. Vivid_virtuallist_show and vivid_virtuallist_view of
   vivid/kit/data.h also take the key of a ChatView. */
void vivid_chatview_follow(Vivid *ui, VividKey key);
bool vivid_chatview_following(Vivid *ui, VividKey key);

#endif
