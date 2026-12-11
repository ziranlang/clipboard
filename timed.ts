import { clipboard_timed } from "./client.c";

export const timedClipboard = clipboard_timed as (
  request: string
) => string | undefined;
