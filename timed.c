#include "../host/services.h"

#ifdef __ANDROID__
#include "../host/android.h"

static ZxValue call(ZxRuntime *runtime, void *service, ZxValue request) {
  return zx_java_call(runtime, service, request);
}

void zx_timed_clipboard_prepare(ZxRuntime *runtime, void *platform) {
  zx_register_service(runtime, "clipboard", call,
                      zx_java_service(platform, "com/ziran/modules/TimedClipboard"),
                      zx_java_dispose);
}
#else
#include "zx/json.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void zx_clipboard_prepare_values(ZxRuntime *);

__attribute__((weak)) void platform_clipboard_write(const char *);
__attribute__((weak)) unsigned long platform_clipboard_revision(void);
__attribute__((weak)) int platform_clipboard_clear_revision(unsigned long);

typedef struct {
  unsigned long revision;
  double deadline;
} Clipboard;

static double now(void) {
  struct timespec time;
  clock_gettime(CLOCK_MONOTONIC, &time);
  return (double)time.tv_sec + (double)time.tv_nsec / 1000000000.0;
}

static ZxValue field(ZxRuntime *runtime, ZxValue object, const char *name) {
  return object.type == ZX_OBJECT ? zx_get(runtime, object, zx_utf8(runtime, name))
                                  : zx_void();
}

static int equals(ZxValue value, const char *text) {
  if (value.type != ZX_STRING || value.heap->length != strlen(text)) {
    return 0;
  }
  for (size_t i = 0; i < value.heap->length; i++) {
    if (value.heap->text[i] != (unsigned char)text[i]) {
      return 0;
    }
  }
  return 1;
}

static ZxValue call(ZxRuntime *runtime, void *state, ZxValue request) {
  Clipboard *clipboard = state;
  if (request.type != ZX_STRING || request.heap->length > 25000 ||
      !platform_clipboard_write || !platform_clipboard_revision ||
      !platform_clipboard_clear_revision) {
    return zx_utf8(runtime, "{\"state\":\"error\"}");
  }
  ZxValue parsed = zx_json_parse(runtime, request, 1);
  ZxValue body = field(runtime, parsed, "value");
  ZxValue command = field(runtime, body, "command");
  if (equals(command, "tick")) {
    if (clipboard->deadline != 0 && now() >= clipboard->deadline) {
      platform_clipboard_clear_revision(clipboard->revision);
      clipboard->deadline = 0;
    }
    return zx_utf8(runtime, clipboard->deadline ? "{\"state\":\"pending\"}"
                                                : "{\"state\":\"done\"}");
  }
  if (equals(command, "status")) {
    return zx_utf8(runtime, "{\"state\":\"done\"}");
  }
  ZxValue value = field(runtime, body, "value"),
          seconds = field(runtime, body, "seconds");
  if (!equals(command, "write") || value.type != ZX_STRING ||
      seconds.type != ZX_NUMBER || !(seconds.number >= 0 && seconds.number <= 3600) ||
      floor(seconds.number) != seconds.number) {
    return zx_utf8(runtime, "{\"state\":\"error\"}");
  }
  size_t length;
  char *text = zx_to_utf8_bytes(runtime, value, &length);
  int valid = length < 4096 && !memchr(text, 0, length);
  if (valid) {
    platform_clipboard_write(text);
    clipboard->revision = platform_clipboard_revision();
    clipboard->deadline = length && seconds.number ? now() + seconds.number : 0;
  }
  volatile char *scratch = text;
  for (size_t i = 0; i < length; i++) {
    scratch[i] = 0;
  }
  free(text);
  return zx_utf8(runtime, valid ? "{\"state\":\"done\"}" : "{\"state\":\"error\"}");
}

static void close_clipboard(void *state) {
  Clipboard *clipboard = state;
  if (clipboard->deadline != 0 && platform_clipboard_clear_revision) {
    platform_clipboard_clear_revision(clipboard->revision);
  }
  free(clipboard);
}

void zx_timed_clipboard_prepare(ZxRuntime *runtime, void *platform) {
  (void)platform;
  Clipboard *clipboard = calloc(1, sizeof *clipboard);
  if (!clipboard) {
    zx_error("cannot initialize clipboard");
  }
  zx_register_service(runtime, "clipboard", call, clipboard, close_clipboard);
  zx_clipboard_prepare_values(runtime);
}
#endif
