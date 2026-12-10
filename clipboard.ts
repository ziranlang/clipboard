import { native } from "ziran";

const writeBinding = native("clipboard.write") as (text: string) => boolean;
const readBinding = native("clipboard.read") as () => string;
const hasBinding = native("clipboard.hasText") as () => boolean;
const copyDetachedBinding = native("clipboard.copyDetached") as (
  text: string,
  clearMilliseconds: number
) => boolean;

/** Copies text to the system clipboard; false without a UI platform. */
export function write(text: string): boolean {
  return writeBinding(text);
}

/** Plain text from the system clipboard, or an empty string. */
export function read(): string {
  return readBinding();
}

/** Whether the system clipboard currently holds plain text. */
export function hasText(): boolean {
  return hasBinding();
}

export function copyDetached(text: string, clearMilliseconds: number): boolean {
  return copyDetachedBinding(text, clearMilliseconds);
}
