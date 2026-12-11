#include "commands.h"
#include "services.h"
#include "platform/windows/host.h"
#include "zx/json.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  HWND owner;
  DWORD revision;
  ULONGLONG deadline;
} Clipboard;

static ZxValue field(ZxRuntime *r, ZxValue object, const char *key) {
  return object.type == ZX_OBJECT ? zx_get(r, object, zx_utf8(r, key)) : zx_void();
}

static int equals(ZxValue value, const char *text) {
  if (value.type != ZX_STRING || value.heap->length != strlen(text)) return 0;
  for (size_t i = 0; i < value.heap->length; i++) {
    if (value.heap->text[i] != (unsigned char)text[i]) return 0;
  }
  return 1;
}

static DWORD write_text(ZxRuntime *r, Clipboard *clipboard, ZxValue value) {
  if (value.type != ZX_STRING) return 0;
  size_t length = 0;
  char *text = zx_to_utf8_bytes(r, value, &length);
  DWORD revision = !memchr(text, 0, length)
                       ? zx_windows_clipboard_write(clipboard->owner, text) : 0;
  volatile char *wipe = text;
  for (size_t i = 0; i < length; i++) wipe[i] = 0;
  free(text);
  return revision;
}

static ZxValue value_call(ZxRuntime *r, void *state, ZxValue request) {
  Clipboard *clipboard = state;
  if (request.type != ZX_ARRAY || !request.heap->length ||
      request.heap->items[0].type != ZX_NUMBER) return zx_void();
  const ZxValue *items = request.heap->items;
  double command = items[0].number;
  if (command == CLIPBOARD_WRITE) {
    return zx_boolean(request.heap->length == 2 && write_text(r, clipboard, items[1]));
  }
  if (command == CLIPBOARD_READ || command == CLIPBOARD_HAS_TEXT) {
    char *text = zx_windows_clipboard_read(clipboard->owner);
    ZxValue result = command == CLIPBOARD_READ
                         ? zx_utf8(r, text ? text : "") : zx_boolean(text && *text);
    free(text);
    return result;
  }
  // copyDetached is the X11 clipboard-owner supervisor API. Windows stores
  // Unicode clipboard text independently of the application's lifetime.
  if (command == CLIPBOARD_COPY_DETACHED) return zx_boolean(0);
  return zx_void();
}

static ZxValue timed_call(ZxRuntime *r, void *state, ZxValue request) {
  Clipboard *clipboard = state;
  const char *reply = "{\"state\":\"error\"}";
  if (request.type != ZX_STRING || request.heap->length > 25000) return zx_utf8(r, reply);
  ZxValue parsed = zx_json_parse(r, request, 1);
  ZxValue body = field(r, parsed, "value"), command = field(r, body, "command");
  if (equals(command, "tick")) {
    if (clipboard->deadline && GetTickCount64() >= clipboard->deadline) {
      zx_windows_clipboard_clear(clipboard->revision);
      clipboard->deadline = 0;
    }
    reply = clipboard->deadline ? "{\"state\":\"pending\"}" : "{\"state\":\"done\"}";
  } else if (equals(command, "status")) {
    reply = "{\"state\":\"done\"}";
  } else if (equals(command, "write")) {
    ZxValue value = field(r, body, "value"), seconds = field(r, body, "seconds");
    if (value.type == ZX_STRING && seconds.type == ZX_NUMBER &&
        seconds.number >= 0 && seconds.number <= 3600 && floor(seconds.number) == seconds.number) {
      size_t length = 0;
      char *text = zx_to_utf8_bytes(r, value, &length);
      DWORD revision = length < 4096 && !memchr(text, 0, length)
                           ? zx_windows_clipboard_write(clipboard->owner, text) : 0;
      volatile char *wipe = text;
      for (size_t i = 0; i < length; i++) wipe[i] = 0;
      free(text);
      if (revision) {
        clipboard->revision = revision;
        clipboard->deadline = length && seconds.number
                                  ? GetTickCount64() + (ULONGLONG)(seconds.number * 1000) : 0;
        reply = "{\"state\":\"done\"}";
      }
    }
  }
  return zx_utf8(r, reply);
}

static void close_clipboard(void *state) {
  Clipboard *clipboard = state;
  if (clipboard->deadline) zx_windows_clipboard_clear(clipboard->revision);
  DestroyWindow(clipboard->owner);
  free(clipboard);
}

void zx_timed_clipboard_prepare(ZxRuntime *r, void *platform) {
  (void)platform;
  Clipboard *clipboard = calloc(1, sizeof *clipboard);
  if (!clipboard) zx_error("cannot initialize Windows clipboard");
  clipboard->owner = CreateWindowW(L"STATIC", L"", 0, 0, 0, 0, 0,
                                    HWND_MESSAGE, NULL, GetModuleHandleW(NULL), NULL);
  if (!clipboard->owner) { free(clipboard); zx_error("cannot create clipboard owner"); }
  zx_register_service(r, "clipboard", timed_call, clipboard, close_clipboard);
  zx_register_value_service(r, "clipboard", value_call, clipboard, NULL);
}
