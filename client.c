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

// Native text operations finish synchronously. Browser permission prompts
// complete asynchronously, with null indicating that a result is pending.
zx_value clipboard_text_begin(zx_value text) {
  return zxv_is_string(text) ? host_call(CLIPBOARD_TEXT_WRITE, &text, 1)
                             : host_call(CLIPBOARD_TEXT_READ, NULL, 0);
}

zx_value clipboard_text_result(void) {
  return host_call(CLIPBOARD_TEXT_RESULT, NULL, 0);
}

zx_value clipboard_write(zx_value text) {
  return zxv_boolean(zxv_equal(host_call(CLIPBOARD_WRITE, &text, 1), zxv_boolean(1)));
}

zx_value clipboard_write_html(zx_value text, zx_value html) {
  zx_value args[] = {text, html};
  return zxv_boolean(
      zxv_equal(host_call(CLIPBOARD_WRITE_HTML, args, 2), zxv_boolean(1)));
}

zx_value clipboard_write_primary(zx_value text) {
  return zxv_boolean(
      zxv_equal(host_call(CLIPBOARD_WRITE_PRIMARY, &text, 1), zxv_boolean(1)));
}

zx_value clipboard_read_primary(void) {
  zx_value text = host_call(CLIPBOARD_READ_PRIMARY, NULL, 0);
  return zxv_is_string(text) ? text : zxv_null();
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

static zx_value file_error(const char *name, const char *message) {
  zx_value result = zxv_object();
  zxv_set(result, zxv_string("ok"), zxv_boolean(0));
  zxv_set(result, zxv_string("error"), zxv_string(name));
  zxv_set(result, zxv_string("message"), zxv_string(message));
  return result;
}

static zx_value files_call(ClipboardCommand command, zx_value a, zx_value b,
                           zx_value c) {
  zx_value args[] = {zxv_number(CLIPBOARD_FILES_VERSION), a, b, c};
  zx_value value = host_call(command, args, 4);
  if (zxv_equal(value, zxv_undefined())) {
    return file_error("unsupported", "File transfers are not supported on this host");
  }
  return value;
}

static zx_value files_query(ClipboardCommand command) {
  return files_call(command, zxv_undefined(), zxv_undefined(), zxv_undefined());
}

zx_value clipboard_file_capabilities(void) {
  zx_value flags = files_query(CLIPBOARD_FILE_CAPABILITIES);
  int bits = zxv_is_number(flags) ? (int)zxv_as_number(flags) : 0;
  zx_value result = zxv_object();
  zxv_set(result, zxv_string("read"), zxv_boolean((bits & CLIPBOARD_CAN_READ) != 0));
  zxv_set(result, zxv_string("write"), zxv_boolean((bits & CLIPBOARD_CAN_WRITE) != 0));
  zxv_set(result, zxv_string("drop"), zxv_boolean((bits & CLIPBOARD_CAN_DROP) != 0));
  zxv_set(result, zxv_string("drag"), zxv_boolean((bits & CLIPBOARD_CAN_DRAG) != 0));
  return result;
}

static zx_value offer(zx_value paths, zx_value action, int drag, int locations) {
  int cut = zxv_equal(action, zxv_string("cut"));
  if (!zxv_is_array(paths) || !zxv_length(paths) ||
      (!cut && !zxv_equal(action, zxv_string("copy")))) {
    return file_error("invalid", "Expected a file list and copy or cut action");
  }
  if (zxv_length(paths) > CLIPBOARD_FILE_LIMIT) {
    return file_error("limit", "Too many files");
  }
  for (int i = 0; i < zxv_length(paths); i++) {
    zx_value path = zxv_get(paths, zxv_number(i));
    if (!zxv_is_string(path) || zxv_length(path) < 2 || zxv_length(path) > 16383 ||
        (!locations && zxv_char_code(path, 0) != '/')) {
      return file_error("invalid", "Expected absolute namespace paths");
    }
  }
  zx_value uris =
      files_call(CLIPBOARD_EXPORT_URIS, paths, zxv_boolean(locations), zxv_undefined());
  if (!zxv_is_array(uris)) {
    return uris;
  }
  zx_value list =
      zxv_concat(zxv_method1(uris, "join", zxv_string("\r\n")), zxv_string("\r\n"));
  if (zxv_length(list) > CLIPBOARD_URI_LIMIT) {
    return file_error("limit", "File list is too large");
  }
  zx_value copied = zxv_concat(zxv_concat(action, zxv_char('\n')),
                               zxv_method1(uris, "join", zxv_char('\n')));
  return files_call(drag ? CLIPBOARD_FILE_DRAG : CLIPBOARD_OFFER_FILES, list, copied,
                    zxv_boolean(cut));
}

zx_value clipboard_write_files(zx_value paths, zx_value action) {
  return offer(paths, action, 0, 0);
}

zx_value clipboard_write_locations(zx_value paths, zx_value action) {
  return offer(paths, action, 0, 1);
}

zx_value clipboard_start_drag(zx_value paths) {
  return offer(paths, zxv_string("copy"), 1, 0);
}

/* Parse the GNOME action header or URI-list lines before asking the OS to
 * translate individual local URIs. Never return a partially mapped batch. */
static zx_value receive_files(zx_value response, int locations) {
  if (!zxv_is_array(response)) {
    return response;
  }
  zx_value text = zxv_get(response, zxv_number(0));
  zx_value format = zxv_get(response, zxv_number(1));
  if (zxv_length(response) != 4 || !zxv_is_string(text) || !zxv_is_number(format) ||
      !(zxv_as_number(format) == 0 || zxv_as_number(format) == 1 ||
        zxv_as_number(format) == 2 || zxv_as_number(format) == 3 ||
        zxv_as_number(format) == 4 || zxv_as_number(format) == 5) ||
      !zxv_is_number(zxv_get(response, zxv_number(2))) ||
      !zxv_is_number(zxv_get(response, zxv_number(3)))) {
    return file_error("protocol", "Invalid file selection");
  }
  if (zxv_as_number(format) == 5) {
    return file_error("io", "The other application could not save its file here");
  }
  if (zxv_as_number(format) == 4) {
    return zxv_record("ok", zxv_boolean(1), "action", zxv_string("copy"), "paths",
                      zxv_array(), "save", text, "x", zxv_get(response, zxv_number(2)),
                      "y", zxv_get(response, zxv_number(3)));
  }
  int gnome = zxv_as_number(format) == 1;
  if (zxv_length(text) > CLIPBOARD_URI_LIMIT + (gnome ? 5 : 0)) {
    return file_error("limit", "File list is too large");
  }
  zx_value action = zxv_as_number(format) == 3   ? zxv_string("link")
                    : zxv_as_number(format) == 2 ? zxv_string("cut")
                                                 : zxv_string("copy");
  zx_value uris = zxv_array();
  int length = (int)zxv_length(text);
  int offset = 0;
  while (offset < length) {
    int next = (int)zxv_as_number(
        zxv_method2(text, "indexOf", zxv_char('\n'), zxv_number(offset)));
    if (next < 0) {
      next = length;
    }
    int end = next;
    if (end > offset && zxv_char_code(text, end - 1) == '\r') {
      end--;
    }
    if (gnome && offset == 0) {
      action = zxv_method2(text, "slice", zxv_number(0), zxv_number(end));
      if (!zxv_equal(action, zxv_string("copy")) &&
          !zxv_equal(action, zxv_string("cut"))) {
        return file_error("invalid", "Invalid file action");
      }
    } else if (end > offset && zxv_char_code(text, offset) != '#') {
      if (zxv_length(uris) >= CLIPBOARD_FILE_LIMIT || end - offset > 16384) {
        return file_error("limit", "File list is too large");
      }
      zx_value uri = zxv_method2(text, "slice", zxv_number(offset), zxv_number(end));
      if (zxv_as_number(zxv_method1(uri, "indexOf", zxv_char('\r'))) >= 0 ||
          zxv_as_number(zxv_method1(uri, "indexOf", zxv_char(0))) >= 0) {
        return file_error("invalid", "Invalid file URI");
      }
      zxv_set(uris, zxv_number(zxv_length(uris)), uri);
    }
    offset = next + 1;
  }
  if (!zxv_length(uris)) {
    return file_error("empty", "No files in selection");
  }
  zx_value paths =
      files_call(CLIPBOARD_IMPORT_URIS, uris, zxv_boolean(locations), zxv_undefined());
  if (!zxv_is_array(paths)) {
    return paths;
  }
  zx_value result = zxv_object();
  zxv_set(result, zxv_string("ok"), zxv_boolean(1));
  zxv_set(result, zxv_string("action"), action);
  zxv_set(result, zxv_string("paths"), paths);
  zxv_set(result, zxv_string("x"), zxv_get(response, zxv_number(2)));
  zxv_set(result, zxv_string("y"), zxv_get(response, zxv_number(3)));
  return result;
}

zx_value clipboard_read_files(void) {
  return receive_files(files_query(CLIPBOARD_READ_FILES), 0);
}

zx_value clipboard_read_locations(void) {
  return receive_files(files_query(CLIPBOARD_READ_FILES), 1);
}

zx_value clipboard_read_drop(void) {
  return receive_files(files_query(CLIPBOARD_FILE_DROP), 0);
}

zx_value clipboard_accept_saves(void) {
  return files_query(CLIPBOARD_ACCEPT_SAVES);
}

zx_value clipboard_save_drop(zx_value path) {
  if (!zxv_equal(path, zxv_null()) &&
      (!zxv_is_string(path) || zxv_length(path) < 2 || zxv_length(path) > 16383 ||
       zxv_char_code(path, 0) != '/')) {
    return file_error("invalid", "Expected an absolute namespace path or null");
  }
  return files_call(CLIPBOARD_SAVE_DROP, path, zxv_undefined(), zxv_undefined());
}

/* Both providers return a kind/value pair, or the existing four-field file
 * selection. Keep parsing, empty text and public result shapes in ZX. */
static zx_value paste_call(ClipboardCommand command) {
  zx_value response = host_call(command, NULL, 0);
  if (zxv_equal(response, zxv_undefined())) {
    return file_error("unsupported", "Clipboard paste is not supported on this host");
  }
  if (zxv_equal(response, zxv_null())) {
    return response;
  }
  if (zxv_is_array(response) && zxv_length(response) == 4) {
    zx_value files = receive_files(response, 0);
    if (zxv_equal(zxv_get(files, zxv_string("ok")), zxv_boolean(1))) {
      return zxv_record("ok", zxv_boolean(1), "kind", zxv_string("files"), "paths",
                        zxv_get(files, zxv_string("paths")));
    }
    return files;
  }
  if (!zxv_is_array(response) || zxv_length(response) != 2 ||
      !zxv_is_string(zxv_get(response, zxv_number(0))) ||
      !zxv_is_string(zxv_get(response, zxv_number(1)))) {
    return file_error("protocol", "Invalid clipboard response");
  }
  zx_value kind = zxv_get(response, zxv_number(0));
  zx_value value = zxv_get(response, zxv_number(1));
  if (zxv_equal(kind, zxv_string("text"))) {
    if (!zxv_length(value)) {
      return file_error("empty", "Clipboard is empty");
    }
    return zxv_record("ok", zxv_boolean(1), "kind", kind, "text", value);
  }
  if (zxv_equal(kind, zxv_string("image"))) {
    if (zxv_length(value) < 2 || zxv_char_code(value, 0) != '/') {
      return file_error("protocol", "Invalid clipboard image path");
    }
    return zxv_record("ok", zxv_boolean(1), "kind", kind, "path", value);
  }
  return zxv_record("ok", zxv_boolean(0), "error", kind, "message", value);
}

zx_value clipboard_begin_paste(void) {
  return paste_call(CLIPBOARD_PASTE);
}

zx_value clipboard_paste_result(void) {
  return paste_call(CLIPBOARD_PASTE_RESULT);
}
