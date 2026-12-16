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
export type TextResult = string | boolean | null | undefined;
export type PasteResult =
  | null
  | FileError
  | { ok: true; kind: "text"; text: string }
  | { ok: true; kind: "image"; path: string }
  | { ok: true; kind: "files"; paths: string[] };
