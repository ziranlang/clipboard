// Typed clipboard surface backed by the running UI platform.

const writeBinding = native("clipboard.write") as (text: string) => unknown;
const readBinding = native("clipboard.read") as () => unknown;
const hasBinding = native("clipboard.hasText") as () => unknown;

/** Copies text to the system clipboard; false without a UI platform. */
export function write(text: string): boolean {
  return (writeBinding(text) as boolean) === true;
}

/** Plain text from the system clipboard, or an empty string. */
export function read(): string {
  return (readBinding() as string) || "";
}

/** Whether the system clipboard currently holds plain text. */
export function hasText(): boolean {
  return (hasBinding() as boolean) === true;
}
