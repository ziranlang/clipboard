const done = '{"state":"done"}';
const pending = '{"state":"pending"}';
const error = '{"state":"error"}';

type Host = { mountFile(file: File): string };
type Paste = [string, string];

export function prepare(host?: Host) {
  let state = done;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let sequence = 0;
  let currentRevision = 0;
  let disposed = false;
  let transfer: boolean | string | null | undefined;

  let paste: Paste | null | undefined;

  async function readPaste(): Promise<Paste> {
    try {
      const items = await navigator.clipboard.read();
      const image = items.find((item) => item.types.includes("image/png"));
      if (image) {
        if (!host?.mountFile) {
          return ["unsupported", "Clipboard file mounting is unavailable"];
        }
        const blob = await image.getType("image/png");
        if (blob.size > 64 * 1024 * 1024) {
          return ["limit", "Clipboard image is too large"];
        }
        const signature = new Uint8Array(await blob.slice(0, 8).arrayBuffer());
        if (blob.size <= 8 || signature.join() !== "137,80,78,71,13,10,26,10") {
          return ["invalid", "Invalid clipboard PNG"];
        }
        if (disposed) {
          return ["unavailable", "Clipboard closed"];
        }
        const file = new File([blob], "clipboard.png", { type: "image/png" });
        return ["image", host.mountFile(file)];
      }
      const text = items.find((item) => item.types.includes("text/plain"));
      if (text) {
        return ["text", await (await text.getType("text/plain")).text()];
      }
      return items.some((item) => item.types.length > 0)
        ? ["unsupported", "Unsupported clipboard content"]
        : ["empty", "Clipboard is empty"];
    } catch (cause) {
      if (cause instanceof DOMException && cause.name === "NotAllowedError") {
        return ["denied", "Clipboard access denied"];
      }
      return ["unavailable", "Clipboard transfer failed"];
    }
  }

  async function transferText(value?: string) {
    try {
      const result =
        value === undefined
          ? await navigator.clipboard.readText()
          : await navigator.clipboard.writeText(value).then(() => true);
      if (!disposed) {
        transfer = result;
      }
    } catch {
      if (!disposed) {
        transfer = false;
      }
    }
  }

  async function clear(id: number, value: string) {
    try {
      const current = await navigator.clipboard.readText();
      if (current === value && id === currentRevision && !disposed) {
        await navigator.clipboard.writeText("");
      }
    } catch {
      // A background page or a page without clipboard-read permission cannot clear it.
    }
  }

  async function write(id: number, value: string, seconds: number) {
    try {
      await navigator.clipboard.writeText(value);
      if (id === sequence && !disposed) {
        state = done;
        currentRevision = id;
        if (timer !== undefined) {
          clearTimeout(timer);
        }
        timer = undefined;
        if (value.length !== 0 && seconds > 0) {
          timer = setTimeout(() => {
            void clear(id, value);
          }, seconds * 1000);
        }
      }
    } catch {
      if (id === sequence && !disposed) {
        state = error;
      }
    }
  }

  return {
    callValue(request: unknown) {
      if (disposed || !Array.isArray(request)) {
        return undefined;
      }
      const [command, text] = request;
      // ClipboardCommand in commands.h. Consume each completed read once.
      if (command === 14) {
        if (transfer !== undefined || paste !== undefined) {
          return ["unavailable", "Clipboard transfer already active"];
        }
        if (!navigator.clipboard?.read) {
          return ["unsupported", "Clipboard read is unavailable"];
        }
        paste = null;
        void readPaste().then((result) => {
          if (!disposed) {
            paste = result;
          }
        });
        return null;
      }
      if (command === 15) {
        const result = paste;
        if (result !== null) {
          paste = undefined;
        }
        return result === undefined ? ["empty", "No pending paste"] : result;
      }
      if (command === 11) {
        const result = transfer;
        if (result !== null) {
          transfer = undefined;
        }
        return result;
      }
      if (command !== 12 && command !== 13) {
        return undefined;
      }
      if (
        paste !== undefined ||
        transfer === null ||
        !navigator.clipboard ||
        (command === 12 && typeof text !== "string")
      ) {
        return false;
      }
      transfer = null;
      void transferText(command === 12 ? text : undefined);
      return null;
    },
    call(text: string): string {
      if (
        disposed ||
        typeof text !== "string" ||
        text.length > 25000 ||
        !navigator.clipboard
      ) {
        return error;
      }
      let request: { command?: unknown; value?: unknown; seconds?: unknown };
      try {
        request = JSON.parse(text);
      } catch {
        return error;
      }
      if (!request || typeof request !== "object") {
        return error;
      }
      if (request.command === "tick") {
        return done;
      }
      if (request.command === "status") {
        return state;
      }
      if (
        state === pending ||
        request.command !== "write" ||
        typeof request.value !== "string" ||
        request.value.includes("\0") ||
        new TextEncoder().encode(request.value).length >= 4096 ||
        typeof request.seconds !== "number" ||
        !Number.isInteger(request.seconds) ||
        request.seconds < 0 ||
        request.seconds > 3600
      ) {
        return error;
      }
      state = pending;
      void write(++sequence, request.value, request.seconds);
      return pending;
    },
    dispose() {
      disposed = true;
      paste = undefined;
      transfer = undefined;
      if (timer !== undefined) {
        clearTimeout(timer);
      }
    }
  };
}
