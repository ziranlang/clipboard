#include "commands.h"
#include <stddef.h>
#include <ziran_value.h>

static zx_value host_call(ClipboardCommand operation, const zx_value *args,
                          size_t count) {
  zx_value request = zxv_array();
  zxv_set(request, zxv_number(0), zxv_number(operation));
  for (size_t i = 0; i < count; i++) {
    zxv_set(request, zxv_number(i + 1), args[i]);
  }
  return zxv_call1(zxv_value_service("clipboard"), request);
}

zx_value clipboard_write(zx_value text) {
  return zxv_boolean(zxv_equal(host_call(CLIPBOARD_WRITE, &text, 1), zxv_boolean(1)));
}

zx_value clipboard_read(void) {
  zx_value text = host_call(CLIPBOARD_READ, NULL, 0);
  if (zxv_is_string(text)) {
    return text;
  }
  return zxv_string("");
}

zx_value clipboard_has_text(void) {
  return zxv_boolean(zxv_equal(host_call(CLIPBOARD_HAS_TEXT, NULL, 0), zxv_boolean(1)));
}

zx_value clipboard_copy_detached(zx_value text, zx_value clear_milliseconds) {
  if (!zxv_is_string(text) || !zxv_is_number(clear_milliseconds) ||
      zxv_length(text) > 65536) {
    return zxv_boolean(0);
  }
  double clear = zxv_as_number(clear_milliseconds);
  if (!(clear >= 0 && clear <= 86400000)) {
    return zxv_boolean(0);
  }
  zx_value args[] = {text, clear_milliseconds};
  return zxv_boolean(
      zxv_equal(host_call(CLIPBOARD_COPY_DETACHED, args, 2), zxv_boolean(1)));
}

zx_value clipboard_timed(zx_value request) {
  return zxv_call1(zxv_service("clipboard"), request);
}
