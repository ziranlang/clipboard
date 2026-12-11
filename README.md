# clipboard

Clipboard bindings for Ziran. The native UI platform (X11, Android) owns the
system clipboard; this module exposes plain-text write, read and has-text to
TypeScript applications. Headless native builds leave the platform references
unresolved, and the module then reports empty results instead of failing to
link.

The typed entries compile `client.c` to ZX. The Linux service calls the
platform clipboard. The timed string service remains available on Linux,
Android and the browser.

`copyDetached(text, clearMilliseconds)` lets a command-line program on X11
leave text on the clipboard after it exits. It starts a detached supervisor
that loads Xlib at run time, owns CLIPBOARD and answers `UTF8_STRING`,
`STRING`, `TEXT` and `TARGETS` requests. The supervisor exits when another
program takes the clipboard, and after `clearMilliseconds` it gives up the
clipboard only while it still owns it. `0` keeps the text until another owner
replaces it. It returns false without `DISPLAY`, without Xlib or when ownership
fails. Text is limited to 64 KiB and both processes clear their copies.

Windows uses the native Unicode clipboard for `write`, `read` and `hasText`.
The timed string service clears only its own clipboard sequence, including
on disposal; text copied by another application is preserved. `copyDetached`
is specific to the X11 ownership protocol and returns false on Windows.
