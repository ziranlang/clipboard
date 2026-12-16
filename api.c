#include <ziran_value.h>

static void zx_module_init(void) {
  zxv_types("./clipboard.types.d.ts");
  zxv_export("write", zxv_import("./client.c", "clipboard_write"),
             "(text: string) => boolean");
  zxv_export("read", zxv_import("./client.c", "clipboard_read"), "() => string");
  zxv_export("hasText", zxv_import("./client.c", "clipboard_has_text"),
             "() => boolean");
  zxv_export("copyDetached", zxv_import("./client.c", "clipboard_copy_detached"),
             "(text: string, clearMilliseconds: number) => boolean");
  zxv_export("fileCapabilities",
             zxv_import("./client.c", "clipboard_file_capabilities"),
             "() => FileCapabilities");
  zxv_export("writeFiles", zxv_import("./client.c", "clipboard_write_files"),
             "(paths: string[], action: FileAction) => FileOffer");
  zxv_export("readFiles", zxv_import("./client.c", "clipboard_read_files"),
             "() => FileTransfer");
  zxv_export("startDrag", zxv_import("./client.c", "clipboard_start_drag"),
             "(paths: string[]) => FileOffer");
  zxv_export("readDrop", zxv_import("./client.c", "clipboard_read_drop"),
             "() => FileTransfer");
  zxv_export("beginText", zxv_import("./client.c", "clipboard_text_begin"),
             "(text: string | null) => TextResult");
  zxv_export("textResult", zxv_import("./client.c", "clipboard_text_result"),
             "() => TextResult");
  zxv_export("beginPaste", zxv_import("./client.c", "clipboard_begin_paste"),
             "() => PasteResult");
  zxv_export("pasteResult", zxv_import("./client.c", "clipboard_paste_result"),
             "() => PasteResult");
}
