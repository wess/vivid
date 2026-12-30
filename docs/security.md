# Security

Vivid runs inside your app with the rights of your app. It has no sandbox of its own. This page lists the input that Vivid doesn't trust, what it does about it, and what is left for you.

## Know what Vivid does with untrusted input

| Input | What Vivid does |
| --- | --- |
| Text | Accepts any bytes. Invalid UTF-8 shows as a replacement character. Nodes, instances and text have [limits](performance.md#know-the-limits). |
| Pictures | The system's decoder reads them in your process. Vivid limits the file to 128 MB, a side to 8,192 pixels and the decoded data to 512 MB. |
| SVG | Vivid's own parser. It loads no other file and no address, and limits elements, nesting, entities and unpacked data. A drawing gets about a tenth of a second on a current computer, and 256 MB for its pixels. Its text can use any installed font, but no more than 1,024 different ones in one run of the app. |
| Markdown | Never opens a link. It sends `VV_URL` with the address. Pictures from an address need a [fetcher](background.md#allow-downloads). |
| Theme files | At most 1 MB. An unknown key, a repeated key or a wrong value rejects the file. |
| Fonts | The system's font library reads what you pass to `vivid_font`. Vivid doesn't check a font, so load only fonts that you ship. |
| Update feeds and downloads | `https` only, with limits on size. A downloaded file is checked before it replaces anything. See [Updates](update.md#know-what-is-checked). |
| Web pages | The system's engine runs them. A page can't start a program or open a file on its own. |
| Dropped and picked files | You receive paths. Vivid opens nothing, except where you pass a path to `Picture`. |

`vivid_open_url` opens only `http`, `https` and `mailto` addresses without spaces, quotes or control characters. `vivid_fetch` takes only `https`, also when a server redirects.

Your view decides what an address may do. A picture in a document that comes from a stranger tells its server that someone opened the document. Leave the fetcher out, or write one that refuses hosts you don't know.

## Do your part

- Check the content of a file that a user drops or picks. The types in a file dialog are only a suggestion.
- Show the address of a link from a document before you open it, or allow only sites that you know.
- Don't pass a path from a document to `vivid_open_path`. It starts whatever program the system has for that file.
- Compare the whole `origin` before you act on a message from a web page. Its address in `url` is no proof.
- Never build a script for `vivid_web_run` from text that you didn't write.
- Set `public_key` and `requirement` for the updater. Without them you trust the server that holds the release.
- Check again on a server what a [form](forms.md) accepted.

## Handle secrets

`PasswordInput`, and an editor with `.secret = true`, do the following:

- They show dots. While they do, the text can't be copied or cut, and `--tree` leaves it out.
- They erase their memory when the text changes or goes away. Text that was pasted also passes through the memory of the window, which is erased with the next frame.
- On macOS, they turn on Secure Event Input while they have the focus, so other apps can't read the keys. On Windows, they turn off input methods. On Wayland, they tell the input method that this is a password.

A `PasswordInput` has a button that shows the text. Then the text is in `--tree` and can be copied. The copy carries the marks that ask clipboard histories to skip it. For the system the field stays a secret, so the last point above still holds.

The text still reaches your update as an event, because you need it. Erase your own copy with `vivid_erase`. A `VividForm` erases its copies when they change and when you free it.

```c
size_t bytes = 0;
char *token = vivid_secret(event.ui, "io.example.notes", "ada", &bytes);
if (token) {
    login(token, bytes);
    vivid_secret_free(token, bytes);
}
```

| Function | Purpose |
| --- | --- |
| `vivid_secret_set`, `vivid_secret`, `vivid_secret_delete` | The Keychain on macOS, the Credential Manager on Windows, and the Secret Service on Linux. |
| `vivid_secret_free` | Erases a secret and frees it. |
| `vivid_clipboard_set_secret` | Copies a password with the marks that ask clipboard histories not to keep it. Such a program can ignore them. |

On Linux, the secret functions need libsecret and a running secret service. They return false without them, so tell the user instead of writing the secret to a file.

Don't report secrets to the [developer tools](performance.md#measure-a-view). They show what they get.

## See how it is tested

- Every test, and every page of the component gallery with random input, runs with AddressSanitizer and UndefinedBehaviorSanitizer, and again with ThreadSanitizer.
- Damaged pictures, SVG drawings, Markdown and source code are generated at random and fed to the parsers under the same sanitizers.
- The signature check has vectors made with OpenSSL.

[Work on Vivid](develop.md#run-the-checks) explains how to run these. They find mistakes, and don't prove that there are none.

## Pass on the notices

Vivid has the MIT license, and contains the Lucide icons and the Open Color palette. All three licenses ask you to pass their notices on with your app. They are in `LICENSE` and `notices.md` in the Vivid source. Copy them into the place where your app lists such notices, such as its about window or a file next to it.
