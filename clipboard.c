// Clipboard bindings for Tao. The native UI platform owns the system
// clipboard; these bindings stay optional so headless builds still link.

#include "zx/runtime.h"

#include <stdlib.h>
#include <string.h>

/* The X11 and Android platforms provide these; a headless native build
   leaves the weak references unresolved and the module reports empty. */
__attribute__((weak)) void platform_clipboard_write(const char *text);
__attribute__((weak)) void platform_clipboard_read(void);
__attribute__((weak)) const char *platform_clipboard_text(void);
__attribute__((weak)) const char *platform_clipboard_read_sync(void);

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

static ZxValue method_write(ZxRuntime *r, ZxValue fn, const ZxValue *args,
                            size_t count) {
  (void)fn;
  if (!platform_clipboard_write) {
    return zx_boolean(0);
  }
  char *text = zx_check_string(r, args, count, 0, NULL, "write");
  platform_clipboard_write(text);
  free(text);
  return zx_boolean(1);
}

static ZxValue method_read(ZxRuntime *r, ZxValue fn, const ZxValue *args,
                           size_t count) {
  (void)fn;
  (void)args;
  (void)count;
  const char *text = read_text();
  return text && *text ? zx_utf8(r, text) : zx_utf8(r, "");
}

static ZxValue method_has(ZxRuntime *r, ZxValue fn, const ZxValue *args, size_t count) {
  (void)r;
  (void)fn;
  (void)args;
  (void)count;
  const char *text = read_text();
  return zx_boolean(text && *text);
}

void zx_clipboard_register(ZxRuntime *r, void *host) {
  (void)host;
  zx_register_native(r, "clipboard.write", method_write);
  zx_register_native(r, "clipboard.read", method_read);
  zx_register_native(r, "clipboard.hasText", method_has);
}
