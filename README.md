# clipboard

Import `ziran/clipboard/clipboard` for clipboard operations. The typed C99
entry `api.c` links the portable client in `client.c` into the ZX image.
Linux uses the window's X11 selection provider. The timed string service
remains available on Linux, Android and the browser.

## X11 selections

`writeHtml(text, html)` offers UTF-8 plain text and `text/html` under one
CLIPBOARD owner. The caller provides escaped HTML. A subsequent plain copy
removes the HTML target. `writePrimary(text)` and `readPrimary()` address
PRIMARY independently. Read returns an empty string for no selection and
null on unsupported hosts. Writes return false if unsupported. These calls
reuse the SDK's X11 selection provider and its incremental transfer path.

## Paste

Call `beginPaste()` from a user gesture. If the result is `null`, poll
`pasteResult()` on subsequent frames until it completes. Serialize paste
with `beginText` and use the matching poll function. A completed result
is consumed once. Polling an idle provider reports `empty`.

- `{ok:true, kind:"image", path}` selects `image/png` even when text is also
  offered. On Linux the absolute path names a new mode-0600 PNG in the system
  temporary directory. A successful file survives clipboard and VM disposal.
  Remove it when all consumers finish, or leave it to OS temporary cleanup.
  In browsers the path resolves once through the same VM's `takeDroppedFile`.
  This mounts a real `File` without synthesizing a drop event. The registry
  retains at most 32 outstanding files, including drops. PNG transfers are
  limited to 64 MiB. The provider checks the signature without decoding pixels.
- `{ok:true, kind:"files", paths}` returns X11 file selections using the
  namespace rules below. File selections take priority over text.
- `{ok:true, kind:"text", text}` returns plain text unchanged.
- `{ok:false, error, message}` reports empty content, an unsupported format or
  host, or a failed transfer. Browser reads require the Clipboard API and
  permission. A failed image read does not paste an accompanying caption.

`beginText(text)` starts a copy and `beginText(null)` starts a paste from a
user gesture. Linux returns a result immediately. For pending browser requests,
poll `textResult()` while the result is `null`. A string is pasted text, `true`
confirms a write and `false` indicates failure. Only one transfer may be pending.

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

## Files and drag and drop

Import `ziran/clipboard/clipboard`. Call `fileCapabilities()` when mounting a
file view to check `read`, `write`, `drag` and `drop` and subscribe the window
to complete drop batches. A first `readDrop()` also subscribes. Windows with
no subscriber keep the original individual path delivery. File operations
require the Linux X11 UI provider and a configured `ZX_NAMESPACE_ROOT`.
Browser and headless clients report unavailable capabilities.

- `writeFiles(paths, "copy")` or `writeFiles(paths, "cut")` owns the selection
  until replacement or window close. `readFiles()` returns `paths`, `action`
  and zero coordinates. The consumer performs the requested file operation.
- `writeLocations(paths, action)` and `readLocations()` opt into remote references on a full Linux desktop (`ZX_NAMESPACE_ROOT=/`). They accept local paths and password-free SMB, SFTP, FTP, FTPS, DAV, DAVS, AFP and NFS item URIs, including DAV service discovery. No server is contacted by the clipboard provider. `readFiles()` and `writeFiles()` remain local only. Run `sh tests/locations.sh` to test both scopes.
- Call `startDrag(paths)` once during a primary-button drag. Success means the
  drag started. Escape cancels it. External Xdnd transfers offer copy only. Within
  the same window, Shift requests a move (`action: "cut"`) and Ctrl+Shift
  requests a symbolic link (`action: "link"`). The consumer performs the operation.
  A receiver
  can poll `readDrop()` on each frame for one batch with window-local `x` and
  `y` coordinates. Up to eight batches are queued.
- Archive managers and browsers can offer a file that does not exist yet
  (X11 `XdndDirectSave0`). Call `acceptSaves()` to receive such drops. `readDrop()`
  then returns an empty `paths` and the suggested file name in `save`. Answer every
  one with `saveDrop(path)`, an absolute namespace path to a new file in an existing
  folder, or `saveDrop(null)` to decline. The other application writes the file, and
  some do so after the drag ends. If it fails, a later `readDrop()` returns `io`.
- Pass absolute namespace paths through unchanged in both directions. The
  provider converts local file URIs using the same reversible byte escaping
  as namespace. An outside-root, remote, missing or symbolic-link entry fails
  the whole batch. The namespace root itself cannot be transferred.
- Results carry `ok`. Failures include `error` and `message`. `empty` means
  there is no pending batch or available file list. A host without a file
  provider returns `unsupported` for valid operations.

The version 1 file commands preserve the existing text command numbers.
Portable C99 code in ZX handles GNOME copied-files, KDE cut intent and URI
list framing. The platform owns selections, handles incremental transfers and
negotiates targets. A batch is limited to 1024 references and a 1 MiB URI
list. Only references cross this interface. File bytes, conflict handling and
move completion belong to the receiving filesystem operation.
