// The UI platform owns the clipboard. Names remain weak so a headless
// program can still use the detached X11 clipboard operation.

#include "commands.h"
#include "services.h"

#include <stdlib.h>

/* The X11 and Android platforms provide these; a headless native build
   leaves the weak references unresolved and the module reports empty. */
__attribute__((weak)) void platform_clipboard_write(const char *text);
__attribute__((weak)) void platform_clipboard_read(void);
__attribute__((weak)) const char *platform_clipboard_text(void);
__attribute__((weak)) const char *platform_clipboard_read_sync(void);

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

static ZxValue call(ZxRuntime *r, void *state, ZxValue request) {
  if (request.type != ZX_ARRAY || !request.heap->length ||
      request.heap->items[0].type != ZX_NUMBER) {
    return zx_void();
  }
  const ZxValue *items = request.heap->items;
  const ZxValue *args = items + 1;
  size_t count = request.heap->length - 1;
  double command = items[0].number;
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
  if (command == CLIPBOARD_COPY_DETACHED) {
    return copy_detached(r, args, count);
  }
  if (command >= CLIPBOARD_FILE_CAPABILITIES && command <= CLIPBOARD_FILE_DROP &&
      command == (int)command) {
    return zx_clipboard_files(r, state, (ClipboardCommand)command, args, count);
  }
  return zx_void();
}

void zx_clipboard_prepare_values(ZxRuntime *r) {
  zx_register_value_service(r, "clipboard", call, zx_clipboard_root(),
                            zx_clipboard_root_close);
}
