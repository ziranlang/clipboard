#include <ziran_value.h>

static void zx_module_init(void) {
  zxv_export("write", zxv_import("./client.c", "clipboard_write"));
  zxv_export("read", zxv_import("./client.c", "clipboard_read"));
  zxv_export("hasText", zxv_import("./client.c", "clipboard_has_text"));
  zxv_export("copyDetached", zxv_import("./client.c", "clipboard_copy_detached"));
  zxv_export("fileCapabilities",
             zxv_import("./client.c", "clipboard_file_capabilities"));
  zxv_export("writeFiles", zxv_import("./client.c", "clipboard_write_files"));
  zxv_export("readFiles", zxv_import("./client.c", "clipboard_read_files"));
  zxv_export("startDrag", zxv_import("./client.c", "clipboard_start_drag"));
  zxv_export("readDrop", zxv_import("./client.c", "clipboard_read_drop"));
  zxv_export("beginText", zxv_import("./client.c", "clipboard_text_begin"));
  zxv_export("textResult", zxv_import("./client.c", "clipboard_text_result"));
  zxv_export("beginPaste", zxv_import("./client.c", "clipboard_begin_paste"));
  zxv_export("pasteResult", zxv_import("./client.c", "clipboard_paste_result"));
}
