// Generated from the ZX01 image descriptor table.
export type PasteResult =
  | null
  | FileError
  | { ok: true; kind: "text"; text: string }
  | { ok: true; kind: "image"; path: string }
  | { ok: true; kind: "files"; paths: string[] };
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
export type TextResult = string | boolean | null | undefined;
export type DropTransfer =
  | {
      ok: true;
      paths: string[];
      action: FileAction | "link";
      save?: string;
      x: number;
      y: number;
    }
  | FileError;
export type FileAction = "copy" | "cut";
export type FileOffer = { ok: true } | FileError;
export type FileTransfer =
  { ok: true; paths: string[]; action: FileAction; x: number; y: number } | FileError;
export type FileCapabilities = {
  read: boolean;
  write: boolean;
  drop: boolean;
  drag: boolean;
};

export declare function pasteResult(): PasteResult;

export declare function beginPaste(): PasteResult;

export declare function textResult(): TextResult;

export declare function beginText(arg0: string | null): TextResult;

export declare function saveDrop(arg0: string | null): FileOffer;

export declare function acceptSaves(): FileOffer;

export declare function readDrop(): DropTransfer;

export declare function startDrag(arg0: string[]): FileOffer;

export declare function readFiles(): FileTransfer;

export declare function readLocations(): FileTransfer;

export declare function writeLocations(arg0: string[], arg1: FileAction): FileOffer;

export declare function writeFiles(arg0: string[], arg1: FileAction): FileOffer;

export declare function fileCapabilities(): FileCapabilities;

export declare function copyDetached(arg0: string, arg1: number): boolean;

export declare function hasText(): boolean;

export declare function read(): string;

export declare function readPrimary(): string | null;

export declare function writePrimary(arg0: string): boolean;

export declare function writeHtml(arg0: string, arg1: string): boolean;

export declare function write(arg0: string): boolean;
