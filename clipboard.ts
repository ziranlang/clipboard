import {
  clipboard_text_begin,
  clipboard_text_result,
  clipboard_copy_detached,
  clipboard_file_capabilities,
  clipboard_write_files,
  clipboard_read_files,
  clipboard_start_drag,
  clipboard_read_drop,
  clipboard_has_text,
  clipboard_read,
  clipboard_write
} from "./client.c";

/** Copies text to the system clipboard; false without a UI platform. */
export const write = clipboard_write as (text: string) => boolean;

/** Plain text from the system clipboard, or an empty string. */
export const read = clipboard_read as () => string;

/** Whether the system clipboard currently holds plain text. */
export const hasText = clipboard_has_text as () => boolean;

export const copyDetached = clipboard_copy_detached as (
  text: string,
  clearMilliseconds: number
) => boolean;

export type FileAction = "copy" | "cut";
export type FileCapabilities = {
  read: boolean;
  write: boolean;
  drop: boolean;
  drag: boolean;
};
export type FileError = {
  ok: false;
  error:
    | "invalid"
    | "unsupported"
    | "unavailable"
    | "denied"
    | "missing"
    | "empty"
    | "limit"
    | "protocol"
    | "io";
  message: string;
};
export type FileOffer = { ok: true } | FileError;
export type FileTransfer =
  { ok: true; paths: string[]; action: FileAction; x: number; y: number } | FileError;
/** File transfers use absolute virtual namespace paths. */
export const fileCapabilities = clipboard_file_capabilities as () => FileCapabilities;
export const writeFiles = clipboard_write_files as (
  paths: string[],
  action: FileAction
) => FileOffer;
export const readFiles = clipboard_read_files as () => FileTransfer;
/** Call during a primary-button drag. Only copy is offered to the target. */
export const startDrag = clipboard_start_drag as (paths: string[]) => FileOffer;
/** Poll one incoming batch, with window-local coordinates. */
export const readDrop = clipboard_read_drop as () => FileTransfer;

/** Start a single text transfer from a user gesture. Pass null to paste.
 * Poll while pending. A string is read text, true confirms a write. */
export type TextResult = string | boolean | null | undefined;
export const beginText = clipboard_text_begin as (text: string | null) => TextResult;
export const textResult = clipboard_text_result as () => TextResult;
