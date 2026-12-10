# Clipboard source review

Internal source review dated 2026-12-10 at `107fe9c`.

The typed entries write, read and test plain text through the UI platform's
clipboard, offer timed ownership through the host clipboard service on Linux,
Android and browsers, and keep copied text available after a command-line
program exits on X11. The detached supervisor loads Xlib at run time, takes
CLIPBOARD with a server timestamp, confirms ownership, answers UTF8_STRING,
STRING, TEXT and TARGETS requests, exits when another owner takes the selection,
and releases the selection after its expiry only while it still owns it.

Local checks built a command-line program with this module under
AddressSanitizer and UndefinedBehaviorSanitizer and ran it on a private X
display. The copied text was readable after the program exited and TARGETS
listed the four targets. After a two-second expiry the clipboard was empty and
no supervisor remained. A replacement by another program ended the supervisor at
once and kept the replacement, including past the expiry time. Without DISPLAY
the call returned false. Sanitizer logs from both processes stayed empty.

## Open findings

### CLIPBOARD-1 Any X11 client can read text on the clipboard

Medium severity. `detached.c`, `clipboard.c`, `timed.c`.

X11 delivers the selection to every client that requests it while the supervisor
or the UI platform owns it. The expiry bounds how long a copied secret stays
available but does not limit who reads it.

Copy secrets only on request, use a short expiry, and prefer printing to a
terminal in scripts.

### CLIPBOARD-2 Copied text stays in the supervisor until it exits

Low severity. `detached.c`.

The supervisor keeps its copy of the text in memory until expiry or loss of
ownership, and Xlib and the X server keep their own copies of transferred data.

Pass the shortest expiry that fits the task.

### CLIPBOARD-3 Large selections are not offered incrementally

Low severity. `detached.c`.

The supervisor writes the whole text in one property change and does not
implement INCR transfers, so requestors with small request limits may fail for
texts near 64 KiB.

Use copyDetached for short texts such as passwords and tokens.

## Scope limits

Wayland clipboards are reached only through XWayland.

The UI platform providers that clipboard.c calls through weak symbols were
outside this review.

The Android and browser timed-clipboard providers were read but not exercised.

[Reviewed detached supervisor](https://git.waozi.xyz/ziran/clipboard/src/commit/107fe9cc2fbe1c96f042e486a2b0c17099d8be7a/detached.c)
[Reviewed C natives](https://git.waozi.xyz/ziran/clipboard/src/commit/107fe9cc2fbe1c96f042e486a2b0c17099d8be7a/clipboard.c)
[Reviewed typed entry](https://git.waozi.xyz/ziran/clipboard/src/commit/107fe9cc2fbe1c96f042e486a2b0c17099d8be7a/clipboard.ts)

The manifest follow-up at `05855075bd39` verified the description edit.
All other manifest fields and reviewed source fingerprints matched.
