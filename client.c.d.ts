export declare function clipboard_write(text: string): boolean;

export declare function clipboard_read(): string;

export declare function clipboard_has_text(): boolean;

export declare function clipboard_copy_detached(
  text: string,
  clearMilliseconds: number
): boolean;

export declare function clipboard_timed(request: string): string | undefined;
