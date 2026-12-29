#define _GNU_SOURCE 1
// The UI platform owns the clipboard. Names remain weak so a headless
// program can still use the detached X11 clipboard operation.

#include "commands.h"
#include "services.h"

#include <errno.h>
#include <fcntl.h>
#include <glib.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* The X11 and Android platforms provide these; a headless native build
   leaves the weak references unresolved and the module reports empty. */
__attribute__((weak)) void platform_clipboard_write(const char *text);
__attribute__((weak)) void platform_clipboard_read(void);
__attribute__((weak)) const char *platform_clipboard_text(void);
__attribute__((weak)) const char *platform_clipboard_read_sync(void);
__attribute__((weak)) int platform_clipboard_write_html(const char *, const char *);
__attribute__((weak)) int platform_primary_write(const char *);
__attribute__((weak)) const char *platform_primary_read_sync(void);

__attribute__((weak)) const char *platform_clipboard_paste(const char **, size_t *,
                                                           int *);

int zx_clipboard_copy_detached(const char *text, size_t length, long long clear_ms);

void *zx_clipboard_root(void);
void zx_clipboard_root_close(void *);
ZxValue zx_clipboard_files(ZxRuntime *, void *, ClipboardCommand, const ZxValue *,
                           size_t);

static const char *read_text(void) {
  if (platform_clipboard_read_sync) {
    return platform_clipboard_read_sync();
  }
  if (!platform_clipboard_read || !platform_clipboard_text) {
    return "";
  }
  platform_clipboard_read();
  return platform_clipboard_text();
}

static ZxValue write_text(ZxRuntime *r, const ZxValue *args, size_t count) {
  if (!platform_clipboard_write) {
    return zx_boolean(0);
  }
  char *text = zx_check_string(r, args, count, 0, NULL, "write");
  platform_clipboard_write(text);
  free(text);
  return zx_boolean(1);
}

static ZxValue copy_detached(ZxRuntime *r, const ZxValue *args, size_t count) {
  if (count != 2 || args[0].type != ZX_STRING || args[1].type != ZX_NUMBER ||
      !(args[1].number >= 0 && args[1].number <= 86400000) ||
      args[0].heap->length > 65536) {
    return zx_boolean(0);
  }
  size_t length = 0;
  char *text = zx_to_utf8_bytes(r, args[0], &length);
  int copied = length <= 65536 &&
               zx_clipboard_copy_detached(text, length, (long long)args[1].number);
  volatile char *wipe = text;
  for (size_t i = 0; i < length; i++) {
    wipe[i] = 0;
  }
  free(text);
  return zx_boolean(copied);
}

static ZxValue paste_pair(ZxRuntime *r, const char *kind, const char *value) {
  ZxValue result[] = {zx_utf8(r, kind), zx_utf8(r, value)};
  return zx_array(r, result, 2);
}

/* A consumer may keep using the pathname after the clipboard or VM closes.
 * Only incomplete writes are removed here. mkostemps creates a private file. */
static ZxValue stage_png(ZxRuntime *r, const char *bytes, size_t length) {
  static const unsigned char signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
  if (length <= sizeof signature || memcmp(bytes, signature, sizeof signature)) {
    return paste_pair(r, "invalid", "Invalid clipboard PNG");
  }
  char *path = g_build_filename(g_get_tmp_dir(), "clipboard-XXXXXX.png", NULL);
  int fd = g_path_is_absolute(path) ? mkostemps(path, 4, O_CLOEXEC) : -1;
  if (fd < 0) {
    g_free(path);
    return paste_pair(r, "io", "Cannot create clipboard image");
  }
  size_t offset = 0;
  while (offset < length) {
    ssize_t n = write(fd, bytes + offset, length - offset);
    if (n < 0 && errno == EINTR) {
      continue;
    }
    if (n <= 0) {
      break;
    }
    offset += (size_t)n;
  }
  int complete = close(fd) == 0 && offset == length;
  if (!complete) {
    unlink(path);
  }
  ZxValue result = complete ? paste_pair(r, "image", path)
                            : paste_pair(r, "io", "Cannot save clipboard image");
  g_free(path);
  return result;
}

static ZxValue paste(ZxRuntime *r) {
  if (!platform_clipboard_paste) {
    return zx_void();
  }
  const char *bytes = NULL;
  size_t length = 0;
  int format = 0;
  const char *kind = platform_clipboard_paste(&bytes, &length, &format);
  if (!strcmp(kind, "image")) {
    return stage_png(r, bytes, length);
  }
  if (!strcmp(kind, "files")) {
    ZxValue result[] = {zx_utf8(r, bytes), zx_number(format), zx_number(0),
                        zx_number(0)};
    return zx_array(r, result, 4);
  }
  if (!strcmp(kind, "text")) {
    return paste_pair(r, kind, bytes ? bytes : "");
  }
  if (!strcmp(kind, "empty")) {
    return paste_pair(r, kind, "Clipboard is empty");
  }
  if (!strcmp(kind, "unsupported")) {
    return paste_pair(r, kind, "Unsupported clipboard content");
  }
  return paste_pair(r, "unavailable", "Clipboard transfer failed");
}

static ZxValue call(ZxRuntime *r, void *state, ZxValue request) {
  if (request.type != ZX_ARRAY || !request.heap->length ||
      request.heap->items[0].type != ZX_NUMBER) {
    return zx_void();
  }
  const ZxValue *items = request.heap->items;
  const ZxValue *args = items + 1;
  size_t count = request.heap->length - 1;
  double command = items[0].number;
  if (command == CLIPBOARD_READ_PRIMARY && !count && platform_primary_read_sync) {
    const char *text = platform_primary_read_sync();
    return text ? zx_utf8(r, text) : zx_void();
  }
  if (command == CLIPBOARD_WRITE_PRIMARY || command == CLIPBOARD_WRITE_HTML) {
    int rich = command == CLIPBOARD_WRITE_HTML;
    if (count != (size_t)(1 + rich) || args[0].type != ZX_STRING ||
        (rich ? !platform_clipboard_write_html || args[1].type != ZX_STRING
              : !platform_primary_write)) {
      return zx_boolean(0);
    }
    char *text = zx_check_string(r, args, count, 0, NULL, "clipboard text");
    char *html =
        rich ? zx_check_string(r, args, count, 1, NULL, "clipboard HTML") : NULL;
    int ok =
        rich ? platform_clipboard_write_html(text, html) : platform_primary_write(text);
    free(html);
    free(text);
    return zx_boolean(ok);
  }
  if (command == CLIPBOARD_WRITE || command == CLIPBOARD_TEXT_WRITE) {
    return write_text(r, args, count);
  }
  if (command == CLIPBOARD_READ || command == CLIPBOARD_TEXT_READ ||
      command == CLIPBOARD_HAS_TEXT) {
    const char *text = read_text();
    if (command == CLIPBOARD_HAS_TEXT) {
      return zx_boolean(text && *text);
    }
    return zx_utf8(r, text && *text ? text : "");
  }
  if (command == CLIPBOARD_PASTE) {
    return paste(r);
  }
  if (command == CLIPBOARD_PASTE_RESULT) {
    return paste_pair(r, "empty", "No pending paste");
  }
  if (command == CLIPBOARD_COPY_DETACHED) {
    return copy_detached(r, args, count);
  }
  if (((command >= CLIPBOARD_FILE_CAPABILITIES && command <= CLIPBOARD_FILE_DROP) ||
       command == CLIPBOARD_ACCEPT_SAVES || command == CLIPBOARD_SAVE_DROP) &&
      command == (int)command) {
    return zx_clipboard_files(r, state, (ClipboardCommand)command, args, count);
  }
  return zx_void();
}

void zx_clipboard_prepare_values(ZxRuntime *r) {
  zx_register_value_service(r, "clipboard", call, zx_clipboard_root(),
                            zx_clipboard_root_close);
}
