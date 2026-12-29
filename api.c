#include <ziran_value.h>

static void zx_module_init(void) {
  zxv_type_source(
      "export type FileAction = \"copy\" | \"cut\";\n"
      "export type FileCapabilities = { read: boolean; write: boolean; drop: "
      "boolean; drag: boolean; };\n"
      "export type FileError = { ok: false; error: \"invalid\" | "
      "\"unsupported\" | \"unavailable\" | \"denied\" | \"missing\" | \"empty\" "
      "| \"limit\" | \"protocol\" | \"io\"; message: string; };\n"
      "export type FileOffer = { ok: true; } | FileError;\n"
      "export type FileTransfer = { ok: true; paths: string[]; action: "
      "FileAction; x: number; y: number; } | FileError;\n"
      "export type DropTransfer = { ok: true; paths: string[]; action: "
      "FileAction | \"link\"; save?: string; x: number; y: number; } | FileError;\n"
      "export type TextResult = string | boolean | null | undefined;\n"
      "export type PasteResult = null | FileError | { ok: true; kind: \"text\"; "
      "text: string; } | { ok: true; kind: \"image\"; path: string; } | { ok: "
      "true; kind: \"files\"; paths: string[]; };\n"
      "export declare const write: (text: string) => boolean;\n"
      "export declare const writeHtml: (text: string, html: string) => boolean;\n"
      "export declare const writePrimary: (text: string) => boolean;\n"
      "export declare const readPrimary: () => string | null;\n"
      "export declare const read: () => string;\n"
      "export declare const hasText: () => boolean;\n"
      "export declare const copyDetached: (text: string, clearMilliseconds: "
      "number) => boolean;\n"
      "export declare const fileCapabilities: () => FileCapabilities;\n"
      "export declare const writeFiles: (paths: string[], action: FileAction) "
      "=> FileOffer;\n"
      "export declare const writeLocations: (paths: string[], action: FileAction) => "
      "FileOffer;\n"
      "export declare const readLocations: () => FileTransfer;\n"
      "export declare const readFiles: () => FileTransfer;\n"
      "export declare const startDrag: (paths: string[]) => FileOffer;\n"
      "export declare const readDrop: () => DropTransfer;\n"
      "export declare const acceptSaves: () => FileOffer;\n"
      "export declare const saveDrop: (path: string | null) => FileOffer;\n"
      "export declare const beginText: (text: string | null) => TextResult;\n"
      "export declare const textResult: () => TextResult;\n"
      "export declare const beginPaste: () => PasteResult;\n"
      "export declare const pasteResult: () => PasteResult;\n");
  zxv_export("write", zxv_import("./client.c", "clipboard_write"));
  zxv_export("writeHtml", zxv_import("./client.c", "clipboard_write_html"));
  zxv_export("writePrimary", zxv_import("./client.c", "clipboard_write_primary"));
  zxv_export("readPrimary", zxv_import("./client.c", "clipboard_read_primary"));
  zxv_export("read", zxv_import("./client.c", "clipboard_read"));
  zxv_export("hasText", zxv_import("./client.c", "clipboard_has_text"));
  zxv_export("copyDetached", zxv_import("./client.c", "clipboard_copy_detached"));
  zxv_export("fileCapabilities",
             zxv_import("./client.c", "clipboard_file_capabilities"));
  zxv_export("writeFiles", zxv_import("./client.c", "clipboard_write_files"));
  zxv_export("writeLocations", zxv_import("./client.c", "clipboard_write_locations"));
  zxv_export("readLocations", zxv_import("./client.c", "clipboard_read_locations"));
  zxv_export("readFiles", zxv_import("./client.c", "clipboard_read_files"));
  zxv_export("startDrag", zxv_import("./client.c", "clipboard_start_drag"));
  zxv_export("readDrop", zxv_import("./client.c", "clipboard_read_drop"));
  zxv_export("acceptSaves", zxv_import("./client.c", "clipboard_accept_saves"));
  zxv_export("saveDrop", zxv_import("./client.c", "clipboard_save_drop"));
  zxv_export("beginText", zxv_import("./client.c", "clipboard_text_begin"));
  zxv_export("textResult", zxv_import("./client.c", "clipboard_text_result"));
  zxv_export("beginPaste", zxv_import("./client.c", "clipboard_begin_paste"));
  zxv_export("pasteResult", zxv_import("./client.c", "clipboard_paste_result"));
}
