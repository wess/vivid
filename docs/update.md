# Updates

An updater checks for a new release of your app, downloads it, verifies it and installs it. An installed macOS app and an AppImage are replaced in place. Everywhere else, including Windows, Vivid opens the page of the release and the user installs it.

## Add an updater

Create the updater before your window opens, start it on `VV_READY`, and pass its events on.

```c
#include <vivid/kit.h>

enum { UPDATE = 1, CHECK };
typedef struct { VividUpdater *updater; } State;

static void view(Vivid *ui, const void *data) {
    (void)data;
    Column(.width = VV_FILL, .height = VV_FILL, .padding = 24, .fill = vivid_theme(ui)->body)
        PushButton("Check for updates", .action = CHECK);
}

static bool update(void *data, VividEvent event) {
    State *state = data;
    if (event.kind == VV_READY) vivid_update_start(event.ui, state->updater, UPDATE, 0);
    if (event.action == CHECK) vivid_update_check(event.ui, state->updater, UPDATE, true);
    if (!vivid_update_event(state->updater, event)) return false;
    if (event.kind == VV_MESSAGE && vivid_update_wanted(state->updater)) vivid_update_show(event.ui, state->updater);
    return true;
}

int main(int argc, char **argv) {
    State state = {.updater = vivid_updater(&(VividUpdaterOptions){
        .app = "Notes", .version = "1.4.0", .github = "example/notes",
        .requirement = "anchor apple generic and certificate leaf[subject.OU] = \"TEAMID\"",
        .public_key = "914ae196464ca1fce892693c5ba90afd2ff7d7807fd95b37e01d50a316c330ca",
        .checksum = true,
    })};
    const VividApp app = {.title = "Notes", .width = 480, .height = 320, .view = view, .update = update};
    const int result = vivid_run(&app, &state, argc, argv);
    vivid_updater_free(state.updater);
    return result;
}
```

`vivid_update_start` checks at once and then every hour, or as often as its last argument says in seconds. `vivid_update_show` opens a small window with the offer, its progress or the answer to a check. `.title` names that window. Each new version opens it once. To put these into your own window, use `UpdatePrompt` and `UpdateNotice`. After an install, the app restarts by itself unless you set `.stay`. It sends `VV_QUIT` first, and your update can refuse that with `vivid_keep_open` to save something.

`vivid_updater` returns `NULL` when the name, the version or the source is missing, or when `public_key` isn't a key. Check for that, so that a typing error doesn't leave you without updates.

## Publish a release

With `.github`, the updater reads the latest release of that repository. Drafts and prereleases aren't part of that. To use another server, set `.url` to an `https` address that answers with the same JSON: `tag_name`, `html_url`, and `assets` with `name`, `browser_download_url` and `size`. Requests name your app in their `User-Agent`, which `.agent` replaces.

- The tag is a version with three numbers, such as `1.5.0` or `v1.5.0`. A newer version must have a higher number.
- For macOS, add a `.dmg`, or a `.zip`, with the app in it. A file that names one processor, such as `arm64` or `x86_64`, is only offered to that processor.
- For Linux, add a `.AppImage` with the processor in its name: `x86_64` or `amd64`, and `aarch64` or `arm64`.

A release without a file for the user's system counts as pending. The updater looks again at the next check.

## Know what is checked

| Check | Applies to | Set |
| --- | --- | --- |
| `https` for every request, also after a redirect | All | Always on |
| Size of the download | Installs in place | Always on, if the release states it. The most is 4 GB, or 1 GB without a stated size. |
| SHA-256 | Installs in place | Used when the release has one. `.checksum = true` refuses a release without it. |
| Signature with your key | Installs in place | `.public_key` |
| Code signature of the app | macOS, before and after the copy | `.requirement` |
| The app's own version, `CFBundleShortVersionString`, is that of the release | macOS | Always on |

Without a `.requirement`, macOS opens the page instead of installing. An AppImage has no code signature, so set `.public_key` for it. When Vivid only opens the page, it checks nothing, because it doesn't download the file.

Set the version in your `Info.plist` for each release. If it differs from the tag, the install fails with "The update doesn't hold version 1.5.0". `2.0` and `2.0.0` count as the same.

The checksum comes from a file named after the download with `.sha256` at its end, or from one list for the whole release, such as `sha256sums.txt` or `checksums.txt`. It finds a damaged download. It doesn't prove who made the file, because whoever can replace the file can replace the checksum too. A signature does.

## Make a key

You need OpenSSL 3. The `openssl` that comes with macOS is LibreSSL and can't make these keys.

```sh
openssl genpkey -algorithm ed25519 -out release.pem
openssl pkey -in release.pem -pubout -outform DER | tail -c 32 | od -An -tx1 | tr -d ' \n'
```

The second command prints 64 hexadecimal digits. That is your `.public_key`. Keep `release.pem` secret and make a backup of it, away from the place where you publish. Without it you can't sign an update that installed copies accept.

## Sign a file

The signature covers three lines, each ending with a line feed: the name of the app, the version and the SHA-256 of the file in lowercase. The name is the `.app` of your options, and the version is the tag without its `v`. Because the version is signed too, an old file can't pass for a new release.

```sh
app=Notes version=1.5.0 file=Notes-1.5.0.dmg
sum=$(openssl dgst -sha256 -r "$file" | cut -d ' ' -f 1)
printf '%s\n%s\n%s\n' "$app" "$version" "$sum" > note.txt
openssl pkeyutl -sign -rawin -inkey release.pem -in note.txt | od -An -tx1 | tr -d ' \n' > "$file.sig"
```

The `.sig` file holds 128 hexadecimal digits. Add it to the release next to the file, with the same name and `.sig` at the end. Every `.dmg`, `.zip` and `.AppImage` needs its own. Sign last, because a change to the file, such as notarizing it, changes its SHA-256.

To check a signature yourself, turn the digits back into bytes:

```sh
openssl pkey -in release.pem -pubout -out release.pub
xxd -r -p "$file.sig" > signature.bin
openssl pkeyutl -verify -rawin -pubin -inkey release.pub -in note.txt -sigfile signature.bin
```

## Follow the stages

If your app has an installer of its own, set `.own` on the `UpdatePrompt`. Its button then sends `VV_SUBMIT`, and `vivid_update_present` shows how far you are.

`vivid_update_status` returns the stage, the new version, the page, the bytes so far and an error in words. Use it to build a view of your own. The updater runs one task at a time, and `vivid_updater_free` stops a download but waits for an install to finish.

A failed install leaves the old version in place, and the user can try again:

- On macOS, the new app is checked, copied next to the installed one, checked again and written to the disk. Then the two change places in one step. A disk that can't do that in one step gets two renames instead. A second copy of your app can't install at the same time.
- On Linux, the new AppImage is downloaded next to the installed one, checked, and then takes its name in one step.
