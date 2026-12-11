import {
  clipboard_copy_detached,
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
