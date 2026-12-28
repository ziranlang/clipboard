export declare function clipboard_write(text: string): boolean;

export declare function clipboard_read(): string;

export declare function clipboard_has_text(): boolean;

export declare function clipboard_copy_detached(
  text: string,
  clearMilliseconds: number
): boolean;

export declare function clipboard_timed(request: string): string | undefined;

export declare function clipboard_file_capabilities(): unknown;

export declare function clipboard_write_files(paths: string[], action: string): unknown;

export declare function clipboard_write_locations(
  paths: string[],
  action: string
): unknown;

export declare function clipboard_read_locations(): unknown;

export declare function clipboard_read_files(): unknown;

export declare function clipboard_start_drag(paths: string[]): unknown;

export declare function clipboard_read_drop(): unknown;

export declare function clipboard_text_begin(text: string | null): unknown;

export declare function clipboard_text_result(): unknown;

export declare function clipboard_begin_paste(): unknown;

export declare function clipboard_paste_result(): unknown;
