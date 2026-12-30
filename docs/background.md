# Background work

Your view and your update run on the main thread, and the window can't draw or take input until they return. Move anything that waits for a disk, a network or a long calculation to a background thread. Its result comes back to your update as an event.

## Run work and get the result

`vivid_spawn` runs a function on one of Vivid's threads. What it returns arrives as a `VV_MESSAGE` with your action.

```c
static void *count(void *input) {
    size_t *lines = calloc(1, sizeof(*lines));
    FILE *file = fopen(input, "rb");
    for (int c; file && lines && (c = fgetc(file)) != EOF;) *lines += c == '\n';
    if (file) fclose(file);
    free(input);
    return lines;
}

static bool update(void *data, VividEvent event) {
    State *state = data;
    if (event.action == OPEN) {
        char *path = strdup(state->path);
        if (!vivid_spawn(event.ui, count, path, COUNTED, free)) free(path);
        return true;
    }
    if (event.kind == VV_MESSAGE && event.action == COUNTED) {
        state->lines = event.data ? *(size_t *)event.data : 0;
        return true;
    }
    return false;
}
```

- The work owns its input. When `vivid_spawn` returns false, the work never ran and the input is still yours.
- A result of `NULL` is delivered too, so your update always learns that the work is over.
- Vivid calls the last argument once with the result, after your update returned. It also does so when the window closed first. Copy what you want to keep.
- There are six threads. More work waits in line, in the order that you started it.

Closing the last window waits for work that has started or is in line. Keep each piece short, or give it a way to stop.

## Send progress

Work must not call Vivid, except through a sender. A sender stays valid after its window closes. Get one on the main thread, and free it when the work is done.

```c
typedef struct { VividSender *sender; unsigned files; } Job;

static void *scan(void *input) {
    Job *job = input;
    for (unsigned i = 0; i < job->files; ++i) {
        unsigned *done = malloc(sizeof(*done));
        if (done) *done = i + 1;
        if (!vivid_send(job->sender, PROGRESS, done, free)) break;
    }
    vivid_sender_free(job->sender);
    free(job);
    return NULL;
}
```

`vivid_send` returns false when the window has closed, so it also tells the work to stop. It has already dropped the message then. Messages from one thread arrive in the order that it sent them. Threads of your own can use a sender in the same way.

## Load something for a view

`vivid_asset` fits data that belongs to what is on the screen. Call it while you build. It starts the work the first time, and returns the same result for as long as each frame asks for it.

```c
const VividAsset notes = vivid_asset(ui, vivid_key("notes"), readnotes,
    state->path, strlen(state->path) + 1, free);
if (notes.stage == VV_ASSET_LOADING && notes.waited > 0.2) Loader();
if (notes.stage == VV_ASSET_READY) Label(notes.data);
if (notes.stage == VV_ASSET_FAILED) Label("The notes can't be read", .color = VV_DANGER);
```

The work gets a copy of the input and must not free it. A different input or a different function starts again. `NULL` means that the work failed. Vivid owns the result, and frees it with the last argument once a frame doesn't ask for it. To load the same input again, call `vivid_asset_drop`.

Work that takes long can check `vivid_asset_wanted()`. It returns false when no frame asks for the result any more.

## Set a timer

```c
vivid_timer(event.ui, SAVE, 2.0, false);
```

After two seconds your update receives a `VV_TIMER` with that action. Starting a timer whose action is already waiting replaces it, so this line saves two seconds after the last change. Pass `true` to repeat. A timer that is late, for example because the computer slept, fires once and not once for each period that it missed. `vivid_timer_stop` ends it.

## Allow downloads

`Picture` can show an image from an `https` address, and so can Markdown text. Vivid opens no connection for them until you set a fetcher. Without one, these pictures show their fallback.

```c
vivid_fetcher(ui, vivid_fetch, "Notes/1.0");
```

`vivid_fetch` runs the system's curl. It takes only `https`, also after a redirect, and at most 64 MB. The last argument is the text of the `User-Agent` header. Set the fetcher once, for example on `VV_READY`. It applies to every window of the application. A function of your own can add a cache or refuse some hosts. Several threads may call it at once.

At most four of the six threads run downloads. The other two stay free for files and for your own work, so a slow server can't hold them up.

## Follow the thread rules

| Call | Threads |
| --- | --- |
| `vivid_send`, `vivid_sender_free` | Any thread, at any time. |
| `vivid_post`, `vivid_wake` | Any thread, while the window exists. |
| `vivid_feed_send`, `vivid_feed_clear`, `vivid_feed_share`, `vivid_feed_free` | Any thread that holds a reference to the feed. |
| `vivid_asset_wanted` | Inside the work of an asset. |
| `vivid_dev_log`, `vivid_dev_begin` and the other report functions | Any thread. |
| Everything else | Only the main thread. |

A program that you check with ThreadSanitizer should report nothing for these calls. Vivid's own tests run under it with `sh tools/check threads`.
